
# Standalone source-to-Lean material extractor.
CXC_FORMAL_OUTPUT ?= cxc-formal$(if $(filter Windows_NT,$(OS)),.exe,)
CXC_FORMAL_OBJS = $(GPU_STAGE_CPU_DIR)/formal/lowir_integer_lean.o
CXC_FORMAL_MAIN = $(GPU_STAGE_CPU_DIR)/formal/main.o
.PHONY: cxc-formal cxc-formal-unit-build
cxc-formal: $(CXC_FORMAL_OBJS) $(CXC_FORMAL_MAIN) $(GPU_STAGE_MODEL_OBJS)
	$(call quiet,LINK,$(CXC_FORMAL_OUTPUT))
	$(Q)$(CXX) $(GPU_STAGE_CXXFLAGS) -o $(CXC_FORMAL_OUTPUT) $^

$(GPU_STAGE_UNIT_DIR)/formal-lowir-integer: tests/formal_lowir_integer_lean_unit.cpp $(CXC_FORMAL_OBJS) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

cxc-formal-unit-build: $(GPU_STAGE_UNIT_DIR)/formal-lowir-integer
-include $(CXC_FORMAL_OBJS:%=%.d) $(CXC_FORMAL_MAIN:%=%.d)
