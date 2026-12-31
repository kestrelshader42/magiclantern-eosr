# The PC tests of the module Cine (modules/cine): diagrams, false color, markers, the pages in Canon's menu and the quick row. README.md says more.
#
#   make -C modules/cine/tests test          builds and runs all tests, for each camera that the module has a file for
#   make -C modules/cine/tests coverage      the same, and says how much of the code they reach (needs python3 and gcov)
#   make -C modules/cine/tests delta BASE=origin/main      only the tests that the changes since then need, and the coverage of the changed files
#   make -C modules/cine/tests test CAMERA=r6_190 TESTS="test_cine_page"      only one camera, or some of the tests
#
# A camera with a new firmware, or another camera, is a new file modules/cine/src/cine_<camera>_<firmware>.h, in which CINE_CAMERA stands. It is found by
# itself, and all tests run once more with its addresses and sizes. A new file test_*.cc is found by itself too.
#
# The tests are in C++ and need GoogleTest and GoogleMock: from the system (Ubuntu: libgtest-dev and libgmock-dev), or GTEST=folder with the sources of
# GoogleTest. The files of the module and of Magic Lantern are compiled as C. Nothing here needs a camera.

CC ?= gcc
CXX ?= g++
PYTHON ?= python3
TOP := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../../..)
HERE := modules/cine/tests
HELPERS := $(HERE)/helpers
SCRIPTS := $(HERE)/scripts
OUT ?= $(TOP)/$(HERE)/build
COVERAGE ?=
GTEST ?=
export GTEST

MODULE_FILES := modules/cine/src
# The folders of the module, one for each subject. A name in a line "FROM:" is looked for in all of them
MODULE_FOLDERS := $(MODULE_FILES) $(patsubst $(TOP)/%/,%,$(wildcard $(TOP)/$(MODULE_FILES)/*/))
# By its name, cine_<camera>_<three digits>.h, or by CINE_CAMERA in it. One without the other is an error below, never a camera that nobody tests
CAMERAS := $(sort $(patsubst cine_%.h,%,$(notdir $(wildcard $(TOP)/$(MODULE_FILES)/cine_*_[0-9][0-9][0-9].h) \
    $(shell grep -lE '^[[:space:]]*\#[[:space:]]*define[[:space:]]+CINE_CAMERA([[:space:]]|$$)' $(TOP)/$(MODULE_FILES)/cine_*.h))))
# Here and in the folders that have the names of those in src/. A test is called by its name alone, so there is each name only once
TEST_FILES := $(patsubst $(TOP)/%,%,$(wildcard $(TOP)/$(HERE)/test_*.cc $(TOP)/$(HERE)/*/test_*.cc))
ALL_TESTS := $(sort $(basename $(notdir $(TEST_FILES))))
ifneq ($(words $(ALL_TESTS)),$(words $(TEST_FILES)))
$(error Two tests have the same name, only one of them would run: $(foreach t,$(ALL_TESTS),$(if $(word 2,$(filter %/$(t).cc,$(TEST_FILES))),$(filter %/$(t).cc,$(TEST_FILES)))))
endif
ifneq ($(wildcard $(TOP)/$(HERE)/test_*.c $(TOP)/$(HERE)/*/test_*.c),)
$(error Tests are files test_*.cc, with GoogleTest. These would not run: $(notdir $(wildcard $(TOP)/$(HERE)/test_*.c $(TOP)/$(HERE)/*/test_*.c)))
endif
TESTS ?= $(ALL_TESTS)

# How much of the code the tests reach, for all cameras together. BASE: judge the lines changed since then in Magic Lantern's older files too
coverage:
	@if [ -d $(OUT)/coverage ]; then find $(OUT)/coverage -name '*.gcda' -delete; fi
	@$(MAKE) --no-print-directory -C $(TOP)/$(HERE) test COVERAGE=1 OUT=$(OUT)/coverage
	@$(PYTHON) $(TOP)/$(SCRIPTS)/coverage.py $(OUT)/coverage $(if $(BASE),--base $(BASE))

# Only the tests that a change needs: since the branch left BASE, or without BASE since the last commit. delta.py says how it decides
delta:
	@OUT=$(OUT) $(PYTHON) $(TOP)/$(SCRIPTS)/delta.py --base $(or $(BASE),HEAD)

ifndef CAMERA

# Once for each camera
test files cameras:
	@[ -n "$(CAMERAS)" ] || { echo "There is no file $(MODULE_FILES)/cine_<camera>_<firmware>.h"; exit 1; }; \
	failed=; for c in $(CAMERAS); do $(MAKE) --no-print-directory -C $(TOP)/$(HERE) CAMERA=$$c $@ || failed="$$failed $$c"; done; \
	if [ -n "$$failed" ]; then echo "FAILED for:$$failed"; exit 1; fi

else

ifeq ($(filter $(CAMERA),$(CAMERAS)),)
$(error There is no $(MODULE_FILES)/cine_$(CAMERA).h. There is: $(CAMERAS))
endif
ifneq ($(filter-out $(ALL_TESTS),$(TESTS)),)
$(error There is no $(filter-out $(ALL_TESTS),$(TESTS)). There is: $(ALL_TESTS))
endif
GMOCK_HEADERS := $(if $(GTEST),-isystem $(GTEST)/googlemock/include -isystem $(GTEST)/googletest/include)
B := $(OUT)/$(CAMERA)
# Magic Lantern's own files are compiled for the camera's folder in platform/, R6 and 1.9.0 are platform/R6.190
word_in_file = $(shell sed -nE 's/^[[:space:]]*\#[[:space:]]*define[[:space:]]+$(1)[[:space:]]+"([^"]*)".*/\1/p' $(TOP)/$(MODULE_FILES)/cine_$(CAMERA).h)
MODEL := $(call word_in_file,CINE_CAMERA)
FIRMWARE := $(subst .,,$(call word_in_file,CINE_FIRMWARE))
PLATFORM := $(MODEL).$(FIRMWARE)
ifeq ($(and $(MODEL),$(FIRMWARE)),)
$(error $(MODULE_FILES)/cine_$(CAMERA).h does not say CINE_CAMERA "name" and CINE_FIRMWARE "number")
endif

test_file = $(filter %/$(1).cc,$(TEST_FILES))
# Each test says in its line "FROM:" which sources of the module, and which files of helpers/, belong to it. Those that are not there (yet) are left out
from = $(shell sed -n 's/^.*FROM: *\([^*]*\).*$$/\1/p' $(TOP)/$(call test_file,$(1)))
$(foreach t,$(ALL_TESTS),$(eval $(t)_FROM := $(patsubst $(TOP)/%,%,$(wildcard $(foreach f,$(call from,$(t)),$(foreach d,$(MODULE_FOLDERS) $(HELPERS),$(TOP)/$(d)/$(f)))))))

# The addresses of our functions have to fit into 32 bits, as on the camera: -no-pie
WARNINGS := -Wall -Wextra -Werror -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast -Wno-unused-parameter -Wno-unused-function
CFLAGS_ALL := -std=gnu99 -g -no-pie -ffunction-sections -fdata-sections $(WARNINGS) $(if $(COVERAGE),-O0 --coverage,-O1) -DCONFIG_CINE_SELFTEST -DCONFIG_CINE_MENU -DCONFIG_CINE_MEMORY_CHECK -DCINE_CAMERA_FILE='"cine_$(CAMERA).h"' -iquote $(TOP)/$(HELPERS) $(addprefix -iquote $(TOP)/,$(MODULE_FOLDERS)) -iquote $(TOP)/src $(EXTRA)
CXXFLAGS_ALL := $(patsubst -std=gnu99,-std=gnu++17,$(filter-out -Wno-pointer-to-int-cast,$(CFLAGS_ALL))) $(GMOCK_HEADERS) -pthread
GMOCK_LIBRARY := $(if $(GTEST),$(OUT)/gmock/libgmock.a,-lgmock -lgtest)
# Files that include Magic Lantern's own headers get pc.h in front. A module knows nothing of the camera, as in modules/Makefile; an older file of Magic
# Lantern's (inside door_ml_*.c) gets the names that platform/Makefile gives
CFLAGS_MODULE := -I $(TOP)/src -I $(B)/angle -include $(TOP)/$(HELPERS)/pc.h -DMODULE -DMODULE_NAME=cine -DCONFIG_MAGICLANTERN
CFLAGS_ML := -iquote $(TOP)/platform/$(PLATFORM) -idirafter $(B)/angle -I $(TOP)/platform/$(PLATFORM)/include -I $(TOP)/src -include $(TOP)/$(HELPERS)/pc.h \
    -DCONFIG_$(MODEL)=1 -DCONFIG_$(MODEL)_$(FIRMWARE)=1 -DCONFIG_FW_VERSION=$(FIRMWARE) -DCAMERA_MODEL='"$(MODEL)"' -DVERSION='"test"' -DCURRENT_CAMERA_SIGNATURE=1 -DMAIN_FIRMWARE_ADDR=0xE0040000 -DRESTARTSTART=0x100000
ML_DOORS := $(patsubst $(TOP)/%,%,$(wildcard $(TOP)/$(HELPERS)/door_ml_*.c))
ML_FILES := $(sort $(ML_DOORS) $(patsubst $(TOP)/%,%,$(shell grep -lE '^#include "(dryos|bmp|menu|tasks|config|fake_magic_lantern)\.h"' $(foreach d,$(MODULE_FOLDERS),$(wildcard $(TOP)/$(d)/*.c)) $(TOP)/$(HELPERS)/*.c)))

sources = $(call test_file,$(1)) $($(1)_FROM) $(HELPERS)/main.cc
objects = $(patsubst %,$(B)/%.o,$(basename $(call sources,$(1))))
# door_ml_*.c include Magic Lantern's older files, which give warnings of their own. The module's files get one more: a name that hides another one, for a macro
# would silently take the wrong one
flags = $(if $(filter %.cc,$(1)),$(CXXFLAGS_ALL),$(CFLAGS_ALL) $(if $(filter $(MODULE_FILES)/%,$(1)),-Wshadow) $(if $(filter $(1),$(ML_DOORS)),$(CFLAGS_ML) -w,$(if $(filter $(1),$(ML_FILES)),$(CFLAGS_MODULE))))
compiler = $(if $(filter %.cc,$(1)),$(CXX),$(CC))

test: $(TESTS:%=$(B)/%)
	@echo "$(MODEL), firmware $(FIRMWARE)"; failed=; for t in $(TESTS); do (cd $(TOP) && $(B)/$$t) || failed="$$failed $$t"; done; \
	if [ -n "$$failed" ]; then echo "FAILED:$$failed"; exit 1; fi

# Before the first file is compiled, for one clear line in place of an error in each of them
gmock:
	@printf '#include <gmock/gmock.h>\n' | $(CXX) $(GMOCK_HEADERS) -E -x c++ - > /dev/null 2>&1 || \
	{ echo "GoogleMock is missing. Ubuntu: apt install libgtest-dev libgmock-dev; or make GTEST=folder with its sources"; exit 1; }

# Magic Lantern asks for <gui.h> and <consts.h> of the camera. Their folder cannot be searched for that: it has a features.h too, as the PC.
# module.h asks for the words of README.rst, which only the camera's menu needs
ANGLE := $(B)/angle/gui.h $(B)/angle/consts.h $(B)/angle/build/module_strings.h

# For the script that looks what a change needs: each test with all files that it is made of, headers too
# Each test in a shell of its own: one line for all of them would be too long for it. Empty files stand for GoogleMock, so it need not be there for that
NO_GMOCK := $(B)/angle/none/gmock/gmock.h $(B)/angle/none/gtest/gtest.h
files: $(ALL_TESTS:%=files-%)
files-%: $(ANGLE) $(NO_GMOCK)
	@cd $(TOP) && echo "$(CAMERA) $*: $$($(foreach f,$(call sources,$*),$(call compiler,$(f)) $(if $(filter %.cc,$(f)),-I $(B)/angle/none) $(call flags,$(f)) -MM $(TOP)/$(f) || echo UNKNOWN;) )" | tr -d '\\' | tr '\n' ' '; echo
$(NO_GMOCK):
	@mkdir -p $(dir $@)
	@: > $@

# For the workflow: the file, the camera and the firmware
cameras:
	@echo "cine_$(CAMERA).h $(MODEL) $(FIRMWARE)"

$(B)/%.o: $(TOP)/%.c $(TOP)/$(HERE)/Makefile
	@mkdir -p $(dir $@)
	$(CC) $(call flags,$*.c) -MMD -MP -c -o $@ $<
$(B)/%.o: $(TOP)/%.cc $(TOP)/$(HERE)/Makefile | gmock
	@mkdir -p $(dir $@)
	$(CXX) $(call flags,$*.cc) -MMD -MP -c -o $@ $<
$(ML_FILES:%.c=$(B)/%.o): | $(ANGLE)
$(B)/angle/build/module_strings.h:
	@mkdir -p $(dir $@)
	@echo '#define MODULE_STRINGS()' > $@
$(B)/angle/%.h:
	@mkdir -p $(dir $@)
	@echo '#include "$(TOP)/platform/$(PLATFORM)/$*.h"' > $@
$(OUT)/gmock/libgmock.a:
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++17 -O1 -no-pie -w -pthread -I $(GTEST)/googlemock/include -I $(GTEST)/googletest/include -I $(GTEST)/googletest -I $(GTEST)/googlemock -c $(GTEST)/googletest/src/gtest-all.cc -o $(OUT)/gmock/gtest.o
	$(CXX) -std=gnu++17 -O1 -no-pie -w -pthread -I $(GTEST)/googlemock/include -I $(GTEST)/googletest/include -I $(GTEST)/googletest -I $(GTEST)/googlemock -c $(GTEST)/googlemock/src/gmock-all.cc -o $(OUT)/gmock/gmock.o
	ar rcs $@ $(OUT)/gmock/gtest.o $(OUT)/gmock/gmock.o

define program
$(B)/$(1): $(call objects,$(1)) $(filter %.a,$(GMOCK_LIBRARY))
	$(CXX) -pthread -no-pie -Wl,--gc-sections $(if $(COVERAGE),--coverage) -o $$@ $$^ $(filter -l%,$(GMOCK_LIBRARY))
-include $(patsubst %.o,%.d,$(call objects,$(1)))
endef
$(foreach t,$(ALL_TESTS),$(eval $(call program,$(t))))

endif

clean:
	rm -rf $(TOP)/$(HERE)/build

.PHONY: test gmock coverage delta files cameras clean
.DEFAULT_GOAL := test
