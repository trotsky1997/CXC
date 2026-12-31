DEFAULT_BUILD_JOBS = $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || nproc 2>/dev/null || echo 1)
ifeq ($(findstring -j,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(DEFAULT_BUILD_JOBS)
endif
ifeq ($(MAKELEVEL),0)
CPPGM_MAKE_JOB_FLAGS := $(filter -j% --jobs=%,$(MAKEFLAGS))
CPPGM_MAKE_JOB_LIMIT := $(patsubst --jobs=%,%,$(patsubst -j%,%,$(lastword $(CPPGM_MAKE_JOB_FLAGS))))
ifneq ($(CPPGM_MAKE_JOB_LIMIT),)
CPPGM_MAKE_LOW_JOB_LIMIT = $(shell \
	limit='$(CPPGM_MAKE_JOB_LIMIT)'; cpus='$(DEFAULT_BUILD_JOBS)'; \
	if [ "$$limit" -gt 0 ] 2>/dev/null && [ "$$cpus" -gt "$$limit" ] 2>/dev/null; then echo 1; else echo 0; fi)
ifeq ($(CPPGM_MAKE_LOW_JOB_LIMIT),1)
$(warning make is limited to -j$(CPPGM_MAKE_JOB_LIMIT) on a $(DEFAULT_BUILD_JOBS)-core machine; large compiler builds, especially self-host and PA35/inception builds, will be very slow. Omit -j or use -j$(DEFAULT_BUILD_JOBS).)
endif
endif
endif

TARGETS = \
	abimangle \
	pptoken \
	posttoken \
	ppexpr \
	preproc \
	lowir \
	lowiropt \
	lowir2native \
	cppgm

CXX ?= g++
PYTHON3 ?= python3
CPPGM_HOST_CXX ?= $(CXX)
V ?= 0
Q = $(if $(filter 1,$(V)),,@)
quiet = @if [ "$(V)" != "1" ]; then printf '  %-7s %s\n' '$(1)' '$(2)'; fi
CPPGM_TEST_RUNNER ?= 1
CPPGM_STDLIB_FLAGS ?=
# -fno-strict-aliasing hardens the host build of the tools: gcc 13 at -O3
# miscompiles the parser through a strict-aliasing assumption (the self-host
# then desyncs on int128-configured standard headers).  The flag affects only
# how the host compiler builds these tools, never the code they emit, so the
# byte-exact references are unchanged.
CC_FLAGS ?= -std=gnu++11 -Wall -O3 -fno-strict-aliasing $(CPPGM_STDLIB_FLAGS)
export CPPGM_WARNINGS_AS_ERRORS ?= 0
ifeq ($(CPPGM_WARNINGS_AS_ERRORS),1)
override CC_FLAGS += -Werror
endif
TELEMETRY_OFF_OBJ ?= ../obj/dev-telemetry-off
TELEMETRY_OFF_CC_FLAGS ?= $(CC_FLAGS) -DCPPGM_TELEMETRY_ENABLED=0
TEST_RUNNER_SHARED_FLAGS = $(if $(filter 1,$(CPPGM_TEST_RUNNER)),-DTEST_RUNNER_ENABLE,)
TEST_RUNNER_ENTRY_FLAGS = $(if $(filter 1,$(CPPGM_TEST_RUNNER)),-Dmain=test_runner_real_main,)
ENTRY_CC_FLAGS = $(CC_FLAGS) $(TEST_RUNNER_ENTRY_FLAGS)
SRC = src
OBJ ?= ../obj
GENERATED ?= $(OBJ)/generated
BUILTIN_HOST_CONFIG = $(GENERATED)/cppgm_builtin_host_config.h
OBJDIR = $(OBJ)/dev
# The shared object root holds host-compiler objects only; a self-host or
# other non-host build takes its own root (pa35 passes OBJ=../obj/pa35/...),
# so the two never mix in one tree.
SHARED_OBJ_ROOT = $(abspath ../obj)
CURRENT_OBJ_ROOT = $(abspath $(OBJ))
ifeq ($(CURRENT_OBJ_ROOT),$(SHARED_OBJ_ROOT))
ifneq ($(abspath $(firstword $(CXX))),$(abspath $(firstword $(CPPGM_HOST_CXX))))
$(error shared OBJ root $(OBJ) is only supported with host compiler $(CPPGM_HOST_CXX); use OBJ=<isolated-root> for selfhost or other non-host builds)
endif
endif
DEPDIR = $(OBJDIR)/.d
INC = -I$(SRC) -I$(GENERATED)

include frontend_source_sets.mk
$(foreach target,$(TARGETS),$(if $(filter undefined,$(origin FRONTEND_OBJ_BASENAMES_$(target))),$(error missing FRONTEND_OBJ_BASENAMES_$(target) in frontend_source_sets.mk),))

frontend_obj_basenames = $(FRONTEND_OBJ_BASENAMES_$(1))
frontend_objs = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(call frontend_obj_basenames,$(1))))
entry_obj = $(OBJDIR)/entry/$(1).o
runner_obj = $(if $(filter 1,$(CPPGM_TEST_RUNNER)),$(OBJDIR)/test_runner_enabled.o)
link_objs = $(call entry_obj,$(1)) $(call frontend_objs,$(1)) $(if $(filter cppgm,$(1)),$(CXC_PINNED_READ_OBJ)) $(call runner_obj)
all_obj_basenames = $(sort $(foreach target,$(TARGETS),$(call frontend_obj_basenames,$(target))))
COMPILE_CONFIG_STAMP = $(OBJDIR)/.compile_config
# The tool binaries live in dev/ and are shared by every toolchain cell, while
# the objects they link from live under $(OBJ), which each cell keeps to
# itself.  Switching cells therefore leaves a binary newer than the objects
# make would relink it from, so make skips the link and the previous cell's
# compiler stays in place under the new cell's name.  Stamp the toolchain
# identity next to the binaries so a cell switch forces the relink.
TOOLCHAIN_STAMP = .toolchain
RUNNER_STATE_STAMP = $(OBJDIR)/.test_runner_mode

all: $(TARGETS)
ifneq ($(wildcard cxc.cpp),)
all: cxc
endif

CXC_OUTPUT ?= cxc
CXC_LINK_FLAGS ?=
CXC_RESOURCE ?=
CXC_ENGINE_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(CXC_NATIVE_SOURCE_IDS)))
CXC_ENTRY_OBJS = $(OBJDIR)/entry/cxc.o $(OBJDIR)/entry/cxc_native.o
# The maintenance driver owns this source header; selected Native
# freestanding-runtime resolves only its installed canonical SDK identity.
CXC_ENTRY_OWNED_INC = $(if $(filter --sdk-component=freestanding-runtime,$(CC_FLAGS)),,-I../sdk/runtime/include)
# These two Linux driver owners consume the same pinned-read API as cxc.cpp.
# Restrict source includes to maintenance objects. Native builds use the SDK.
$(OBJDIR)/driver/native_sdk_discovery.o $(OBJDIR)/driver/native_module_bmi.o: INC += $(CXC_ENTRY_OWNED_INC)
# A maintenance compiler and CPPgm use the real Linux x64 file owner.
# Detect the compiler target (including cross builds), not the build host.
# A selected Native build obtains this provider from its SDK archive.
ifneq ($(CXC_ENTRY_OWNED_INC),)
CXC_MAINTENANCE_TARGET := $(shell $(CXX) -dumpmachine 2>/dev/null)
ifneq ($(and $(filter x86_64-%,$(CXC_MAINTENANCE_TARGET)),$(findstring linux,$(CXC_MAINTENANCE_TARGET))),)
CXC_PINNED_READ_OBJ := $(OBJDIR)/runtime/native_pinned_regular_read_linux.o
CXC_ENGINE_OBJS += $(CXC_PINNED_READ_OBJ)
$(CXC_PINNED_READ_OBJ): ../sdk/runtime/native_pinned_regular_read_linux.cpp $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(DEPDIR)/runtime
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) -c -MT $@ -MMD -MP -MF $(DEPDIR)/runtime/native_pinned_regular_read_linux.d -o $@ $<
-include $(DEPDIR)/runtime/native_pinned_regular_read_linux.d
endif
endif
include gpu_compile.mk
include formal.mk
$(OBJDIR)/entry/cxc.o: cxc.cpp cxc_interpret.h cxc_interpret_input_plan.h $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(DEPDIR)/entry
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_ENTRY_OWNED_INC) -c -MT $@ -MMD -MP -MF $(DEPDIR)/entry/cxc.d -o $@ $<

$(OBJDIR)/entry/cxc_native.o: cppgm.cpp $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(DEPDIR)/entry
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) -Dmain=cxc_native_main -c -MT $@ -MMD -MP -MF $(DEPDIR)/entry/cxc_native.d -o $@ $<

cxc: $(CXC_ENTRY_OBJS) $(CXC_ENGINE_OBJS) $(CXC_RESOURCE) $(TOOLCHAIN_STAMP)
	$(call quiet,LINK,$(CXC_OUTPUT))
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_LINK_FLAGS) -o $(CXC_OUTPUT).tmp $(CXC_ENTRY_OBJS) $(CXC_ENGINE_OBJS) $(CXC_RESOURCE)
	@mv -f $(CXC_OUTPUT).tmp $(CXC_OUTPUT)
# Semantic graph regression: inspect real parsed/instantiated special members,
# including unselected prospective destructors not denotable by a user call.
.PHONY: native-prospective-defaulted-deletion-test
native-prospective-defaulted-deletion-test: $(CXC_ENGINE_OBJS)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_LINK_FLAGS) -o $(OBJDIR)/native_prospective_defaulted_deletion_unit tests/native_prospective_defaulted_deletion_unit.cpp $(CXC_ENGINE_OBJS)
	$(Q)$(OBJDIR)/native_prospective_defaulted_deletion_unit tests/fixtures/native_prospective_defaulted_deletion.cpp

# Graph regression for noneligible defaulted default constructors, which
# may still participate as deleted candidates in ordinary overload lookup.
.PHONY: native-defaulted-default-deletion-test
native-defaulted-default-deletion-test: $(CXC_ENGINE_OBJS)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_LINK_FLAGS) -o $(OBJDIR)/native_defaulted_default_deletion_unit tests/native_defaulted_default_deletion_unit.cpp $(CXC_ENGINE_OBJS)
	$(Q)$(OBJDIR)/native_defaulted_default_deletion_unit tests/fixtures/native_defaulted_default_deletion.cpp

-include $(DEPDIR)/entry/cxc.d $(DEPDIR)/entry/cxc_native.d $(DEPDIR)/entry/cxc_gnu.d

# Distribution profile. Link the C++ driver from the configured GCC
# build tree, preserving the in-process native compiler in the same binary.
# The upstream entry is a C ABI main. It and our main need distinct names.
CXC_GNU_BUILD ?=
CXC_OBJCOPY ?= objcopy
CXC_GNU_DIR = $(abspath $(CXC_GNU_BUILD))/gcc
CXC_GNU_OBJS = $(addprefix $(CXC_GNU_DIR)/,gcc.o ggc-none.o gcc-urlifier.o options-urls.o cp/g++spec.o driver-i386.o)
CXC_GNU_LIBS = $(addprefix $(CXC_GNU_DIR)/,libcommon-target.a libcommon.a ../libcpp/libcpp.a ../libbacktrace/.libs/libbacktrace.a ../libiberty/libiberty.a ../libdecnumber/libdecnumber.a)
CXC_GNU_ENTRY = $(OBJDIR)/entry/cxc_gnu.o $(OBJDIR)/entry/cxc_native.o $(OBJDIR)/entry/gnu_main.o
CXC_HOSTED_OUTPUT ?= cxc-hosted
CXC_GNU_LDFLAGS ?= -no-pie -static-libstdc++ -static-libgcc
CXC_GNU_EXTRA_LIBS ?=

$(OBJDIR)/entry/cxc_gnu.o: cxc.cpp cxc_interpret.h cxc_interpret_input_plan.h $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(DEPDIR)/entry
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_ENTRY_OWNED_INC) -DCXC_LINK_GNU -c -MT $@ -MMD -MP -MF $(DEPDIR)/entry/cxc_gnu.d -o $@ $<

$(OBJDIR)/entry/gnu_main.o: $(CXC_GNU_DIR)/gcc-main.o
	@mkdir -p $(@D)
	$(Q)$(CXC_OBJCOPY) --redefine-sym main=cxc_gnu_main $< $@

.PHONY: cxc-sdk
cxc-sdk: $(CXC_GNU_ENTRY) $(CXC_ENGINE_OBJS) $(CXC_RESOURCE) $(CXC_GNU_OBJS) $(CXC_GNU_LIBS) $(TOOLCHAIN_STAMP)
	$(call quiet,LINK,$(CXC_HOSTED_OUTPUT))
	$(Q)$(CXX) $(CC_FLAGS) $(INC) $(CXC_LINK_FLAGS) $(CXC_GNU_LDFLAGS) -o $(CXC_HOSTED_OUTPUT).tmp \
		$(CXC_GNU_ENTRY) $(CXC_ENGINE_OBJS) $(CXC_RESOURCE) $(CXC_GNU_OBJS) $(CXC_GNU_LIBS) $(CXC_GNU_EXTRA_LIBS)
	@mv -f $(CXC_HOSTED_OUTPUT).tmp $(CXC_HOSTED_OUTPUT)

cppgm-telemetry-off:
	$(Q)$(MAKE) OBJ='$(TELEMETRY_OFF_OBJ)' CPPGM_TEST_RUNNER=0 \
		CC_FLAGS='$(TELEMETRY_OFF_CC_FLAGS)' cppgm-telemetry-off-build

cppgm-telemetry-off-build: $(call link_objs,cppgm) $(RUNNER_STATE_STAMP) | $(OBJDIR)
	$(call quiet,LINK,cppgm-telemetry-off)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) -o cppgm-telemetry-off.tmp \
		$(call link_objs,cppgm)
	@if ! cmp -s cppgm-telemetry-off.tmp cppgm-telemetry-off 2>/dev/null; then \
		mv -f cppgm-telemetry-off.tmp cppgm-telemetry-off; \
	else rm -f cppgm-telemetry-off.tmp; fi

# Record successful links separately: an identical binary retains its mtime,
# while newer objects must not force that same link on every subsequent make.
define FRONTEND_RULES
$(1): | $(OBJDIR)/.link-$(1)
	@:

$(OBJDIR)/.link-$(1): $(call link_objs,$(1)) $(RUNNER_STATE_STAMP) $(TOOLCHAIN_STAMP) $(if $(wildcard $(1)),,FORCE) | $(OBJDIR)
	$(call quiet,LINK,$(1))
	$(Q)$(CXX) $(CC_FLAGS) $(INC) -o $(1).tmp $(call link_objs,$(1))
	@if ! cmp -s $(1).tmp $(1) 2>/dev/null; then mv -f $(1).tmp $(1); else rm -f $(1).tmp; fi
	@touch $$@

$(call entry_obj,$(1)): $(1).cpp $(COMPILE_CONFIG_STAMP)
	@mkdir -p $$(@D) $(DEPDIR)/entry
	$(call quiet,CXX,$$@)
	$(Q)$(CXX) $(ENTRY_CC_FLAGS) $(INC) -c -MT $$@ -MMD -MP -MF $(DEPDIR)/entry/$(1).Td -o $$@ $$<
	@mv -f $(DEPDIR)/entry/$(1).Td $(DEPDIR)/entry/$(1).d
endef

$(foreach target,$(TARGETS),$(eval $(call FRONTEND_RULES,$(target))))

$(OBJDIR):
	@mkdir -p $@

FORCE:

# Only the hosted driver consumes the build compiler's configuration.
ifneq ($(CXC_ENTRY_OWNED_INC),)
$(BUILTIN_HOST_CONFIG): FORCE
	@mkdir -p $(dir $@)
	@CPPGM_BUILD_HOST_CXX='$(CPPGM_HOST_CXX)' \
		CPPGM_STDLIB_FLAGS='$(CPPGM_STDLIB_FLAGS)' \
		perl gen_builtin_host_config.pl > $@.tmp
	@$(PYTHON3) replace_stamp.py "$@.tmp" "$@"

$(OBJDIR)/$(FRONTEND_BUILTIN_CONFIG_SOURCE_ID).o: $(BUILTIN_HOST_CONFIG)
endif

$(TOOLCHAIN_STAMP): FORCE
	@printf '%s\n%s\n%s\n' "$(CXX)" "$(CPPGM_STDLIB_FLAGS)" "$(OBJ)" > $@.tmp
	@$(PYTHON3) replace_stamp.py "$@.tmp" "$@"

$(COMPILE_CONFIG_STAMP): FORCE | $(OBJDIR)
	@printf '%s\n%s\n' "$(CC_FLAGS)" "$(ENTRY_CC_FLAGS)" > $@.tmp
	@$(PYTHON3) replace_stamp.py "$@.tmp" "$@"

$(RUNNER_STATE_STAMP): FORCE | $(OBJDIR)
	@current=$$(cat $@ 2>/dev/null || true); \
	if [ "$$current" != "$(CPPGM_TEST_RUNNER)" ]; then \
		printf '%s\n' '$(CPPGM_TEST_RUNNER)' > $@; \
	fi

$(OBJDIR)/test_runner_enabled.o: $(SRC)/$(FRONTEND_TEST_RUNNER_SOURCE_ID).cpp $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(DEPDIR)
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) $(TEST_RUNNER_SHARED_FLAGS) $(INC) -c -MT $@ -MMD -MP -MF $(DEPDIR)/test_runner_enabled.Td -o $@ $<
	@mv -f $(DEPDIR)/test_runner_enabled.Td $(DEPDIR)/test_runner_enabled.d

$(OBJDIR)/%.o: $(SRC)/%.cpp $(COMPILE_CONFIG_STAMP)
	@mkdir -p $(@D) $(dir $(DEPDIR)/$*)
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(CC_FLAGS) $(INC) -c -MT $@ -MMD -MP -MF $(DEPDIR)/$*.Td -o $@ $<
	@mv -f $(DEPDIR)/$*.Td $(DEPDIR)/$*.d

clean:
	-rm -f $(TARGETS) cppgm-telemetry-off cxc cxc.exe cxc-hosted cxc-hosted.exe $(TOOLCHAIN_STAMP)
	-rm -rf $(OBJDIR)

$(DEPDIR)/%.d: ;
.PRECIOUS: $(DEPDIR)/%.d

-include $(addprefix $(DEPDIR)/,$(addsuffix .d,$(all_obj_basenames)))
-include $(addprefix $(DEPDIR)/entry/,$(addsuffix .d,$(TARGETS)))
-include $(DEPDIR)/test_runner_enabled.d

.PHONY: all clean FORCE cppgm-telemetry-off cppgm-telemetry-off-build

include lowir_library.mk
include interpreter.mk
