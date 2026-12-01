# task_timing v40 (libdragon) - linked at 0x80600000 so that a game's 4 MiB RDRAM image can be restored underneath
BUILD_DIR = build
include $(N64_INST)/include/n64.mk
N64_LDFLAGS := $(subst -Tn64.ld,-T$(CURDIR)/n64_high.ld,$(N64_LDFLAGS))

all: task_timing_v40.z64
$(BUILD_DIR)/task_timing_v40.dfs: $(wildcard filesystem/*)
$(BUILD_DIR)/task_timing_v40.elf: $(BUILD_DIR)/main.o $(BUILD_DIR)/rsp_replay.o $(BUILD_DIR)/rsp_spin.o $(BUILD_DIR)/rsp_dmaloop.o $(BUILD_DIR)/rsp_dmagap.o
task_timing_v40.z64: N64_ROM_TITLE = "TASK TIMING V40"
task_timing_v40.z64: $(BUILD_DIR)/task_timing_v40.dfs
clean:
	rm -rf $(BUILD_DIR) task_timing_v40.z64
-include $(wildcard $(BUILD_DIR)/*.d)
.PHONY: all clean
