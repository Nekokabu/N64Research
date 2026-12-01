# task_timing v26 (libdragon) - linked at 0x80600000 so that a game's 4 MiB RDRAM image can be restored underneath
BUILD_DIR = build
include $(N64_INST)/include/n64.mk
N64_LDFLAGS := $(subst -Tn64.ld,-T$(CURDIR)/n64_high.ld,$(N64_LDFLAGS))

all: task_timing_v26.z64
$(BUILD_DIR)/task_timing_v26.dfs: $(wildcard filesystem/*)
$(BUILD_DIR)/task_timing_v26.elf: $(BUILD_DIR)/main.o $(BUILD_DIR)/rsp_replay.o $(BUILD_DIR)/rsp_spin.o
task_timing_v26.z64: N64_ROM_TITLE = "TASK TIMING V26"
task_timing_v26.z64: $(BUILD_DIR)/task_timing_v26.dfs
clean:
	rm -rf $(BUILD_DIR) task_timing_v26.z64
-include $(wildcard $(BUILD_DIR)/*.d)
.PHONY: all clean
