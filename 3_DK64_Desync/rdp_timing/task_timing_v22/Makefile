# task_timing v22 (libdragon) - linked at 0x80600000 so that a game's 4 MiB RDRAM image can be restored underneath
BUILD_DIR = build
include $(N64_INST)/include/n64.mk
N64_LDFLAGS := $(subst -Tn64.ld,-T$(CURDIR)/n64_high.ld,$(N64_LDFLAGS))

all: task_timing_v22.z64
$(BUILD_DIR)/task_timing_v22.dfs: $(wildcard filesystem/*)
$(BUILD_DIR)/task_timing_v22.elf: $(BUILD_DIR)/main.o $(BUILD_DIR)/rsp_replay.o
task_timing_v22.z64: N64_ROM_TITLE = "TASK TIMING V22"
task_timing_v22.z64: $(BUILD_DIR)/task_timing_v22.dfs
clean:
	rm -rf $(BUILD_DIR) task_timing_v22.z64
-include $(wildcard $(BUILD_DIR)/*.d)
.PHONY: all clean
