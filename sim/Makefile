# Slice 1 — kernel, deterministic clock, timeline gates.
# Firmware sources are compiled unchanged; only the stubs and the hardware
# side of robot.h are ours. See PLAN-REV2.md.

CXX      ?= c++
CXXFLAGS  = -std=c++17 -O2 -ffp-contract=off -Wall -Wextra -Werror
FW        = ../firmware/bottlesumo_2026
INCLUDES  = -I$(FW) -Isrc -Istubs
BUILD     = build

# Stale objects after a firmware header change corrupted Snapshot copies once:
# rebuild every object when any firmware, harness or stub header changes.
HDRS = $(wildcard $(FW)/*.h) $(wildcard src/*.h) $(wildcard stubs/*.h) \
       $(wildcard stubs/freertos/*.h)

OBJS = $(BUILD)/main.o $(BUILD)/host_shim.o $(BUILD)/firmware_robot.o $(BUILD)/world.o $(BUILD)/control.o

all: $(BUILD)/bottlesumo-sim

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/main.o: src/main.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/host_shim.o: src/host_shim.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/firmware_robot.o: src/firmware_robot.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Firmware is not ours to make warning-free; keep its warnings visible but fatal.
$(BUILD)/world.o: src/world.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/control.o: $(FW)/control.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) -Wno-error $(INCLUDES) -c $< -o $@

$(BUILD)/bottlesumo-sim: $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

STL ?= /Users/wed/Downloads/robot-bottlesumo.stl
SCEN = S1 S2 S3 S4 S5A S5B S6 S7 S8 S9 S11 S12 S13 S14 S15 S16 S17 S19 S10

scenarios: all
	mkdir -p out
	@set -e; for s in $(SCEN); do ./$(BUILD)/bottlesumo-sim --scenario $$s --trace out/$$s.csv --metrics out/$$s.json; done

determinism: all
	./$(BUILD)/bottlesumo-sim --scenario S6 --trace out/det1.csv >/dev/null
	./$(BUILD)/bottlesumo-sim --scenario S6 --trace out/det2.csv >/dev/null
	cmp out/det1.csv out/det2.csv && echo "determinism: identical"

report: scenarios
	python3 tools/render_report.py out

geometry:
	mkdir -p geometry
	python3 tools/extract_geometry.py $(STL) > geometry/robot_geometry.json

golden: scenarios
	mkdir -p golden
	sha256sum $(addprefix out/,$(addsuffix .csv,$(SCEN))) > golden/sha256.txt

check-golden: scenarios
	sha256sum -c golden/sha256.txt

test: all scenarios determinism report check-golden

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
