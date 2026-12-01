# cpu_timing v19 (libdragon) - linked at 0x80600000 so that megabytes 1 to 5 are free for the cache line tests
BUILD_DIR = build
include $(N64_INST)/include/n64.mk
N64_LDFLAGS := $(subst -Tn64.ld,-T$(CURDIR)/n64_high.ld,$(N64_LDFLAGS))

all: cpu_timing_v19.z64
$(BUILD_DIR)/cpu_timing_v19.elf: $(BUILD_DIR)/main.o
cpu_timing_v19.z64: N64_ROM_TITLE = "CPU TIMING V19"
clean:
	rm -rf $(BUILD_DIR) cpu_timing_v19.z64
-include $(wildcard $(BUILD_DIR)/*.d)
.PHONY: all clean
