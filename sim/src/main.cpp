// Slice 1 harness: runs the unmodified control.cpp on a deterministic clock
// and checks the state timeline against the firmware's constants.
#include "sim.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "config.h"
#include "control.h"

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

bool near(uint32_t actual, uint32_t expected, uint32_t tol) {
  return actual >= expected - tol && actual <= expected + tol;
}

int fail(const char *what, int got) {
  printf("FAIL %s (index %d)\n", what, got);
  return 1;
}

} // namespace

int main(int argc, char **argv) {
  const char *check = "attack";
  int tof = -1;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--tof") && i + 1 < argc) {
      ++i;
      if (!strcmp(argv[i], "none")) tof = -1;
      else tof = atoi(argv[i]);
    } else if (!strcmp(argv[i], "--check") && i + 1 < argc) {
      check = argv[++i];
    } else if (!strcmp(argv[i], "--limit") && i + 1 < argc) {
      sim::run_limit_ms = uint32_t(strtoul(argv[++i], nullptr, 10));
    } else if (!strcmp(argv[i], "--ir") && i + 1 < argc) {
      sim::ir_void_mask = uint8_t(strtoul(argv[++i], nullptr, 0));
    }
  }

  sim::tof_mm = tof;
  sim::clock_ms = sim::start_ms;

  controlBegin();
  for (uint8_t ch = 0; ch < 4; ++ch) {
    Command cal{};
    cal.kind = CommandKind::Manual;
    cal.channel = ch;
    cal.value = 2048;
    cal.high = true;
    controlPost(cal);
  }
  Command start{};
  start.kind = CommandKind::StartA;
  controlPost(start);

  try {
    controlTask(nullptr);
  } catch (const sim::SimFinished &) {
    // expected
  }

  const std::vector<Trans> tr = parseTransitions();
  const uint32_t s = sim::start_ms;
  int rc = 0;

  const int iStart = find(tr, "start-delay");
  if (iStart < 0) return fail("no start-delay", iStart);
  if (!near(tr[size_t(iStart)].t, s, 10)) rc |= fail("start-delay time", iStart);

  const int iRoute = find(tr, "route");
  if (iRoute < 0) return fail("no route", iRoute);
  if (!near(tr[size_t(iRoute)].t, s + 1000, 30)) rc |= fail("route time", iRoute);

  const int iSearch = find(tr, "search");
  if (iSearch < 0) return fail("no search", iSearch);
  if (!near(tr[size_t(iSearch)].t, s + 9500, 60)) rc |= fail("search time", iSearch);

  const int iAttack = find(tr, "attack", tr[size_t(iSearch)].t);
  if (!strcmp(check, "attack")) {
    if (iAttack < 0) rc |= fail("expected attack", iAttack);
    else if (tr[size_t(iAttack)].t - tr[size_t(iSearch)].t > 20)
      rc |= fail("attack delay", iAttack);
  } else if (!strcmp(check, "search")) {
    if (iAttack >= 0) rc |= fail("expected no attack", iAttack);
  } else if (!strcmp(check, "timeout")) {
    const int iEnd = findWhy(tr, "round-end", "timeout");
    if (iEnd < 0) rc |= fail("expected timeout round-end", iEnd);
    else if (!near(tr[size_t(iEnd)].t, s + ROUND_MS, 60))
      rc |= fail("timeout time", iEnd);
  } else {
    printf("FAIL unknown --check %s\n", check);
    rc = 1;
  }

  printf("%s tof=%d check=%s ticks=%u transitions=%zu\n", rc ? "FAIL" : "PASS", tof,
         check, unsigned(sim::tick_count), tr.size());
  for (const Trans &t : tr) {
    printf("  +%5u %s (%s)\n", unsigned(t.t - s), t.name.c_str(), t.why.c_str());
  }
  return rc;
}
