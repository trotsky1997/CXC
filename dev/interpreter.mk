# Standalone typed LowIR execution and the persistent scalar REPL. Interpreter
# C++20 objects have their own directory; normal frontend flags stay unchanged.
INTERPRETER_CC_FLAGS ?= $(filter-out -std=%,$(CC_FLAGS)) -std=gnu++20
INTERPRETER_LINK_FLAGS ?= $(CXC_LINK_FLAGS) $(if $(filter Windows_NT,$(OS)),-municode,)
INTERPRETER_OBJDIR = $(OBJDIR)/interpreter-components
INTERPRETER_DEPDIR = $(INTERPRETER_OBJDIR)/.d
INTERPRETER_MODEL_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(CXC_INTERPRETER_MODEL_SOURCE_IDS)))
INTERPRETER_CORE_OBJS = $(addprefix $(INTERPRETER_OBJDIR)/,$(addsuffix .o,$(CXC_INTERPRETER_SOURCE_IDS)))
REPL_CORE_OBJS = $(addprefix $(INTERPRETER_OBJDIR)/,$(addsuffix .o,$(CXC_REPL_SOURCE_IDS)))
CXC_INTERPRETER_OUTPUT ?= cxc-interpreter$(if $(filter Windows_NT,$(OS)),.exe,)
CXC_REPL_OUTPUT ?= cxc-repl$(if $(filter Windows_NT,$(OS)),.exe,)
INTERPRETER_UNIT_OBJS = $(addprefix $(INTERPRETER_OBJDIR)/,$(addsuffix .o,$(CXC_INTERPRETER_UNIT_SOURCE_IDS)))
INTERPRETER_TEST_FLAGS ?=
INTERPRETER_TEST_LIBS ?= -lgtest_main -lgtest -pthread
INTERPRETER_INSTALL_DIR ?= $(OBJ)/interpreter-stage/bin

.PHONY: interpreter-components cxc-interpreter cxc-repl install-interpreters
all: interpreter-components
interpreter-components: cxc-interpreter cxc-repl

cxc-interpreter: $(INTERPRETER_CORE_OBJS) $(INTERPRETER_OBJDIR)/interpreter/main.o $(INTERPRETER_MODEL_OBJS) $(CXC_RESOURCE)
	$(call quiet,LINK,$(CXC_INTERPRETER_OUTPUT))
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INTERPRETER_LINK_FLAGS) -o $(CXC_INTERPRETER_OUTPUT).tmp \
		$(INTERPRETER_OBJDIR)/interpreter/main.o $(INTERPRETER_CORE_OBJS) $(INTERPRETER_MODEL_OBJS) $(CXC_RESOURCE)
	@mv -f $(CXC_INTERPRETER_OUTPUT).tmp $(CXC_INTERPRETER_OUTPUT)

cxc-repl: $(REPL_CORE_OBJS) $(INTERPRETER_OBJDIR)/interpreter/repl_main.o $(INTERPRETER_MODEL_OBJS) $(CXC_RESOURCE)
	$(call quiet,LINK,$(CXC_REPL_OUTPUT))
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INTERPRETER_LINK_FLAGS) -o $(CXC_REPL_OUTPUT).tmp \
		$(INTERPRETER_OBJDIR)/interpreter/repl_main.o $(REPL_CORE_OBJS) $(INTERPRETER_MODEL_OBJS) $(CXC_RESOURCE)
	@mv -f $(CXC_REPL_OUTPUT).tmp $(CXC_REPL_OUTPUT)

# Optional test executable source entry. No test is run by this target or by all.
# The caller supplies an existing GoogleTest installation through these flags.
.PHONY: cxc-interpreter-unit
cxc-interpreter-unit: $(INTERPRETER_UNIT_OBJS) $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(call quiet,LINK,cxc-interpreter-unit)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INTERPRETER_TEST_FLAGS) -o $@.tmp \
		$(INTERPRETER_UNIT_OBJS) $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(INTERPRETER_TEST_LIBS)
	@mv -f $@.tmp $@

$(INTERPRETER_UNIT_OBJS): INTERPRETER_CC_FLAGS += $(INTERPRETER_TEST_FLAGS)

# Standalone argv planner unit source. This target builds it and does not run it.
.PHONY: cxc-interpreter-native-features-unit
cxc-interpreter-native-features-unit: tests/interpreter_native_features_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-switch-statements-unit
cxc-repl-switch-statements-unit: tests/repl_switch_statements_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-constant-bindings-unit
cxc-repl-constant-bindings-unit: tests/repl_constant_bindings_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-scalar-references-unit
cxc-repl-scalar-references-unit: tests/repl_scalar_references_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-local-reference-unit
cxc-repl-local-reference-unit: tests/repl_local_reference_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-interpreter-input-plan-unit
cxc-interpreter-input-plan-unit: tests/interpreter_multi_source_plan_unit.cpp cxc_interpret_input_plan.h
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ tests/interpreter_multi_source_plan_unit.cpp

.PHONY: cxc-interpreter-module-boundary-unit
cxc-interpreter-module-boundary-unit: tests/interpreter_module_boundary_unit.cpp $(CXC_ENGINE_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(CXC_ENGINE_OBJS) $(CXC_LINK_FLAGS)

$(INTERPRETER_OBJDIR)/%.o: $(SRC)/%.cpp $(COMPILE_CONFIG_STAMP) interpreter.mk
	@mkdir -p $(@D) $(dir $(INTERPRETER_DEPDIR)/$*)
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -c -MMD -MP -MF $(INTERPRETER_DEPDIR)/$*.d -o $@ $<

# This is an explicit local component staging entry, not a sealed SDK publisher.
# Publication of a complete SDK continues to use the existing owning pipeline.
install-interpreters: interpreter-components
	@mkdir -p '$(INTERPRETER_INSTALL_DIR)'
	@test ! -e '$(INTERPRETER_INSTALL_DIR)/$(notdir $(CXC_INTERPRETER_OUTPUT))' || { echo 'component destination already exists' >&2; exit 1; }
	@test ! -e '$(INTERPRETER_INSTALL_DIR)/$(notdir $(CXC_REPL_OUTPUT))' || { echo 'component destination already exists' >&2; exit 1; }
	install -m 755 '$(CXC_INTERPRETER_OUTPUT)' '$(INTERPRETER_INSTALL_DIR)/$(notdir $(CXC_INTERPRETER_OUTPUT))'
	install -m 755 '$(CXC_REPL_OUTPUT)' '$(INTERPRETER_INSTALL_DIR)/$(notdir $(CXC_REPL_OUTPUT))'

-include $(addprefix $(INTERPRETER_DEPDIR)/,$(addsuffix .d,$(sort $(CXC_INTERPRETER_SOURCE_IDS) $(CXC_REPL_SOURCE_IDS) $(CXC_INTERPRETER_UNIT_SOURCE_IDS) interpreter/main interpreter/repl_main)))

.PHONY: cxc-repl-array-storage-unit cxc-repl-owned-scalar-arrays-unit
cxc-repl-array-storage-unit: tests/repl_array_storage_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)
cxc-repl-owned-scalar-arrays-unit: tests/repl_owned_scalar_arrays_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-script-arguments-unit
cxc-repl-script-arguments-unit: tests/repl_script_arguments_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-script-argument-session-unit
cxc-repl-script-argument-session-unit: tests/repl_script_argument_session_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-local-arrays-unit
cxc-repl-local-arrays-unit: tests/repl_local_arrays_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-default-parameters-unit
cxc-repl-default-parameters-unit: src/interpreter/repl_default_parameters_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)

.PHONY: cxc-repl-const-temporary-reference-unit
cxc-repl-const-temporary-reference-unit: tests/repl_const_temporary_reference_unit.cpp $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS)
	$(Q)$(CXX) $(INTERPRETER_CC_FLAGS) $(INC) -o $@ $< $(sort $(INTERPRETER_CORE_OBJS) $(REPL_CORE_OBJS)) $(INTERPRETER_MODEL_OBJS) $(CXC_LINK_FLAGS)
