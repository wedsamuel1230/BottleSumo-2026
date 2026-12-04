// net.cpp — AP+STA Wi-Fi, Arduino OTA and the bench page.
//
// This task never touches the motors. The one exception is the OTA inhibit
// flag: an upload stops the robot before the first flash write.
#include "net.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config.h"
#include "control.h"
#include "timing.h"
#include "web_page.h"
#include "wifi_defaults.h"

namespace bs {
namespace {

WebServer server(80);
bool mdnsStarted = false;
uint32_t lastWifiTry = 0;
bool uploadAccepted = false;

void sendJson(const String &body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

void handleStatus() {
  const Snapshot s = controlSnapshot();
  String j = "{";
  j += "\"version\":\"" + String(VERSION) + "\"";
  j += ",\"state\":\"" + String(stateName(s.state)) + "\"";
  j += ",\"division\":\"" + String(divisionName(s.division)) + "\"";
  j += ",\"stateMs\":" + String(s.stateMs);
  j += ",\"roundMs\":" + String(s.roundMs);
  j += ",\"edges\":" + String(s.edges);
  j += ",\"ir\":[";
  j += String(s.ir[0]) + "," + String(s.ir[1]) + "," + String(s.ir[2]) + "," + String(s.ir[3]);
  j += "],\"thr\":[";
  j += String(s.threshold[0]) + "," + String(s.threshold[1]) + "," +
       String(s.threshold[2]) + "," + String(s.threshold[3]);
  j += "],\"thrAuto\":[";
  j += String(s.autoThreshold[0]) + "," + String(s.autoThreshold[1]) + "," +
       String(s.autoThreshold[2]) + "," + String(s.autoThreshold[3]);
  j += "],\"man\":" + String(s.manualMask) + ",\"manHigh\":" + String(s.manualHigh);
  j += ",\"fwdMs\":" + String(s.forwardMs) + ",\"fwdCm\":" + String(s.forwardCm);
  j += ",\"tof\":" + String(s.tofMm);
  j += ",\"tofFresh\":" + String(s.tofFresh ? 1 : 0);
  j += ",\"tofOk\":" + String(s.tofOk ? 1 : 0);
  j += ",\"calibrated\":" + String(s.calibrated ? 1 : 0);
  j += ",\"calProg\":" + String(int(s.calibrationProgress));
  j += ",\"event\":\"" + String(s.event) + "\"";
  j += ",\"ctrlUs\":" + String(s.controlMaxUs) + ",\"ctrlMiss\":" + String(s.controlMisses);
  j += ",\"tofUs\":" + String(g_tofTiming.maxUs) + ",\"tofMiss\":" + String(g_tofTiming.misses);
  j += ",\"netUs\":" + String(g_netTiming.maxUs) + ",\"netMiss\":" + String(g_netTiming.misses);
  if (WiFi.status() == WL_CONNECTED) {
    j += ",\"ip\":\"" + WiFi.localIP().toString() + "\",\"rssi\":" + String(WiFi.RSSI());
  } else {
    j += ",\"ip\":\"" + WiFi.softAPIP().toString() + "\",\"rssi\":0";
  }
  j += ",\"clients\":" + String(WiFi.softAPgetStationNum());
  j += "}";
  sendJson(j);
}

void post(const Command &command) { controlPost(command); }

void handleStart() {
  Command c;
  c.kind = server.arg("a") == "1" ? CommandKind::StartA : CommandKind::StartB;
  post(c);
  sendJson("{\"ok\":1}");
}

void handleStop() {
  Command c;
  c.kind = CommandKind::Stop;
  post(c);
  sendJson("{\"ok\":1}");
}

void handleDebug() {
  Command c;
  c.kind = server.arg("on") == "1" ? CommandKind::DebugEnter : CommandKind::DebugExit;
  post(c);
  sendJson("{\"ok\":1}");
}

void handleDrive() {
  Command c;
  c.kind = CommandKind::Drive;
  c.left = int8_t(constrain(server.arg("l").toInt(), -100, 100));
  c.right = int8_t(constrain(server.arg("r").toInt(), -100, 100));
  post(c);
  sendJson("{\"ok\":1}");
}

void handleCalibrate() {
  Command c;
  c.kind = server.arg("mode") == "void" ? CommandKind::CalibrateVoid
                                        : CommandKind::CalibrateFloor;
  post(c);
  sendJson("{\"ok\":1}");
}

void handleThreshold() {
  const long ch = server.arg("ch").toInt();
  const long value = server.arg("value").toInt();
  const String high = server.arg("high");
  if (ch < 0 || ch > 3 || value < 1 || value > 4094) {
    server.send(400, "application/json", "{\"ok\":0,\"error\":\"range\"}");
    return;
  }
  // No silent default: the polarity is the difference between "table" and
  // "void". A missing argument used to become "high" and latch false edges.
  if (high != "0" && high != "1") {
    server.send(400, "application/json", "{\"ok\":0,\"error\":\"polarity\"}");
    return;
  }
  Command c;
  c.kind = CommandKind::Manual;
  c.channel = uint8_t(ch);
  c.value = uint16_t(value);
  c.high = high == "1";
  post(c);
  sendJson("{\"ok\":1}");
}

void handleThresholdClear() {
  const long ch = server.arg("ch").toInt();
  if (ch < 0 || ch > 3) {
    server.send(400, "application/json", "{\"ok\":0,\"error\":\"channel\"}");
    return;
  }
  Command c;
  c.kind = CommandKind::ClearManual;
  c.channel = uint8_t(ch);
  post(c);
  sendJson("{\"ok\":1}");
}

bool routeEditable(const Snapshot &s) {
  return s.state == State::Idle || s.state == State::Debug ||
         s.state == State::RoundEnd || s.state == State::Init;
}

void handleRouteGet() {
  const Snapshot s = controlSnapshot();
  String j = "{";
  for (uint8_t d = 0; d < 2; ++d) {
    if (d) j += ",";
    j += d == 0 ? "\"A\":[" : "\"B\":[";
    const RouteConfig &r = s.routes[d];
    for (uint8_t i = 0; i < r.count; ++i) {
      if (i) j += ",";
      j += "{\"l\":" + String(int(r.seg[i].left));
      j += ",\"r\":" + String(int(r.seg[i].right));
      j += ",\"ms\":" + String(r.seg[i].ms) + "}";
    }
    j += "]";
  }
  j += "}";
  sendJson(j);
}

void handleRouteSet() {
  const Snapshot s = controlSnapshot();
  if (!routeEditable(s)) {
    server.send(409, "application/json", "{\"ok\":0,\"error\":\"state\"}");
    return;
  }
  const String div = server.arg("div");
  const long count = server.arg("count").toInt();
  if ((div != "A" && div != "B") || count < 1 || count > ROUTE_MAX_SEGMENTS) {
    server.send(400, "application/json", "{\"ok\":0,\"error\":\"range\"}");
    return;
  }
  Command c{};
  c.kind = CommandKind::RouteSet;
  c.routeDiv = div == "B" ? 1 : 0;
  c.route.count = uint8_t(count);
  for (long i = 0; i < count; ++i) {
    const long l = server.arg(String("l") + String(i)).toInt();
    const long r = server.arg(String("r") + String(i)).toInt();
    const long ms = server.arg(String("ms") + String(i)).toInt();
    if (l < -100 || l > 100 || r < -100 || r > 100 || ms < 10 || ms > 10000) {
      server.send(400, "application/json", "{\"ok\":0,\"error\":\"segment\"}");
      return;
    }
    c.route.seg[i] = {int8_t(l), int8_t(r), uint16_t(ms)};
  }
  post(c);
  sendJson("{\"ok\":1}");
}

void handleRouteReset() {
  const Snapshot s = controlSnapshot();
  if (!routeEditable(s)) {
    server.send(409, "application/json", "{\"ok\":0,\"error\":\"state\"}");
    return;
  }
  const String div = server.arg("div");
  if (div != "A" && div != "B") {
    server.send(400, "application/json", "{\"ok\":0,\"error\":\"division\"}");
    return;
  }
  Command c{};
  c.kind = CommandKind::RouteReset;
  c.routeDiv = div == "B" ? 1 : 0;
  post(c);
  sendJson("{\"ok\":1}");
}

// ---------------------------------------------------------------------------
// Runtime tuning
// ---------------------------------------------------------------------------
void handleTuningGet() {
  const Tuning t = controlTuning();
  String j = "{";
  j += "\"escapeStraightMs\":" + String(t.escapeStraightMs);
  j += ",\"escapeRotateMs\":" + String(t.escapeRotateMs);
  j += ",\"escapeRotatePwm\":" + String(int(t.escapeRotatePwm));
  j += ",\"searchSpinMs\":" + String(t.searchSpinMs);
  j += ",\"searchAdvanceMs\":" + String(t.searchAdvanceMs);
  j += ",\"escapeClearMs\":" + String(t.escapeClearMs);
  j += ",\"holdMs\":" + String(t.holdMs);
  j += ",\"tofTriggerMm\":" + String(t.tofTriggerMm);
  j += ",\"tofReleaseMm\":" + String(t.tofReleaseMm);
  j += ",\"tofMinMm\":" + String(t.tofMinMm);
  j += ",\"tofMaxMm\":" + String(t.tofMaxMm);
  j += ",\"tofCloseMm\":" + String(t.tofCloseMm);
  j += ",\"tofConfirm\":" + String(int(t.tofConfirm));
  j += ",\"searchSpin\":" + String(int(t.searchSpin));
  j += ",\"searchAdvance\":" + String(int(t.searchAdvance));
  j += ",\"attackSpeed\":" + String(int(t.attackSpeed));
  j += "}";
  sendJson(j);
}

bool tuningArg(const char *name, long min, long max, long &out) {
  const String raw = server.arg(name);
  if (!raw.length()) return false;
  char *end = nullptr;
  const long value = strtol(raw.c_str(), &end, 10);
  if (!end || *end != '\0' || value < min || value > max) return false;
  out = value;
  return true;
}

void tuningError(const char *field) {
  String j = "{\"ok\":0,\"error\":\"";
  j += field;
  j += "\"}";
  server.send(400, "application/json", j);
}

// Every field is required so a partial save cannot silently keep a stale
// value: the page always sends the full set from /api/tuning.
void handleTuningSet() {
  long escapeStraightMs, escapeRotateMs, escapeRotatePwm, searchSpinMs,
      searchAdvanceMs, escapeClearMs, holdMs, tofTriggerMm, tofReleaseMm,
      tofMinMm, tofMaxMm, tofCloseMm, tofConfirm, searchSpin, searchAdvance,
      attackSpeed;
  if (!tuningArg("escapeStraightMs", 0, 5000, escapeStraightMs))
    return tuningError("escapeStraightMs");
  if (!tuningArg("escapeRotateMs", 0, 5000, escapeRotateMs))
    return tuningError("escapeRotateMs");
  if (!tuningArg("escapeRotatePwm", 0, 100, escapeRotatePwm))
    return tuningError("escapeRotatePwm");
  if (!tuningArg("searchSpinMs", 50, 20000, searchSpinMs))
    return tuningError("searchSpinMs");
  if (!tuningArg("searchAdvanceMs", 50, 20000, searchAdvanceMs))
    return tuningError("searchAdvanceMs");
  if (!tuningArg("escapeClearMs", 0, 5000, escapeClearMs))
    return tuningError("escapeClearMs");
  if (!tuningArg("holdMs", 0, 10000, holdMs)) return tuningError("holdMs");
  if (!tuningArg("tofTriggerMm", 10, 900, tofTriggerMm))
    return tuningError("tofTriggerMm");
  if (!tuningArg("tofReleaseMm", 10, 900, tofReleaseMm))
    return tuningError("tofReleaseMm");
  if (!tuningArg("tofMinMm", 5, 899, tofMinMm)) return tuningError("tofMinMm");
  if (!tuningArg("tofMaxMm", 6, 900, tofMaxMm)) return tuningError("tofMaxMm");
  if (!tuningArg("tofCloseMm", 5, 900, tofCloseMm))
    return tuningError("tofCloseMm");
  if (!tuningArg("tofConfirm", 1, 10, tofConfirm)) return tuningError("tofConfirm");
  if (!tuningArg("searchSpin", 0, 100, searchSpin)) return tuningError("searchSpin");
  if (!tuningArg("searchAdvance", 0, 100, searchAdvance))
    return tuningError("searchAdvance");
  if (!tuningArg("attackSpeed", 0, 100, attackSpeed))
    return tuningError("attackSpeed");
  // Ordered window: a target must be able to enter at the trigger, stay
  // pushed up to the release, and never read outside min..max.
  if (tofMinMm >= tofMaxMm || tofTriggerMm < tofMinMm ||
      tofTriggerMm > tofReleaseMm || tofReleaseMm > tofMaxMm)
    return tuningError("tofWindow");

  Command c{};
  c.kind = CommandKind::TuningSet;
  c.tuning.escapeStraightMs = uint16_t(escapeStraightMs);
  c.tuning.escapeRotateMs = uint16_t(escapeRotateMs);
  c.tuning.escapeRotatePwm = int8_t(escapeRotatePwm);
  c.tuning.searchSpinMs = uint16_t(searchSpinMs);
  c.tuning.searchAdvanceMs = uint16_t(searchAdvanceMs);
  c.tuning.escapeClearMs = uint16_t(escapeClearMs);
  c.tuning.holdMs = uint16_t(holdMs);
  c.tuning.tofTriggerMm = uint16_t(tofTriggerMm);
  c.tuning.tofReleaseMm = uint16_t(tofReleaseMm);
  c.tuning.tofMinMm = uint16_t(tofMinMm);
  c.tuning.tofMaxMm = uint16_t(tofMaxMm);
  c.tuning.tofCloseMm = uint16_t(tofCloseMm);
  c.tuning.tofConfirm = uint8_t(tofConfirm);
  c.tuning.searchSpin = int8_t(searchSpin);
  c.tuning.searchAdvance = int8_t(searchAdvance);
  c.tuning.attackSpeed = int8_t(attackSpeed);
  post(c);
  sendJson("{\"ok\":1}");
}

// ---------------------------------------------------------------------------
// OTA
// ---------------------------------------------------------------------------
void uploadHandler() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    uploadAccepted = controlSnapshot().state == State::Idle;
    if (!uploadAccepted) return;
    controlSetInhibited(true);
    if (!Update.begin(u.totalSize, U_FLASH)) {
      uploadAccepted = false;
      Serial.printf("web OTA begin failed: %s\n", Update.errorString());
    }
    return;
  }
  if (u.status == UPLOAD_FILE_WRITE && uploadAccepted) {
    if (Update.write(u.buf, u.currentSize) != u.currentSize) uploadAccepted = false;
    return;
  }
  if (u.status == UPLOAD_FILE_END && uploadAccepted) {
    uploadAccepted = Update.end(true);
  }
}

void uploadDone() {
  if (!uploadAccepted) {
    controlSetInhibited(false);
    server.send(409, "text/plain", "只可在 Idle 狀態更新");
    return;
  }
  server.send(200, "text/plain", "ok");
  delay(200);
  ESP.restart();
}

void beginWifi() {
  const bool sta = WIFI_SSID[0] != '\0';
  WiFi.setAutoReconnect(sta);
  WiFi.mode(sta ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  WiFi.softAPsetHostname("bottlesumo");
  if (sta) {
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("STA joining \"%s\"\n", WIFI_SSID);
  }
  if (!mdnsStarted && MDNS.begin("bottlesumo")) {
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
  }
  Serial.printf("AP %s  http://bottlesumo/\n", WiFi.softAPIP().toString().c_str());
}

void maintainWifi(uint32_t now) {
  if (WIFI_SSID[0] == '\0' || WiFi.status() == WL_CONNECTED) return;
  if (now - lastWifiTry < 10000) return;
  lastWifiTry = now;
  WiFi.reconnect();
}

} // namespace

void netBegin() {
  beginWifi();

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  if (OTA_PASSWORD[0] != '\0') ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([] {
    controlSetInhibited(true);
    Serial.println("OTA: upload starting");
  });
  ArduinoOTA.onEnd([] { Serial.println("OTA: done"); });
  ArduinoOTA.onError([](ota_error_t error) {
    controlSetInhibited(false);
    Serial.printf("OTA: error %u\n", unsigned(error));
  });
  ArduinoOTA.begin();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/start", HTTP_POST, handleStart);
  server.on("/api/stop", HTTP_POST, handleStop);
  server.on("/api/debug", HTTP_POST, handleDebug);
  server.on("/api/debug/drive", HTTP_POST, handleDrive);
  server.on("/api/calibrate", HTTP_POST, handleCalibrate);
  server.on("/api/threshold", HTTP_POST, handleThreshold);
  server.on("/api/threshold/clear", HTTP_POST, handleThresholdClear);
  server.on("/api/route", HTTP_GET, handleRouteGet);
  server.on("/api/route", HTTP_POST, handleRouteSet);
  server.on("/api/route/reset", HTTP_POST, handleRouteReset);
  server.on("/api/tuning", HTTP_GET, handleTuningGet);
  server.on("/api/tuning", HTTP_POST, handleTuningSet);
  server.on("/api/update", HTTP_POST, uploadDone, uploadHandler);
  server.begin();
  Serial.println("web ready");
}

void netTask(void *arg) {
  (void)arg;
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    const uint32_t start = micros();
    ArduinoOTA.handle();
    server.handleClient();
    maintainWifi(millis());
    timingRecord(g_netTiming, micros() - start, 5000);
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(5));
  }
}

} // namespace bs
