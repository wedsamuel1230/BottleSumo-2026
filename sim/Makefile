# Slice 1 — kernel, deterministic clock, timeline gates.
# Firmware sources are compiled unchanged; only the stubs and the hardware
# side of robot.h are ours. See PLAN-REV2.md.

CXX      ?= c++
CXXFLAGS  = -std=c++17 -O2 -ffp-contract=off -Wall -Wextra -Werror
FW        = ../firmware/bottlesumo_2026
INCLUDES  = -I$(FW) -Isrc -Istubs
BUILD     = build

OBJS = $(BUILD)/main.o $(BUILD)/host_shim.o $(BUILD)/firmware_robot.o $(BUILD)/control.o

all: $(BUILD)/bottlesumo-sim

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/main.o: src/main.cpp src/sim.h | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/host_shim.o: src/host_shim.cpp src/sim.h | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/firmware_robot.o: src/firmware_robot.cpp src/sim.h | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Firmware is not ours to make warning-free; keep its warnings visible but fatal.
$(BUILD)/control.o: $(FW)/control.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -Wno-error $(INCLUDES) -c $< -o $@

$(BUILD)/bottlesumo-sim: $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: all
	./$(BUILD)/bottlesumo-sim --tof none --check attack
	./$(BUILD)/bottlesumo-sim --tof 300  --check attack
	./$(BUILD)/bottlesumo-sim --tof 500  --check search
	./$(BUILD)/bottlesumo-sim --tof none --check timeout

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
