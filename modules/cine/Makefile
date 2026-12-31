MODULE_NAME = cine
FOLDERS = src src/diagrams src/overlays src/menu src/quick_row src/memory_check src/selftest
MODULE_OBJS = $(addprefix $(BUILD_DIR)/src/, \
    cine.o cine_canon_api.o cine_core.o cine_crc.o cine_hooks_driver.o cine_log.o)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/diagrams/, \
    cine_canon_histogram.o cine_cie.o cine_drawn.o cine_picture_lines_driver.o cine_playback.o cine_scale.o cine_trace.o \
    cine_waveform.o cine_waveform_driver.o cine_waveform_layer_driver.o cine_waveform_open_driver.o cine_waveform_plan.o \
    cine_waveform_program.o cine_waveform_task.o)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/overlays/, \
    cine_false_color.o cine_level_ranges_driver.o cine_markers.o cine_markers_plan.o)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/menu/, \
    cine_dialog.o cine_dialog_canon_api.o cine_dialog_items.o cine_dialog_table.o cine_menu_digits.o cine_menu_rows.o \
    cine_menu_settings.o cine_page.o cine_page_rows.o cine_panel.o cine_panel_go.o cine_panel_lines.o)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/quick_row/, \
    cine_quick_drag.o cine_quick_hint.o cine_quick_hold.o cine_quick_items.o cine_quick_keys.o cine_quick_line.o \
    cine_quick_row.o cine_quick_tap.o cine_quick_touch.o)
TOP_DIR = ../..

# Three parts that a build can leave out, for a smaller module: make CONFIG_CINE_MENU=n
#
# "Cine self-test" and "Cine self-test, long" on the page Debug: in the camera, they try all of these tools by themselves
CONFIG_CINE_SELFTEST ?= y
# The Canon-style menu: the same settings as on the page Cine, in the look of Canon's menu. It takes the place of "Battery info." there. n: that entry
# stays Canon's, and all is set on the page Cine and with the quick row
CONFIG_CINE_MENU ?= y
# "Memory Check" on the page Cine: does Canon use the memory into which the chip writes the diagrams? They wait until it has seen no change. n: they
# do not wait, so it is an error for a camera whose file (cine_<camera>_<firmware>.h) does not say CINE_MEMORY_PROVEN, as for the EOS R6 now
CONFIG_CINE_MEMORY_CHECK ?= y

ifeq ($(CONFIG_CINE_SELFTEST),y)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/selftest/, \
    cine_selftest.o cine_selftest_run.o cine_selftest_clip.o cine_selftest_long.o)
endif
ifeq ($(CONFIG_CINE_MENU),y)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/menu/, \
    cine_menu.o cine_menu_canon_api.o cine_menu_form.o cine_menu_number.o cine_menu_number_form.o)
MODULE_OBJS += $(BUILD_DIR)/src/quick_row/cine_quick_menu.o
endif
ifeq ($(CONFIG_CINE_MEMORY_CHECK),y)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/memory_check/, \
    cine_memory.o cine_memory_check.o)
endif
# Text over the picture and a log, for either of the two
ifneq ($(filter y,$(CONFIG_CINE_SELFTEST) $(CONFIG_CINE_MEMORY_CHECK)),)
MODULE_OBJS += $(addprefix $(BUILD_DIR)/src/selftest/, \
    cine_testkit.o cine_testkit_buttons.o cine_testkit_card.o cine_testkit_log.o)
endif

# include modules environment
include $(TOP_DIR)/modules/Makefile

# modules/Makefile makes no folder below build, as in modules/lua/Makefile
$(shell mkdir -p $(addprefix $(BUILD_DIR)/,$(FOLDERS)))
CFLAGS += $(addprefix -I,$(FOLDERS))

# Thumb code: Canon's program jumps into it
CFLAGS += -march=armv7-a -mthumb
CFLAGS += $(foreach part,CONFIG_CINE_SELFTEST CONFIG_CINE_MENU CONFIG_CINE_MEMORY_CHECK,$(if $(filter y,$($(part))),-D$(part)))
# another camera, see cine_camera.h
CFLAGS += $(CFLAGS_CAMERA)

.DEFAULT_GOAL := $(BUILD_DIR)/module_complete
