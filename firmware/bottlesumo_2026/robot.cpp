// robot.cpp — motors, IR sampling and the single VL53L0X head.
#include "robot.h"

#include <Wire.h>
#include "config.h"
#include "control.h"
#include "vl53l0x.h"

namespace bs {
namespace {

bool pwmReady = false;    // LEDC attached; false falls back to on/off

// Forward odometry. The motors have no usable encoder in this firmware, so
// this is commanded forward time weighted by duty. It is a repeatable tuning
// number, not a measured distance; FORWARD_MM_PER_S converts it.
portMUX_TYPE forwardMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t forwardDutyMs = 0; // milliseconds x percent
uint32_t forwardLastAt = 0;
uint8_t forwardDuty = 0;
bool forwardActive = false;

void closeForward(uint32_t now) {
  if (!forwardActive) return;
  forwardDutyMs += (now - forwardLastAt) * forwardDuty;
  forwardActive = false;
}

// ---------------------------------------------------------------------------
// Motors — direct port of firmware/movement_test's bench-proven layer.
// PWM = GPIO10/13, DIR = GPIO11/14, input active-low, duty 0..255 (0 = full).
// ---------------------------------------------------------------------------
constexpr uint8_t DUTY_MAX = 255;

uint8_t idleDuty() { return PWM_ACTIVE_LOW[0] ? DUTY_MAX : 0; }

uint8_t rawDuty(uint8_t wheel, uint8_t duty) {
  return PWM_ACTIVE_LOW[wheel] ? uint8_t(DUTY_MAX - duty) : duty;
}

void parkAllPins() {
  for (uint8_t i = 0; i < 2; ++i) {
    pinMode(PIN_PWM[i], OUTPUT);
    digitalWrite(PIN_PWM[i], idleDuty() >= 128 ? HIGH : LOW);
    pinMode(PIN_DIR[i], OUTPUT);
    digitalWrite(PIN_DIR[i], LOW);
  }
}

void attachPwm() {
  const bool left = ledcAttach(PIN_PWM[0], PWM_HZ, PWM_BITS);
  const bool right = ledcAttach(PIN_PWM[1], PWM_HZ, PWM_BITS);
  pwmReady = left && right;
  if (!pwmReady) {
    ledcDetach(PIN_PWM[0]);
    ledcDetach(PIN_PWM[1]);
    for (uint8_t i = 0; i < 2; ++i) pinMode(PIN_PWM[i], OUTPUT);
  }
  Serial.printf("PWM %s (L GPIO%u, R GPIO%u, %lu Hz, %u bit)\n",
                pwmReady ? "ok" : "FAIL", PIN_PWM[0], PIN_PWM[1],
                (unsigned long)PWM_HZ, PWM_BITS);
}

void writePwm(uint8_t wheel, uint8_t duty) {
  if (pwmReady) {
    ledcWrite(PIN_PWM[wheel], rawDuty(wheel, duty));
  } else {
    digitalWrite(PIN_PWM[wheel], rawDuty(wheel, duty) >= 128 ? HIGH : LOW);
  }
}

void stopMotors() {
  writePwm(0, 0);
  writePwm(1, 0);
}

// Signed duty per wheel, -255..255, exactly like movement_test's Drive.
struct Drive {
  int left = 0;
  int right = 0;
};
Drive drive;

void applyOutputs() {
  const int duty[2] = {drive.left, drive.right};
  for (uint8_t i = 0; i < 2; ++i) {
    const int magnitude = duty[i] < 0 ? -duty[i] : duty[i];
    if (magnitude == 0) {
      writePwm(i, 0); // rest the PWM input, leave DIR alone
      continue;
    }
    const bool forwards = duty[i] > 0;
    digitalWrite(PIN_DIR[i], (forwards == FORWARD_LEVEL[i]) ? HIGH : LOW);
    writePwm(i, uint8_t(magnitude));
  }
}

// Percent command (-100..100) mapped onto the movement-test duty scale.
void setDrivePercent(int8_t left, int8_t right) {
  drive.left = int(left) * DUTY_MAX / 100;
  drive.right = int(right) * DUTY_MAX / 100;
}

// ---------------------------------------------------------------------------
// ToF
// ---------------------------------------------------------------------------
VL53L0X tof;
bool tofOk = false;
bool tofBusy = false;
bool tofStarted = false;
uint32_t tofStartedAt = 0;
uint8_t tofHits = 0;
uint16_t tofLast = 0;
const char *tofFail = nullptr;

bool i2cAck(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

// After a warm reset the module keeps the address the previous boot assigned,
// so probing 0x29 would fail forever. Move it back through register 0x8A.
void recoverAddress() {
  if (i2cAck(0x29)) return;
  for (uint8_t address = 0x30; address <= 0x32; ++address) {
    if (!i2cAck(address)) continue;
    Wire.beginTransmission(address);
    Wire.write(uint8_t(0x8A));
    Wire.write(uint8_t(0x29));
    Wire.endTransmission();
    delay(5);
    if (i2cAck(0x29)) return;
  }
}

} // namespace

void robotBegin() {
  // Park the PWM input at its resting level before anything else: with an
  // active-low driver a low output would run the wheel.
  parkAllPins();
  for (uint8_t pin : PIN_LED) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  for (uint8_t pin : PIN_IR) pinMode(pin, INPUT);
  pinMode(PIN_BUTTON_A, INPUT);
  pinMode(PIN_BUTTON_B, INPUT);

  attachPwm();
  stopMotors();

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(5);
}

void robotStop() {
  portENTER_CRITICAL(&forwardMux);
  closeForward(millis());
  portEXIT_CRITICAL(&forwardMux);
  drive = Drive{};
  stopMotors();
}

void motorCommand(int8_t left, int8_t right, uint32_t now) {
  portENTER_CRITICAL(&forwardMux);
  closeForward(now);
  const bool forward = left > 0 && right > 0;
  forwardActive = forward;
  forwardDuty = forward ? uint8_t(left < right ? left : right) : 0;
  forwardLastAt = now;
  portEXIT_CRITICAL(&forwardMux);
  setDrivePercent(left, right);
  applyOutputs();
}

// movement_test re-applies its outputs on every loop; do the same each tick so
// nothing can leave the bridge in a half-written state.
void robotReapply() { applyOutputs(); }

uint32_t robotForwardMs() {
  portENTER_CRITICAL(&forwardMux);
  const uint32_t value = forwardDutyMs / 100u;
  portEXIT_CRITICAL(&forwardMux);
  return value;
}

uint32_t robotForwardCm() {
  portENTER_CRITICAL(&forwardMux);
  const uint32_t ms = forwardDutyMs / 100u;
  portEXIT_CRITICAL(&forwardMux);
  return uint32_t((uint64_t(ms) * FORWARD_MM_PER_S) / 10000u);
}

void robotResetForward() {
  portENTER_CRITICAL(&forwardMux);
  forwardDutyMs = 0;
  forwardActive = false;
  forwardDuty = 0;
  forwardLastAt = millis();
  portEXIT_CRITICAL(&forwardMux);
}

void irRead(uint16_t out[4]) {
  for (uint8_t i = 0; i < 4; ++i) out[i] = uint16_t(analogRead(PIN_IR[i]));
}

bool tofBegin() {
  tofFail = nullptr;
  pinMode(PIN_TOF_XSHUT, OUTPUT);
  digitalWrite(PIN_TOF_XSHUT, LOW);
  delay(10);
  recoverAddress();
  pinMode(PIN_TOF_XSHUT, INPUT); // the module's own pull-up releases reset
  delay(10);
  if (!tof.begin(Wire)) { tofFail = "probe 0x29"; return false; }
  if (!tof.init()) { tofFail = "init"; return false; }
  if (!tof.setAddress(TOF_ADDRESS)) { tofFail = "setAddress"; return false; }
  if (!tof.setMeasurementTimingBudget(33000)) { tofFail = "timing budget"; return false; }
  if (!tof.healthy()) { tofFail = "I2C transport"; return false; }
  tofOk = true;
  tofBusy = false;
  tofHits = 0;
  return true;
}

bool tofService(uint32_t now, uint16_t &mm) {
  const Tuning tune = controlTuning();
  if (!tofOk) return false;
  if (!tofBusy) {
    if (!tof.startSingle()) {
      tofOk = false;
      tofFail = "startSingle";
      return false;
    }
    tofBusy = true;
    tofStartedAt = now;
    return false;
  }
  if (now - tofStartedAt > TOF_TIMEOUT_MS) {
    tofOk = false;
    tofFail = "timeout";
    tofBusy = false;
    return false;
  }
  bool ready = false;
  if (!tof.dataReady(ready)) { tofOk = false; tofFail = "dataReady"; return false; }
  if (!ready) return false;

  uint16_t value = 0;
  uint8_t status = 0;
  if (!tof.readResult(value, status)) {
    tofOk = false;
    tofFail = "readResult";
    tofBusy = false;
    return false;
  }
  tofBusy = false;
  const bool valid = status == 11 && value >= tune.tofMinMm && value <= tune.tofMaxMm;
  if (!valid) {
    // No range to offer: keep the control layer's last valid sample (and let
    // it go stale) instead of publishing 0, which reads as "target at 0 mm".
    tofHits = 0;
    tofLast = 0;
    return false;
  }
  tofHits = uint8_t(min<int>(tune.tofConfirm, tofHits + 1));
  if (tofHits < tune.tofConfirm) {
    tofLast = 0;
    return false;
  }
  tofLast = value;
  mm = value;
  return true;
}

bool tofHealthy() { return tofOk; }
const char *tofError() { return tofFail ? tofFail : ""; }

} // namespace bs
