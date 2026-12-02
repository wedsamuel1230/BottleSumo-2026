// Scenario runner: the unmodified control.cpp on a deterministic clock, with
// the 2-D world from world.cpp. One scenario per process (firmware state is
// process-global).
#include "sim.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <cmath>

#include "config.h"
#include "control.h"
#include "world.h"

using namespace bs;

namespace {

struct Trans {
  uint32_t t;
  std::string name;
  std::string why;
};

std::vector<Trans> parseTransitions() {
  std::vector<Trans> out;
  const std::string &log = sim::log();
  size_t pos = 0;
  while (pos < log.size()) {
    size_t end = log.find('\n', pos);
    if (end == std::string::npos) end = log.size();
    const std::string line = log.substr(pos, end - pos);
    pos = end + 1;
    const size_t sp = line.find(' ');
    if (sp == std::string::npos) continue;
    const uint32_t t = uint32_t(strtoul(line.c_str(), nullptr, 10));
    const std::string text = line.substr(sp + 1);
    if (text.rfind("state ", 0) != 0) continue;
    const size_t open = text.find(" (");
    if (open == std::string::npos) continue;
    Trans tr;
    tr.t = t;
    tr.name = text.substr(6, open - 6);
    const size_t close = text.find(')', open);
    tr.why = text.substr(open + 2, close - open - 2);
    out.push_back(tr);
  }
  return out;
}

int find(const std::vector<Trans> &tr, const char *name, uint32_t from = 0) {
  for (size_t i = 0; i < tr.size(); ++i) {
    if (tr[i].name == name && tr[i].t >= from) return int(i);
  }
  return -1;
}

int findWhy(const std::vector<Trans> &tr, const char *name, const char *why) {
  for (size_t i = 0; i < tr.size(); ++i) {
    if (tr[i].name == name && tr[i].why == why) return int(i);
  }
  return -1;
}

struct Row {
  int t;
  std::string state;
  int l, r;
  int truth;
};

std::vector<Row> loadTrace(const char *path) {
  std::vector<Row> rows;
  if (!path) return rows;
  FILE *f = fopen(path, "r");
  if (!f) return rows;
  char line[512];
  if (!fgets(line, sizeof(line), f)) { fclose(f); return rows; }
  while (fgets(line, sizeof(line), f)) {
    Row row;
    char state[32];
    double x, y, th;
    if (sscanf(line, "%d,%31[^,],%d,%d,%lf,%lf,%lf,%*u,%*u,%*u,%*u,%*u,%*u,%d,%*d",
               &row.t, state, &row.l, &row.r, &x, &y, &th, &row.truth) == 8) {
      row.state = state;
      rows.push_back(row);
    }
  }
  fclose(f);
  return rows;
}

bool near(uint32_t actual, uint32_t expected, uint32_t tol) {
  return actual >= expected - tol && actual <= expected + tol;
}

int fail(const char *what, int got) {
  printf("FAIL %s (index %d)\n", what, got);
  return 1;
}

struct Scenario {
  const char *name = "S9";
  char route = 'A';
  bool short_route = true;
  bool infinite = false;
  bool bottle = false;
  bool seam_void = false;
  double bottle_ahead = -1; // <0 none
  double start_x = -700, start_y = 600, start_theta = -40.60;
  int dropout_every = 0;
  int bottle_until = -1;
  int tof_stop_after = -1;
  int tof_override = -1;
  int void_after = -1;
  int void_until = -1;
  uint8_t void_mask = 0;
  uint32_t limit = 121000;
  const char *check = "attack";
};

Scenario preset(const char *name) {
  Scenario s;
  s.name = name;
  if (!strcmp(name, "S1")) {
    s.route = 'A'; s.short_route = false; s.bottle = true; s.bottle_ahead = -1;
    s.limit = 121000; s.check = "route";
  } else if (!strcmp(name, "S2")) {
    s.route = 'B'; s.short_route = false; s.bottle = true; s.bottle_ahead = -1;
    s.limit = 121000; s.check = "route";
  } else if (!strcmp(name, "S3") || !strcmp(name, "S4")) {
    s.route = name[1] == '4' ? 'B' : 'A'; s.short_route = false; s.bottle = true;
    s.start_x = 700; s.start_y = -600; s.start_theta = 139.40;
    s.limit = 121000; s.check = "route";
  } else if (!strcmp(name, "S10")) {
    s.bottle = true; s.bottle_ahead = 300; s.bottle_until = 1500;
    s.limit = 9500; s.check = "h3";
  } else if (!strcmp(name, "S5A") || !strcmp(name, "S5B")) {
    s.route = name[2] == 'B' ? 'B' : 'A'; s.short_route = false; s.infinite = true;
    s.bottle = false; s.limit = name[2] == 'B' ? 6300 : 7300; s.check = "kinematics";
  } else if (!strcmp(name, "S6")) {
    s.route = 'A'; s.short_route = false; s.infinite = true; s.bottle = true;
    s.bottle_ahead = 300; s.limit = 10000; s.check = "h5";
  } else if (!strcmp(name, "S7")) {
    s.bottle = true; s.bottle_ahead = 500; s.check = "range";
  } else if (!strcmp(name, "S8")) {
    s.bottle = true; s.bottle_ahead = 1100; s.check = "noattack";
  } else if (!strcmp(name, "S9")) {
    s.bottle = false; s.check = "noattack";
  } else if (!strcmp(name, "S11")) {
    s.bottle = true; s.bottle_ahead = 231; s.tof_stop_after = 2000; s.tof_override = 120;
    s.limit = 8000; s.check = "hold";
  } else if (!strcmp(name, "S12")) {
    s.bottle = false; s.void_after = 1500; s.void_until = 2100; s.void_mask = 0x1;
    s.limit = 5000; s.check = "h4-fixed";
  } else if (!strcmp(name, "S13")) {
    s.bottle = false; s.void_after = 1500; s.void_until = 2200; s.void_mask = 0x3;
    s.limit = 5000; s.check = "esc-back";
  } else if (!strcmp(name, "S14")) {
    s.bottle = false; s.void_after = 1500; s.void_until = 2200; s.void_mask = 0xC;
    s.limit = 5000; s.check = "esc-fwd";
  } else if (!strcmp(name, "S15")) {
    s.bottle = false; s.void_after = 1500; s.void_until = 2200; s.void_mask = 0x5;
    s.limit = 5000; s.check = "esc-arc";
  } else if (!strcmp(name, "S17")) {
    s.route = 'A'; s.short_route = false; s.bottle = false; s.limit = 121000;
    s.check = "route-completes";
  } else if (!strcmp(name, "S19")) {
    s.route = 'A'; s.short_route = false; s.bottle = false; s.seam_void = true;
    s.limit = 121000; s.check = "seam";
  } else if (!strcmp(name, "S16")) {
    s.bottle = false; s.void_after = 1500; s.void_mask = 0x7; s.limit = 5000;
    s.check = "three";
  }
  return s;
}

} // namespace

int main(int argc, char **argv) {
  Scenario sc;
  const char *trace = nullptr;
  const char *metrics = nullptr;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--scenario") && i + 1 < argc) {
      sc = preset(argv[++i]);
    } else if (!strcmp(argv[i], "--trace") && i + 1 < argc) {
      trace = argv[++i];
    } else if (!strcmp(argv[i], "--metrics") && i + 1 < argc) {
      metrics = argv[++i];
    } else if (!strcmp(argv[i], "--tof") && i + 1 < argc) {
      ++i;
      sim::tof_mm = strcmp(argv[i], "none") ? atoi(argv[i]) : -1;
    } else if (!strcmp(argv[i], "--limit") && i + 1 < argc) {
      sc.limit = uint32_t(strtoul(argv[++i], nullptr, 10));
    } else if (!strcmp(argv[i], "--check") && i + 1 < argc) {
      sc.check = argv[++i];
    }
  }

  // World setup.
  sim::world_config = sim::WorldConfig{};
  sim::world_config.infinite = sc.infinite;
  sim::world_config.bottle = sc.bottle;
  sim::world_config.start_x = sc.start_x;
  sim::world_config.start_y = sc.start_y;
  sim::world_config.start_theta_deg = sc.start_theta;
  sim::world_config.seam_void = sc.seam_void;
  if (sc.bottle) {
    if (sc.bottle_ahead >= 0) {
      const double th = sim::world_config.start_theta_deg * M_PI / 180.0;
      sim::world_config.bottle_x = sim::world_config.start_x + sc.bottle_ahead * cos(th);
      sim::world_config.bottle_y = sim::world_config.start_y + sc.bottle_ahead * sin(th);
    }
  }
  sim::worldReset();
  sim::tof_stop_after_ms = sc.tof_stop_after;
  sim::tof_override = sc.tof_override;
  sim::dropout_every = sc.dropout_every;
  sim::bottle_until_ms = sc.bottle_until;
  sim::void_after_ms = sc.void_after;
  sim::void_until_ms = sc.void_until;
  sim::void_mask = sc.void_mask;
  if (trace) sim::traceOpen(trace);

  sim::clock_ms = sim::start_ms;
  sim::run_limit_ms = sc.limit;

  controlBegin();
  for (uint8_t ch = 0; ch < 4; ++ch) {
    Command cal{};
    cal.kind = CommandKind::Manual;
    cal.channel = ch;
    cal.value = 2048;
    cal.high = true;
    controlPost(cal);
  }
  if (sc.short_route) {
    Command route{};
    route.kind = CommandKind::RouteSet;
    route.routeDiv = 0;
    route.route.count = 1;
    route.route.seg[0] = Segment{0, 0, 10};
    controlPost(route);
  }
  Command start{};
  start.kind = sc.route == 'B' ? CommandKind::StartB : CommandKind::StartA;
  controlPost(start);

  try {
    controlTask(nullptr);
  } catch (const sim::SimFinished &) {
  }

  // The forced-void window ends by itself: worldStep recomputes IR each tick.
  const std::vector<Trans> tr = parseTransitions();
  const uint32_t s = sim::start_ms;
  int rc = 0;

  if (!strcmp(sc.check, "kinematics")) {
    // Kinematics oracle from PLAN-REV2.md §3.4 (free run of the route table).
    const double x = sc.route == 'B' ? -355.24 : 158.11;
    const double y = sc.route == 'B' ? -516.98 : -426.41;
    const double th = sc.route == 'B' ? -86.07 : -97.65;
    const double dx = sim::world.pose.x - x;
    const double dy = sim::world.pose.y - y;
    const double dth = sim::world.pose.theta * 180.0 / M_PI - th;
    if (fabs(dx) > 2.0 || fabs(dy) > 2.0 || fabs(dth) > 0.02) {
      printf("FAIL kinematics dx=%.3f dy=%.3f dtheta=%.4f\n", dx, dy, dth);
      rc = 1;
    }
  }

  if (!strcmp(sc.check, "route")) {
    const int iRoute = find(tr, "route");
    const int iStart = find(tr, "start-delay");
    if (iStart < 0) rc |= fail("no start-delay", iStart);
    else if (!near(tr[size_t(iStart)].t, s, 10)) rc |= fail("start-delay time", iStart);
    if (iRoute < 0) rc |= fail("no route", iRoute);
    else if (!near(tr[size_t(iRoute)].t, s + 1000, 30)) rc |= fail("route time", iRoute);
    // A route either completes (search) or is interrupted by an edge/round end.
    if (find(tr, "search") < 0 && find(tr, "escape") < 0 && find(tr, "round-end") < 0)
      rc |= fail("route never ended", -1);
  } else if (!strcmp(sc.check, "attack")) {
    const int iSearch = find(tr, "search");
    const int iAttack = iSearch >= 0 ? find(tr, "attack", tr[size_t(iSearch)].t) : -1;
    if (iSearch < 0) rc |= fail("no search", iSearch);
    if (iAttack < 0) rc |= fail("expected attack", iAttack);
    else if (tr[size_t(iAttack)].t - tr[size_t(iSearch)].t > 20) rc |= fail("attack delay", iAttack);
  } else if (!strcmp(sc.check, "range")) {
    const int iAttack = find(tr, "attack");
    if (iAttack < 0) rc |= fail("expected attack on a real target", iAttack);
    else if (sim::first_attack_truth < 1 || sim::first_attack_truth > 350)
      rc |= fail("attack outside 1..350 mm", sim::first_attack_truth);
  } else if (!strcmp(sc.check, "empty")) {
    const int iAttack = find(tr, "attack");
    if (iAttack < 0) rc |= fail("expected attack on an empty window", iAttack);
    else if (sim::first_attack_truth != -1)
      rc |= fail("attack had a valid truth", sim::first_attack_truth);
  } else if (!strcmp(sc.check, "noattack")) {
    const int iAttack = find(tr, "attack");
    if (iAttack >= 0) rc |= fail("expected no attack", iAttack);
  } else if (!strcmp(sc.check, "hold")) {
    const int iHold = find(tr, "hold");
    if (iHold < 0) rc |= fail("expected hold", iHold);
  } else if (!strcmp(sc.check, "h4-fixed")) {
    const int iEsc = find(tr, "escape");
    if (iEsc < 0) rc |= fail("expected escape", iEsc);
    const int iSearch = find(tr, "search", iEsc >= 0 ? tr[size_t(iEsc)].t : 0);
    if (iSearch < 0) rc |= fail("escape never cleared", iSearch);
    const int iAttack = iSearch >= 0 ? find(tr, "attack", tr[size_t(iSearch)].t) : -1;
    if (iAttack >= 0) rc |= fail("attack after escape on an empty window", iAttack);
  } else if (!strcmp(sc.check, "esc-back") || !strcmp(sc.check, "esc-fwd") ||
             !strcmp(sc.check, "esc-arc")) {
    const std::vector<Row> rows = loadTrace(trace);
    int start = -1;
    for (size_t i = 0; i < rows.size(); ++i) {
      if (rows[i].state == "escape") { start = int(i); break; }
    }
    if (start < 0) {
      rc |= fail("no escape", start);
    } else {
      const int expectL = !strcmp(sc.check, "esc-back") ? -70
                          : !strcmp(sc.check, "esc-fwd") ? 70
                                                         : -55;
      const int expectR = !strcmp(sc.check, "esc-back") ? -70
                          : !strcmp(sc.check, "esc-fwd") ? 70
                                                         : -20;
      const int window = !strcmp(sc.check, "esc-arc") ? 60 : 600;
      const int t0 = rows[size_t(start)].t;
      for (size_t i = size_t(start); i < rows.size() && rows[i].t - t0 <= window; ++i) {
        if (rows[i].l != expectL || rows[i].r != expectR) {
          rc |= fail("escape command mismatch", rows[i].t - t0);
          break;
        }
      }
    }
  } else if (!strcmp(sc.check, "h5")) {
    const int iAttack = find(tr, "attack");
    const int iSearch = find(tr, "search");
    if (iSearch < 0) rc |= fail("no search", iSearch);
    if (iAttack >= 0 && (iSearch < 0 || iAttack < iSearch))
      rc |= fail("attack during route (H5)", iAttack);
    bool visible = false;
    for (const Row &r : loadTrace(trace)) {
      if (r.state == "route" && r.truth >= 1 && r.truth <= 350) { visible = true; break; }
    }
    if (!visible) rc |= fail("route never saw a target in trigger range", -1);
  } else if (!strcmp(sc.check, "h3")) {
    const int iAttack = find(tr, "attack");
    const int iSearch = iAttack >= 0 ? find(tr, "search", tr[size_t(iAttack)].t) : -1;
    if (iSearch < 0) {
      rc |= fail("target loss did not return to search", iSearch);
    } else {
      bool spin = false;
      for (const Row &r : loadTrace(trace)) {
        if (r.t + int(s) >= int(tr[size_t(iSearch)].t) && r.state == "search" &&
            r.l == -r.r && r.l != 0) {
          spin = true;
          break;
        }
      }
      if (!spin) rc |= fail("search never reached a spin phase (H3)", iSearch);
    }
  } else if (!strcmp(sc.check, "seam")) {
    // A false escape at the joint is the documented risk; record when it fires.
    const int iEsc = find(tr, "escape");
    if (iEsc < 0) rc |= fail("seam did not trigger an escape (unexpected)", iEsc);
  } else if (!strcmp(sc.check, "route-completes")) {
    const int iSearch = find(tr, "search");
    const int iEsc = find(tr, "escape");
    if (iSearch < 0) rc |= fail("route never completed", iSearch);
    else if (iEsc >= 0 && iEsc < iSearch) rc |= fail("route escaped before completing", iEsc);
  } else if (!strcmp(sc.check, "three")) {
    const int iEnd = findWhy(tr, "round-end", "3+ edges");
    if (iEnd < 0) rc |= fail("expected 3+ round-end", iEnd);
  } else if (!strcmp(sc.check, "kinematics")) {
    // handled above
  } else {
    printf("FAIL unknown check %s\n", sc.check);
    rc = 1;
  }

  if (metrics) {
    FILE *m = fopen(metrics, "w");
    if (m) {
      fprintf(m,
              "{\"scenario\":\"%s\",\"route\":\"%c\",\"check\":\"%s\",\"result\":\"%s\","
              "\"end_x\":%.3f,\"end_y\":%.3f,\"end_theta_deg\":%.3f,"
              "\"cog_outside\":%d,\"ticks\":%u}\n",
              sc.name, sc.route, sc.check, rc ? "FAIL" : "PASS", sim::world.pose.x,
              sim::world.pose.y, sim::world.pose.theta * 180.0 / M_PI,
              sim::world.cog_outside ? 1 : 0, unsigned(sim::tick_count));
      fclose(m);
    }
  }

  printf("%s %s route=%c check=%s ticks=%u transitions=%zu end=(%.1f,%.1f,%.2f)\n",
         rc ? "FAIL" : "PASS", sc.name, sc.route, sc.check, unsigned(sim::tick_count),
         tr.size(), sim::world.pose.x, sim::world.pose.y,
         sim::world.pose.theta * 180.0 / M_PI);
  for (const Trans &t : tr) {
    printf("  +%5u %s (%s)\n", unsigned(t.t - s), t.name.c_str(), t.why.c_str());
  }
  return rc;
}
