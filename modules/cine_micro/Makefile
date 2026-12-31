# Magic Lantern cuts the name of a module after 8 letters, so the file is cine_mic.mo
MODULE_NAME = cine_mic
FOLDERS = src src/diagrams src/stand_in
MODULE_OBJS = $(addprefix $(BUILD_DIR)/src/, cine.o cine_canon_api.o cine_core.o cine_crc.o cine_hooks_driver.o)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/diagrams/, \
    cine_scale.o cine_waveform.o cine_waveform_driver.o cine_waveform_layer_driver.o cine_waveform_open_driver.o \
    cine_waveform_plan.o cine_waveform_program.o)
TOP_DIR = ../..

# include modules environment
include $(TOP_DIR)/modules/Makefile

# modules/Makefile makes no folder below build, as in modules/lua/Makefile
$(shell mkdir -p $(addprefix $(BUILD_DIR)/,$(FOLDERS)))
CFLAGS += $(addprefix -I,$(FOLDERS))
# Thumb code: Canon's program jumps into it
CFLAGS += -march=armv7-a -mthumb
# cine.c watches the memory of the maps by itself, before the first opening
CFLAGS += -DCONFIG_CINE_MEMORY_CHECK
# as many patches as this file allows
CFLAGS += -DCONFIG_MAX_PATCHES=$(shell awk '/define CONFIG_MAX_PATCHES/ { print $$3 }' $(TOP_DIR)/platform/R6.190/internals.h)
# another camera, see cine_camera.h
CFLAGS += $(CFLAGS_CAMERA)

# one section instead of three, for the memory: see the file
$(BUILD_DIR)/$(MODULE_NAME).mo: LD += -T one_block.ld
$(BUILD_DIR)/$(MODULE_NAME).mo: one_block.ld

# Magic Lantern links all modules into one program, and the module cine has the same names in it: here only what Magic Lantern looks for stays public.
# modules/Makefile wants files with the name of the folder, and puts those into modules/build. The real one is put there too
$(BUILD_DIR)/module_complete: $(BUILD_DIR)/names_done
$(BUILD_DIR)/names_done: $(BUILD_DIR)/$(MODULE_NAME).mo $(BUILD_DIR)/$(MODULE_NAME).sym $(BUILD_DIR)/$(MODULE_NAME).dep
	$(OBJCOPY) -w --keep-global-symbol='__module_*' $<
	$(CP) $< $(BUILD_DIR)/cine_micro.mo
	: > $(BUILD_DIR)/cine_micro.sym
	$(CP) $(BUILD_DIR)/$(MODULE_NAME).dep $(BUILD_DIR)/cine_micro.dep
	mkdir -p ../$(BUILD_DIR) && $(CP) $< ../$(BUILD_DIR)/
	touch $@

.DEFAULT_GOAL := $(BUILD_DIR)/module_complete
