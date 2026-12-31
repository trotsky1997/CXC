# Compiler execution-device stages. Normal tools remain CPU-only and require
# no CUDA installation. CUDA targets require an explicit nvcc and architecture.
GPU_STAGE_CXXFLAGS ?= $(filter-out -std=%,$(CC_FLAGS)) -std=c++17
GPU_STAGE_CPU_OUTPUT ?= cxc-gpu-stage
GPU_STAGE_CUDA_OUTPUT ?= cxc-gpu-stage-cuda
GPU_STAGE_CPU_DIR = $(OBJDIR)/gpu-stage-cpu
GPU_STAGE_CUDA_DIR = $(OBJDIR)/gpu-stage-cuda
GPU_STAGE_CORE_SOURCES = gpu_compile/stages gpu_compile/stages_cpu gpu_compile/strict_facts gpu_compile/strict_fact_partitions
GPU_STAGE_COMPONENT_SOURCES = gpu_compile/reachability gpu_compile/use_def gpu_compile/relocation \
	gpu_compile/brackets gpu_compile/type_queries gpu_compile/resident \
	gpu_compile/lowir_cfg gpu_compile/lowir_use_def gpu_compile/lowir_fold gpu_compile/lowir_type_columns gpu_compile/lowir_facts gpu_compile/lowir_facts_json gpu_compile/native_strict_lifetime_policy gpu_compile/native_strict_stack_epoch_policy gpu_compile/native_strict_exception_flow gpu_compile/lowir_loops gpu_compile/lowir_critical_edges gpu_compile/lowir_postdominators gpu_compile/lowir_control_dependence gpu_compile/lowir_reaching_defs gpu_compile/lowir_register_intervals gpu_compile/lowir_pointer_nullness gpu_compile/lowir_memory_access_ranges gpu_compile/lowir_phi_parallel_copy gpu_compile/lowir_local_facts gpu_compile/lowir_pointer_alignment gpu_compile/lowir_stack_epochs gpu_compile/lowir_branch_facts gpu_compile/lowir_effect_summary gpu_compile/lowir_block_schedule gpu_compile/lowir_induction_facts gpu_compile/lowir_loop_invariant gpu_compile/lowir_value_interval gpu_compile/lowir_memory_copy_facts gpu_compile/lowir_dead_values gpu_compile/lowir_call_graph gpu_compile/resident_artifact_leases gpu_compile/lowir_local_alias_pairs gpu_compile/lowir_atomic_order_facts gpu_compile/lowir_eh_regions gpu_compile/lowir_liveness gpu_compile/dominators gpu_compile/lowir_init_facts gpu_compile/resident_session gpu_compile/resident_dependency_graph gpu_compile/link_symbols \
	gpu_compile/resident_session_cli gpu_compile/link_symbols_cli gpu_compile/native_symbol_adapter gpu_compile/lowir_pointer_origins gpu_compile/lowir_pointer_derefs gpu_compile/lowir_constprop gpu_compile/lowir_slot_init_partitions gpu_compile/lowir_stack_lifetime_cfg gpu_compile/lowir_feasible_cfg gpu_compile/lowir_memory_initialization_copy gpu_compile/lowir_live_borrow_uses gpu_compile/lowir_literal_fold_rewrite gpu_compile/lowir_signed_range gpu_compile/lowir_bounded_index_observations gpu_compile/lowir_integer_faults gpu_compile/native_identifier_run_lookup gpu_compile/native_source_positions_gpu gpu_compile/native_scope_lookup_batch gpu_compile/sema_scope_columns gpu_compile/semantic_type_query_columns gpu_compile/leaf_register_assignment gpu_compile/resident_lowir_analysis_jobs gpu_compile/native_cross_object_symbol_batches gpu_compile/coff_native_symbol_material gpu_compile/coff_link_candidate_report gpu_compile/coff_native_archive_link_plan gpu_compile/native_archive_resolution gpu_compile/resident_stage_dependencies gpu_compile/signed_interval_batch gpu_compile/index_range_batch gpu_compile/live_alias_batch gpu_compile/integer_block_codegen
GPU_STAGE_PRODUCT_SOURCES = $(GPU_STAGE_CORE_SOURCES) $(GPU_STAGE_COMPONENT_SOURCES) gpu_compile/coff_leaf_codegen gpu_compile/coff_lowir_leaf gpu_compile/elf_lowir_leaf gpu_compile/elf_direct_forward_call gpu_compile/lowir_leaf_codegen native/object/object_file native/object/elf_object_writer native/object/elf_object_reader native/object/coff_object_writer native/object/coff_object_reader native/object/coff_archive_reader gpu_compile/lexical_columns_cpu gpu_compile/lexical_state_columns_host gpu_compile/qualified_type_queries gpu_compile/direct_call_codegen gpu_compile/aarch64_branch_relocation
GPU_STAGE_PRODUCT_SOURCES += native/image/pe_executable native/image/pe_imports native/link/coff_pe_link
GPU_STAGE_MODEL_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(CXC_INTERPRETER_MODEL_SOURCE_IDS)))
GPU_STAGE_COMPONENT_SOURCES += gpu_compile/aarch64_shift_leaf gpu_compile/aarch64_integer_divrem gpu_compile/aarch64_literal_relocation gpu_compile/horizontal_whitespace_runs gpu_compile/physical_decimal_runs gpu_compile/simple_quoted_runs gpu_compile/lowir_phi_edge_range_join gpu_compile/lowir_direct_call_constants gpu_compile/lowir_direct_return_alias gpu_compile/lowir_stack_address_store gpu_compile/lowir_branch_index_bounds gpu_compile/lowir_copy_lifetime_effect gpu_compile/lowir_unwind_call_summary gpu_compile/lowir_call_effect_coverage gpu_compile/lowir_phi_constants gpu_compile/lowir_signed_cast_range gpu_compile/lowir_cleanup_exit_paths gpu_compile/lowir_return_origins gpu_compile/lowir_call_argument_origins gpu_compile/lowir_signed_branch_ranges gpu_compile/lowir_null_branch_refinement gpu_compile/lowir_release_acquire_candidates gpu_compile/lowir_mixed_atomic_accesses gpu_compile/lowir_memory_transfer_overlap gpu_compile/aarch64_conditional_relocation gpu_compile/aarch64_compare_four_args gpu_compile/line_splice_columns gpu_compile/lowir_interprocedural_effects gpu_compile/aarch64_integer_leaf gpu_compile/lowir_local_store_liveness gpu_compile/resident_batch_stage gpu_compile/lowir_affine_loop_bounds gpu_compile/lowir_known_bits gpu_compile/lowir_unsigned_branch_ranges gpu_compile/lowir_slot_overlap gpu_compile/type_shape_equal gpu_compile/aarch64_compare_select gpu_compile/aarch64_address_pair_relocation
GPU_LEXICAL_DUAL_KERNELS = utf8_columns identifier_runs numeric_token_runs raw_literal_regions lexical_comment_boundaries
GPU_LEXICAL_CUDA_KERNELS = $(GPU_LEXICAL_DUAL_KERNELS) source_line_index punctuator_columns scope_name_queries lexical_state_columns
GPU_STAGE_CPU_OBJECTS = $(addprefix $(GPU_STAGE_CPU_DIR)/,$(addsuffix .o,$(GPU_STAGE_PRODUCT_SOURCES) gpu_compile/stage_main)) $(addprefix $(GPU_STAGE_CPU_DIR)/gpu_compile/,$(addsuffix .o,$(GPU_LEXICAL_DUAL_KERNELS)))
GPU_NVCC ?=
GPU_CUDA_ARCH ?=
GPU_CUDA_FLAGS ?= -std=c++17
# The native compiler and its CUDA host code share SemanticGraph and its counters.
GPU_NATIVE_ABI_DEFINES = $(if $(filter 1,$(CXC_GPU_CUDA)),$(filter -DCPPGM_TELEMETRY_ENABLED=%,$(CC_FLAGS)))
GPU_STAGE_CUDA_HOST_FLAGS = $(if $(GPU_NATIVE_ABI_DEFINES),$(filter-out -DCPPGM_TELEMETRY_ENABLED=%,$(GPU_STAGE_CXXFLAGS)) $(GPU_NATIVE_ABI_DEFINES),$(GPU_STAGE_CXXFLAGS))
GPU_STAGE_CUDA_DEVICE_FLAGS = $(if $(GPU_NATIVE_ABI_DEFINES),$(filter-out -DCPPGM_TELEMETRY_ENABLED=%,$(GPU_CUDA_FLAGS)) $(GPU_NATIVE_ABI_DEFINES),$(GPU_CUDA_FLAGS))
GPU_NATIVE_ABI_STAMP = $(if $(filter 1,$(CXC_GPU_CUDA)),$(COMPILE_CONFIG_STAMP))
GPU_CUDA_HOST_CXX ?= $(CPPGM_HOST_CXX)
GPU_CUDA_ROOT ?=
GPU_CUDA_LIBDIR ?= $(GPU_CUDA_ROOT)/lib64
GPU_CUDA_LINK_FLAGS ?= -L"$(GPU_CUDA_LIBDIR)" -Wl,-rpath,"$(GPU_CUDA_LIBDIR)" -lcudart
GPU_CUDA_KERNELS = classify_cuda flow_cuda scalar_codegen lex_runs name_lookup constant_fold binary_codegen relocation_cuda unary_codegen compare_codegen conditional_codegen conversion_codegen select_codegen float_codegen const_binary_codegen identity_codegen float_compare_codegen divide_codegen float_unary_codegen compare_const_codegen float_convert_codegen integer_extrema_codegen shift_const_codegen float_to_int_codegen float_sqrt_codegen integer_bitcount_codegen fma_codegen byte_swap_codegen rotate_codegen float_abs_codegen wide_compare_const_codegen integer_mul_add_codegen integer_abs_codegen float_copysign_codegen pointer_offset_codegen integer_compare_select_codegen float_minmax_codegen compound_integer_leaf scalar_load_leaf_codegen scalar_store_leaf_codegen link_symbols_cuda
# These batch stages are linked into the independent product. Keep the native
# lexer's original kernel closure separate from its optional stage-tool closure.
GPU_STAGE_CUDA_KERNELS = aarch64_shift_leaf_cuda aarch64_integer_divrem_cuda aarch64_literal_relocation_cuda horizontal_whitespace_runs_cuda physical_decimal_runs_cuda simple_quoted_runs_cuda line_splice_columns_cuda aarch64_conditional_relocation_cuda aarch64_compare_four_args_cuda aarch64_compare_select_cuda aarch64_address_pair_relocation_cuda type_shape_equal_cuda aarch64_integer_leaf_cuda integer_block_codegen_cuda live_alias_batch_cuda signed_interval_batch_cuda index_range_batch_cuda $(GPU_CUDA_KERNELS) $(GPU_LEXICAL_CUDA_KERNELS) reachability_cuda use_def_cuda \
	brackets_cuda type_queries_cuda resident_cuda qualified_type_cuda direct_call_cuda aarch64_branch_relocation_cuda
GPU_STAGE_CUDA_OBJECTS = $(addprefix $(GPU_STAGE_CUDA_DIR)/,$(addsuffix .o,$(GPU_STAGE_PRODUCT_SOURCES) gpu_compile/stage_main)) \
	$(addprefix $(GPU_STAGE_CUDA_DIR)/gpu_compile/,$(addsuffix .o,$(GPU_STAGE_CUDA_KERNELS)))

$(addprefix $(GPU_STAGE_CPU_DIR)/gpu_compile/,$(addsuffix .o,$(GPU_LEXICAL_DUAL_KERNELS))): $(GPU_STAGE_CPU_DIR)/gpu_compile/%.o: $(SRC)/gpu_compile/%.cu
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_CXXFLAGS) $(INC) -x c++ -MMD -MP -MF $@.d -c -o $@ $<

$(GPU_STAGE_CPU_DIR)/%.o: $(SRC)/%.cpp
	@mkdir -p $(@D)
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(GPU_STAGE_CXXFLAGS) $(INC) -MMD -MP -MF $@.d -c -o $@ $<

$(GPU_STAGE_CUDA_DIR)/%.o: $(SRC)/%.cpp $(GPU_NATIVE_ABI_STAMP)
	@mkdir -p $(@D)
	$(call quiet,CXX,$@)
	$(Q)$(CXX) $(GPU_STAGE_CUDA_HOST_FLAGS) $(INC) -DCXC_GPU_CUDA -MMD -MP -MF $@.d -c -o $@ $<

$(GPU_STAGE_CUDA_DIR)/gpu_compile/%.o: $(SRC)/gpu_compile/%.cu $(GPU_NATIVE_ABI_STAMP)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@test -n '$(GPU_CUDA_ARCH)' || { echo 'Set GPU_CUDA_ARCH to the execution GPU architecture, such as sm_86.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(call quiet,NVCC,$@)
	$(Q)"$(GPU_NVCC)" $(GPU_STAGE_CUDA_DEVICE_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" -arch=$(GPU_CUDA_ARCH) \
		-DCXC_GPU_CUDA $(INC) -MMD -MF $@.d -c -o $@ $<

cxc-gpu-stage: $(GPU_STAGE_CPU_OBJECTS) $(GPU_STAGE_MODEL_OBJS)
	$(call quiet,LINK,$(GPU_STAGE_CPU_OUTPUT))
	$(Q)$(CXX) $(GPU_STAGE_CXXFLAGS) -o $(GPU_STAGE_CPU_OUTPUT) $(GPU_STAGE_CPU_OBJECTS) $(GPU_STAGE_MODEL_OBJS)

cxc-gpu-stage-cuda: $(GPU_STAGE_CUDA_OBJECTS) $(GPU_STAGE_MODEL_OBJS)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	$(call quiet,LINK,$(GPU_STAGE_CUDA_OUTPUT))
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" -o $(GPU_STAGE_CUDA_OUTPUT) $(GPU_STAGE_CUDA_OBJECTS) $(GPU_STAGE_MODEL_OBJS)

GPU_NATIVE_HELPERS = gpu_compile/aarch64_literal_relocation gpu_compile/aarch64_conditional_relocation gpu_compile/aarch64_compare_four_args gpu_compile/aarch64_compare_select gpu_compile/aarch64_address_pair_relocation gpu_compile/lowir_leaf_codegen gpu_compile/integer_block_codegen gpu_compile/native_leaf_adapter gpu_compile/relocation gpu_compile/native_relocation_adapter gpu_compile/aarch64_branch_relocation gpu_compile/link_symbols gpu_compile/native_symbol_adapter gpu_compile/native_archive_adapter
GPU_NATIVE_CPU_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(GPU_NATIVE_HELPERS)))
GPU_NATIVE_ANALYSIS_CPU_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(CXC_NATIVE_ANALYSIS_IDS)))
GPU_NATIVE_LEX_HINT_OBJS = $(addprefix $(OBJDIR)/,$(addsuffix .o,$(CXC_NATIVE_LEX_HINT_IDS)))
$(GPU_NATIVE_CPU_OBJS) $(GPU_NATIVE_ANALYSIS_CPU_OBJS) $(GPU_NATIVE_LEX_HINT_OBJS): CC_FLAGS := $(filter-out -std=%,$(CC_FLAGS)) -std=c++17

# Opt-in CUDA dispatcher for the actual native CXC lexer. The phase objects,
# data model and target writers are shared; only the execution stage changes.
CXC_GPU_CUDA ?= 0
ifeq ($(CXC_GPU_CUDA),1)
ifeq ($(CXC_OUTPUT),cxc)
CXC_OUTPUT = cxc-cuda
endif
CXC_HOSTED_OUTPUT ?= cxc-hosted-cuda
CXC_ENGINE_OBJS := $(filter-out $(OBJDIR)/gpu_compile/stages.o $(GPU_NATIVE_CPU_OBJS) $(GPU_NATIVE_ANALYSIS_CPU_OBJS) $(OBJDIR)/gpu_compile/native_identifier_runs_cpu.o $(OBJDIR)/gpu_compile/native_comment_boundaries_cpu.o $(OBJDIR)/gpu_compile/lexical_state_columns.o,$(CXC_ENGINE_OBJS)) \
	$(GPU_STAGE_CUDA_DIR)/gpu_compile/stages.o $(addprefix $(GPU_STAGE_CUDA_DIR)/,$(addsuffix .o,$(GPU_NATIVE_HELPERS))) \
	$(addprefix $(GPU_STAGE_CUDA_DIR)/gpu_compile/,$(addsuffix .o,$(GPU_CUDA_KERNELS) reachability_cuda use_def_cuda)) \
	$(addprefix $(GPU_STAGE_CUDA_DIR)/,$(addsuffix .o,$(CXC_NATIVE_ANALYSIS_IDS))) \
	$(GPU_STAGE_CUDA_DIR)/gpu_compile/integer_block_codegen_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/scope_name_queries.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/signed_interval_batch_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/index_range_batch_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/live_alias_batch_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_branch_relocation_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_compare_select_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_address_pair_relocation_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/type_shape_equal_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/horizontal_whitespace_runs_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/physical_decimal_runs_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/simple_quoted_runs_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_literal_relocation_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/line_splice_columns_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_conditional_relocation_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/aarch64_compare_four_args_cuda.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/identifier_runs.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/lexical_comment_boundaries.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/lexical_state_columns.o $(GPU_STAGE_CUDA_DIR)/gpu_compile/lexical_state_columns_host.o
CXC_LINK_FLAGS += $(GPU_CUDA_LINK_FLAGS)
endif

# Separate object/output roots preserve the ordinary CPU build when opting in.
CXC_GPU_NATIVE_OUTPUT ?= cxc-cuda
cxc-native-cuda:
	@test -n '$(GPU_CUDA_ROOT)' || { echo 'Set GPU_CUDA_ROOT (or provide the CUDA link configuration explicitly).' >&2; exit 2; }
	$(Q)$(MAKE) CXC_GPU_CUDA=1 CXC_OUTPUT='$(CXC_GPU_NATIVE_OUTPUT)' OBJ='$(OBJ)/cxc-cuda' cxc

GPU_STAGE_UNIT_SOURCES = gpu_compile/cpu_unit.cpp gpu_compile/flat_ir_unit.cpp \
	gpu_compile/scalar_codegen_unit.cpp gpu_compile/lexer_unit.cpp \
	tests/gpu_reachability_unit.cpp tests/gpu_use_def_unit.cpp tests/gpu_relocation_unit.cpp \
	tests/gpu_brackets_unit.cpp tests/gpu_type_queries_unit.cpp tests/gpu_resident_unit.cpp
GPU_STAGE_UNIT_DIR = $(OBJDIR)/gpu-stage-units
GPU_STAGE_UNIT_CXXFLAGS ?= $(GPU_STAGE_CXXFLAGS) -UNDEBUG
GPU_STAGE_UNITS = $(addprefix $(GPU_STAGE_UNIT_DIR)/,cpu flat-ir scalar-codegen lexer lex-runs name-lookup constant-fold binary-codegen strict-facts native-linker aarch64-leaf-object aarch64-linker archive-selection leaf-compare leaf-wide leaf-binary64 leaf-compare64 leaf-unary64 leaf-conditional leaf-conversion leaf-select leaf-float leaf-const-binary leaf-identity leaf-float-compare leaf-divide leaf-float-unary leaf-compare-const leaf-float-convert leaf-integer-extrema leaf-shift-const leaf-float-to-int leaf-float-sqrt leaf-integer-bitcount lowir-loops lowir-critical-edges lowir-postdominators lowir-control-dependence lowir-reaching-defs lowir-register-intervals link-facts-json pe-executable pe-imports coff-pe-link)
GPU_STAGE_COMPONENT_TESTS = coff_object coff_object_reader coff_native_symbol_material coff_link_candidate_report coff_archive_reader coff_short_import_metadata coff_native_archive_link_plan coff_lowir_leaf elf_lowir_leaf elf_direct_forward_call coff_leaf_codegen aarch64_shift_leaf aarch64_integer_divrem aarch64_literal_relocation horizontal_whitespace_runs physical_decimal_runs simple_quoted_runs lowir_phi_edge_range_join lowir_direct_call_constants lowir_direct_return_alias lowir_stack_address_store lowir_branch_index_bounds lowir_copy_lifetime_effect lowir_unwind_call_summary lowir_call_effect_coverage lowir_phi_constants lowir_signed_cast_range lowir_cleanup_exit_paths lowir_return_origins lowir_call_argument_origins lowir_signed_branch_ranges lowir_null_branch_refinement lowir_release_acquire_candidates lowir_mixed_atomic_accesses lowir_memory_transfer_overlap aarch64_conditional_relocation aarch64_compare_four_args line_splice_columns lowir_affine_loop_bounds type_shape_equal lowir_known_bits lowir_unsigned_branch_ranges lowir_slot_overlap aarch64_compare_select aarch64_address_pair_relocation signed_interval_multiply lowir_known_branch_phi integer_block_multiply aarch64_integer_leaf aarch64_integer_block lowir_local_store_liveness resident_batch_stage native_strict_lifetime_policy native_strict_exception_flow resident_stage_dependencies native_archive_resolution integer_block_codegen live_alias_batch signed_interval_batch index_range_batch lowir_signed_range lowir_bounded_index_observations lowir_integer_faults compound_integer_leaf scalar_load_leaf_codegen scalar_store_leaf_codegen direct_call_cuda leaf_register_assignment resident_lowir_analysis_jobs native_cross_object_symbol_batches raw_literal_candidates_runtime strict_fact_partitions lowir_slot_init_partitions lowir_stack_lifetime_cfg lowir_feasible_cfg lowir_memory_initialization_copy lowir_live_borrow_uses lowir_literal_fold_rewrite raw_literal_regions lexical_comment_boundaries native_identifier_run_lookup native_source_positions_gpu native_scope_lookup_batch semantic_type_query_columns reachability use_def relocation relocation_absolute32 brackets type_queries resident link_symbols resident_session dominators lowir_facts lowir_liveness unary_codegen native_symbol_adapter lowir_pointer_origins lowir_pointer_derefs lowir_constprop resident_session_stream
GPU_STAGE_COMPONENT_CPU_UNITS = $(addprefix $(GPU_STAGE_UNIT_DIR)/component-,$(GPU_STAGE_COMPONENT_TESTS))
GPU_STAGE_COMPONENT_CUDA_UNITS = $(addprefix $(GPU_STAGE_CUDA_DIR)/component-,$(GPU_STAGE_COMPONENT_TESTS)) $(GPU_STAGE_CUDA_DIR)/component-qualified_type_cuda $(GPU_STAGE_CUDA_DIR)/component-aarch64_branch_relocation_cuda

$(GPU_STAGE_UNIT_DIR)/cpu: $(SRC)/gpu_compile/cpu_unit.cpp \
	$(addprefix $(GPU_STAGE_CPU_DIR)/,$(addsuffix .o,$(GPU_STAGE_CORE_SOURCES)))
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/link-facts-json: tests/native_link_device_facts_json_unit.cpp $(SRC)/native/link/link_facts_json.h
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<

$(GPU_STAGE_UNIT_DIR)/pe-executable: tests/native_pe_executable_unit.cpp $(GPU_STAGE_CPU_DIR)/native/image/pe_executable.o
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/pe-imports: tests/native_pe_imports_unit.cpp $(GPU_STAGE_CPU_DIR)/native/image/pe_imports.o
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/coff-pe-link: tests/native_coff_pe_link_unit.cpp $(addprefix $(GPU_STAGE_CPU_DIR)/,native/image/pe_executable.o native/image/pe_imports.o native/link/coff_pe_link.o native/object/object_file.o gpu_compile/coff_native_symbol_material.o gpu_compile/native_cross_object_symbol_batches.o gpu_compile/native_symbol_adapter.o gpu_compile/link_symbols.o)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/flat-ir: $(SRC)/gpu_compile/flat_ir_unit.cpp $(SRC)/gpu_compile/flat_ir.hpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -DCXC_FLAT_IR_UNIT_TEST -o $@ $<

$(GPU_STAGE_UNIT_DIR)/scalar-codegen: $(SRC)/gpu_compile/scalar_codegen_unit.cpp $(SRC)/gpu_compile/scalar_codegen.hpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<

$(GPU_STAGE_UNIT_DIR)/lexer: $(SRC)/gpu_compile/lexer_unit.cpp $(call frontend_objs,pptoken)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

# This target registers/builds unit binaries; it deliberately does not run them.
cxc-gpu-stage-unit-build: $(GPU_STAGE_UNITS) $(GPU_STAGE_COMPONENT_CPU_UNITS)

$(GPU_STAGE_COMPONENT_CPU_UNITS): $(GPU_STAGE_UNIT_DIR)/component-%: tests/gpu_%_unit.cpp \
	$(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_COMPONENT_CUDA_UNITS): $(GPU_STAGE_CUDA_DIR)/component-%: tests/gpu_%_unit.cpp \
	$(filter-out $(GPU_STAGE_CUDA_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CUDA_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -UNDEBUG -DCXC_GPU_CUDA -o $@ $^

# Compile/register explicit CUDA unit binaries without executing them. Running
# these tests requires an actual CUDA device and is a separate caller action.
cxc-gpu-stage-cuda-unit-build: $(GPU_STAGE_COMPONENT_CUDA_UNITS) $(GPU_STAGE_CUDA_DIR)/native-linker $(GPU_STAGE_CUDA_DIR)/aarch64-leaf-object $(GPU_STAGE_CUDA_DIR)/aarch64-linker $(GPU_STAGE_CUDA_DIR)/archive-selection $(GPU_STAGE_CUDA_DIR)/leaf-compare $(GPU_STAGE_CUDA_DIR)/leaf-wide $(GPU_STAGE_CUDA_DIR)/leaf-binary64 $(GPU_STAGE_CUDA_DIR)/leaf-compare64 $(GPU_STAGE_CUDA_DIR)/leaf-unary64 $(GPU_STAGE_CUDA_DIR)/leaf-conditional $(GPU_STAGE_CUDA_DIR)/leaf-conversion $(GPU_STAGE_CUDA_DIR)/leaf-select $(GPU_STAGE_CUDA_DIR)/leaf-float $(GPU_STAGE_CUDA_DIR)/leaf-const-binary $(GPU_STAGE_CUDA_DIR)/leaf-identity $(GPU_STAGE_CUDA_DIR)/leaf-float-compare $(GPU_STAGE_CUDA_DIR)/leaf-divide $(GPU_STAGE_CUDA_DIR)/leaf-float-unary $(GPU_STAGE_CUDA_DIR)/leaf-compare-const $(GPU_STAGE_CUDA_DIR)/leaf-float-convert $(GPU_STAGE_CUDA_DIR)/leaf-integer-extrema $(GPU_STAGE_CUDA_DIR)/leaf-shift-const $(GPU_STAGE_CUDA_DIR)/leaf-float-to-int $(GPU_STAGE_CUDA_DIR)/leaf-float-sqrt $(GPU_STAGE_CUDA_DIR)/leaf-integer-bitcount

GPU_NATIVE_LINK_UNIT_CXXFLAGS = $(GPU_STAGE_UNIT_CXXFLAGS)
GPU_NATIVE_LINK_UNIT_BASE = $(filter-out $(GPU_NATIVE_CPU_OBJS),$(call frontend_objs,lowir2native))
GPU_NATIVE_LINK_UNIT_CUDA = $(addprefix $(GPU_STAGE_CUDA_DIR)/,$(addsuffix .o,$(GPU_NATIVE_HELPERS))) \
	$(addprefix $(GPU_STAGE_CUDA_DIR)/gpu_compile/,scalar_codegen.o binary_codegen.o unary_codegen.o compare_codegen.o conditional_codegen.o conversion_codegen.o select_codegen.o float_codegen.o const_binary_codegen.o identity_codegen.o float_compare_codegen.o divide_codegen.o float_unary_codegen.o compare_const_codegen.o float_convert_codegen.o integer_extrema_codegen.o shift_const_codegen.o float_to_int_codegen.o float_sqrt_codegen.o integer_bitcount_codegen.o fma_codegen.o byte_swap_codegen.o rotate_codegen.o float_abs_codegen.o wide_compare_const_codegen.o compound_integer_leaf.o scalar_load_leaf_codegen.o scalar_store_leaf_codegen.o aarch64_branch_relocation_cuda.o aarch64_compare_select_cuda.o aarch64_address_pair_relocation_cuda.o aarch64_conditional_relocation_cuda.o aarch64_compare_four_args_cuda.o relocation_cuda.o link_symbols_cuda.o name_lookup.o)

$(GPU_STAGE_UNIT_DIR)/native-linker: tests/gpu_native_linker_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/native-linker: tests/gpu_native_linker_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/aarch64-leaf-object: tests/gpu_aarch64_leaf_object_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/aarch64-leaf-object: tests/gpu_aarch64_leaf_object_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

-include $(GPU_STAGE_CPU_OBJECTS:%=%.d) $(GPU_STAGE_CUDA_OBJECTS:%=%.d)
.PHONY: cxc-gpu-stage cxc-gpu-stage-cuda cxc-native-cuda cxc-gpu-stage-unit-build cxc-gpu-stage-cuda-unit-build

$(GPU_STAGE_UNIT_DIR)/lex-runs: $(SRC)/gpu_compile/lex_runs_unit.cpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<
$(GPU_STAGE_UNIT_DIR)/name-lookup: $(SRC)/gpu_compile/name_lookup_unit.cpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<
$(GPU_STAGE_UNIT_DIR)/constant-fold: $(SRC)/gpu_compile/constant_fold_unit.cpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<
$(GPU_STAGE_UNIT_DIR)/binary-codegen: $(SRC)/gpu_compile/binary_codegen_unit.cpp
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $<
$(GPU_STAGE_UNIT_DIR)/strict-facts: $(SRC)/gpu_compile/strict_facts_unit.cpp \
	$(addprefix $(GPU_STAGE_CPU_DIR)/,$(addsuffix .o,$(GPU_STAGE_CORE_SOURCES)))
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/device-unit: $(SRC)/gpu_compile/device_unit.cpp \
	$(filter-out $(GPU_STAGE_CUDA_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CUDA_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -o $@ $^
cxc-gpu-device-unit-build: $(GPU_STAGE_CUDA_DIR)/device-unit
.PHONY: cxc-gpu-device-unit-build
# Optional actual LowIR object/report unit sources; building these targets is
# separate from normal compiler and stage execution.
$(GPU_STAGE_UNIT_DIR)/lowir-facts: tests/gpu_lowir_facts_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/native-leaf-object: tests/gpu_native_leaf_object_unit.cpp $(CXC_ENGINE_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/integer-compare-select-leaf: tests/gpu_integer_compare_select_leaf_unit.cpp $(CXC_ENGINE_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

cxc-gpu-lowir-unit-build: $(GPU_STAGE_UNIT_DIR)/lowir-facts $(GPU_STAGE_UNIT_DIR)/native-leaf-object $(GPU_STAGE_UNIT_DIR)/integer-compare-select-leaf

$(GPU_STAGE_UNIT_DIR)/lowir-interprocedural-effects: tests/gpu_lowir_interprocedural_effects_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/lowir-interprocedural-effects: tests/gpu_lowir_interprocedural_effects_unit.cpp $(filter-out $(GPU_STAGE_CUDA_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CUDA_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -DCXC_GPU_CUDA -ccbin "$(GPU_CUDA_HOST_CXX)" -I$(SRC) -o $@ $^

cxc-gpu-lowir-unit-build cxc-gpu-stage-unit-build: $(GPU_STAGE_UNIT_DIR)/lowir-interprocedural-effects
cxc-gpu-stage-cuda-unit-build: $(GPU_STAGE_CUDA_DIR)/lowir-interprocedural-effects

$(GPU_STAGE_UNIT_DIR)/local-lowir_call_graph: tests/gpu_lowir_call_graph_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

cxc-gpu-stage-unit-build: $(GPU_STAGE_UNIT_DIR)/local-lowir_call_graph


$(GPU_STAGE_UNIT_DIR)/aarch64-linker: tests/gpu_aarch64_linker_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/aarch64-linker: tests/gpu_aarch64_linker_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)


$(GPU_STAGE_UNIT_DIR)/archive-selection: tests/gpu_archive_selection_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/archive-selection: tests/gpu_archive_selection_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

.PHONY: cxc-editor-shadow-unit-build
cxc-editor-shadow-unit-build: $(GPU_STAGE_UNIT_DIR)/editor-shadow
$(GPU_STAGE_UNIT_DIR)/editor-shadow: $(SRC)/sema/editor_shadow_unit.cpp $(OBJDIR)/sema/editor_shadow.o
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^


$(GPU_STAGE_UNIT_DIR)/leaf-compare: tests/gpu_compare_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-compare: tests/gpu_compare_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-wide: tests/gpu_wide_scalar_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-wide: tests/gpu_wide_scalar_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-binary64: tests/gpu_binary64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-binary64: tests/gpu_binary64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-compare64: tests/gpu_compare64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-compare64: tests/gpu_compare64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-unary64: tests/gpu_unary64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-unary64: tests/gpu_unary64_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-conditional: tests/gpu_conditional_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-conditional: tests/gpu_conditional_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-conversion: tests/gpu_conversion_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-conversion: tests/gpu_conversion_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-select: tests/gpu_select_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-select: tests/gpu_select_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-float: tests/gpu_float_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-float: tests/gpu_float_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-const-binary: tests/gpu_const_binary_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-const-binary: tests/gpu_const_binary_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-identity: tests/gpu_identity_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-identity: tests/gpu_identity_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-float-compare: tests/gpu_float_compare_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-float-compare: tests/gpu_float_compare_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-divide: tests/gpu_divide_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-divide: tests/gpu_divide_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-float-unary: tests/gpu_float_unary_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-float-unary: tests/gpu_float_unary_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-compare-const: tests/gpu_compare_const_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-compare-const: tests/gpu_compare_const_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-float-convert: tests/gpu_float_convert_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-float-convert: tests/gpu_float_convert_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)

$(GPU_STAGE_UNIT_DIR)/leaf-integer-extrema: tests/gpu_integer_extrema_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^

$(GPU_STAGE_CUDA_DIR)/leaf-integer-extrema: tests/gpu_integer_extrema_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)
$(GPU_STAGE_UNIT_DIR)/lowir-loops: src/gpu_compile/lowir_loops_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_UNIT_DIR)/lowir-critical-edges: src/gpu_compile/lowir_critical_edges_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_UNIT_DIR)/leaf-shift-const: tests/gpu_shift_const_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_CUDA_DIR)/leaf-shift-const: tests/gpu_shift_const_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)
$(GPU_STAGE_UNIT_DIR)/leaf-float-to-int: tests/gpu_float_to_int_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_CUDA_DIR)/leaf-float-to-int: tests/gpu_float_to_int_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)
$(GPU_STAGE_UNIT_DIR)/leaf-float-sqrt: tests/gpu_float_sqrt_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_CUDA_DIR)/leaf-float-sqrt: tests/gpu_float_sqrt_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)
$(GPU_STAGE_UNIT_DIR)/leaf-integer-bitcount: tests/gpu_integer_bitcount_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_CPU_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_NATIVE_LINK_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_CUDA_DIR)/leaf-integer-bitcount: tests/gpu_integer_bitcount_codegen_unit.cpp $(GPU_NATIVE_LINK_UNIT_BASE) $(GPU_NATIVE_LINK_UNIT_CUDA)
	@test -n '$(GPU_NVCC)' || { echo 'Set GPU_NVCC to the explicit CUDA nvcc executable.' >&2; exit 2; }
	@mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" $(INC) -DCXC_GPU_CUDA -UNDEBUG -o $@ $^ $(GPU_CUDA_LINK_FLAGS)
$(GPU_STAGE_UNIT_DIR)/lowir-postdominators: src/gpu_compile/lowir_postdominators_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_UNIT_DIR)/lowir-control-dependence: src/gpu_compile/lowir_control_dependence_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_UNIT_DIR)/lowir-reaching-defs: src/gpu_compile/lowir_reaching_defs_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_STAGE_UNIT_DIR)/lowir-register-intervals: src/gpu_compile/lowir_register_intervals_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	@mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

GPU_LEXICAL_UNIT_NAMES = utf8_columns source_line_index identifier_runs numeric_token_runs punctuator_columns scope_name_queries lexical_state_columns qualified_type_queries
GPU_LEXICAL_CPU_UNITS = $(addprefix $(GPU_STAGE_UNIT_DIR)/lexical-,$(GPU_LEXICAL_UNIT_NAMES))
GPU_LEXICAL_CUDA_UNITS = $(addprefix $(GPU_STAGE_CUDA_DIR)/lexical-,$(GPU_LEXICAL_UNIT_NAMES))
cxc-gpu-stage-unit-build: $(GPU_LEXICAL_CPU_UNITS)
cxc-gpu-stage-cuda-unit-build: $(GPU_LEXICAL_CUDA_UNITS)
$(GPU_LEXICAL_CPU_UNITS): $(GPU_STAGE_UNIT_DIR)/lexical-%: $(SRC)/gpu_compile/%_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_LEXICAL_CUDA_UNITS): $(GPU_STAGE_CUDA_DIR)/lexical-%: $(SRC)/gpu_compile/%_unit.cpp $(filter-out $(GPU_STAGE_CUDA_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CUDA_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -ccbin "$(GPU_CUDA_HOST_CXX)" -I$(SRC) -o $@ $^

GPU_LOCAL_FACT_UNIT_NAMES = lowir_pointer_nullness lowir_memory_access_ranges lowir_phi_parallel_copy lowir_local_facts lowir_pointer_alignment lowir_stack_epochs lowir_branch_facts lowir_effect_summary lowir_block_schedule lowir_induction_facts lowir_local_alias_pairs lowir_atomic_order_facts lowir_eh_regions lowir_loop_invariant lowir_value_interval lowir_memory_copy_facts lowir_dead_values resident_artifact_leases resident_dependency_graph
GPU_LOCAL_FACT_UNITS = $(addprefix $(GPU_STAGE_UNIT_DIR)/local-,$(GPU_LOCAL_FACT_UNIT_NAMES))
cxc-gpu-stage-unit-build: $(GPU_LOCAL_FACT_UNITS)
$(GPU_LOCAL_FACT_UNITS): $(GPU_STAGE_UNIT_DIR)/local-%: $(SRC)/gpu_compile/%_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^

cxc-editor-shadow-unit-build: $(GPU_STAGE_UNIT_DIR)/editor-native-type-lifetime
cxc-editor-shadow-unit-build: $(GPU_STAGE_UNIT_DIR)/editor-identifier-range
$(GPU_STAGE_UNIT_DIR)/editor-identifier-range: tests/editor_identifier_range_unit.cpp $(CXC_ENGINE_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

$(GPU_STAGE_UNIT_DIR)/editor-native-type-lifetime: tests/editor_native_type_lifetime_unit.cpp $(SRC)/sema/editor_inlay_facts_unit.cpp $(SRC)/sema/editor_declaration_facts_unit.cpp $(SRC)/sema/editor_result_contract_unit.cpp $(SRC)/sema/editor_call_context_unit.cpp $(SRC)/sema/editor_constraint_observations_unit.cpp $(SRC)/sema/editor_reference_contract_unit.cpp $(CXC_ENGINE_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

GPU_EXTENDED_LEAF_NAMES = integer_compare_select_codegen float_minmax_codegen integer_mul_add_codegen integer_abs_codegen float_copysign_codegen pointer_offset_codegen fma_codegen rotate_codegen byte_swap_codegen float_abs_codegen wide_compare_const_codegen direct_call_codegen aarch64_branch_relocation
GPU_EXTENDED_LEAF_CPU = $(addprefix $(GPU_STAGE_UNIT_DIR)/extended-,$(GPU_EXTENDED_LEAF_NAMES))
GPU_EXTENDED_LEAF_CUDA = $(addprefix $(GPU_STAGE_CUDA_DIR)/extended-,$(GPU_EXTENDED_LEAF_NAMES))
cxc-gpu-stage-unit-build: $(GPU_EXTENDED_LEAF_CPU)
cxc-gpu-stage-cuda-unit-build: $(GPU_EXTENDED_LEAF_CUDA)
$(GPU_EXTENDED_LEAF_CPU): $(GPU_STAGE_UNIT_DIR)/extended-%: tests/gpu_%_unit.cpp $(filter-out $(GPU_STAGE_CPU_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CPU_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) -o $@ $^
$(GPU_EXTENDED_LEAF_CUDA): $(GPU_STAGE_CUDA_DIR)/extended-%: tests/gpu_%_unit.cpp $(filter-out $(GPU_STAGE_CUDA_DIR)/gpu_compile/stage_main.o,$(GPU_STAGE_CUDA_OBJECTS)) $(GPU_STAGE_MODEL_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)"$(GPU_NVCC)" $(GPU_CUDA_FLAGS) -DCXC_GPU_CUDA -ccbin "$(GPU_CUDA_HOST_CXX)" -I$(SRC) -o $@ $^
# Explicit source-level native editor facts CLI suite.
# These real LowIR edits reuse opt::unlink_after and the native engine closure.
# Keep the independent read-only stage product free of optimizer link inputs.
GPU_NATIVE_REWRITE_TESTS = lowir_dead_value_rewrite lowir_known_branch_rewrite
GPU_NATIVE_REWRITE_UNITS = $(addprefix $(GPU_STAGE_UNIT_DIR)/native-,$(GPU_NATIVE_REWRITE_TESTS))
GPU_NATIVE_REWRITE_DEFINES = $(if $(filter 1,$(CXC_GPU_CUDA)),-DCXC_GPU_CUDA,)
cxc-gpu-stage-unit-build: $(GPU_NATIVE_REWRITE_UNITS)
$(GPU_NATIVE_REWRITE_UNITS): $(GPU_STAGE_UNIT_DIR)/native-%: tests/gpu_%_unit.cpp tests/gpu_lowir_rewrite_fixture.hpp $(CXC_ENGINE_OBJS)
	$(Q)mkdir -p $(@D)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(GPU_NATIVE_REWRITE_DEFINES) $(INC) -o $@ $< $(CXC_ENGINE_OBJS) $(CXC_LINK_FLAGS)

cxc-editor-scope-batch-cli: cxc
	$(PYTHON) tests/editor_scope_batch_cli.py $(CXC_OUTPUT)
.PHONY: cxc-editor-scope-batch-cli


.PHONY: cxc-editor-type-owner-pack-unit
cxc-editor-type-owner-pack-unit: tests/editor_type_owner_pack_unit.cpp $(SRC)/sema/editor_type_identity_unit.cpp $(call frontend_objs,cppgm)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

.PHONY: cxc-editor-result-contract-unit
cxc-editor-result-contract-unit: tests/editor_result_contract_unit.cpp $(SRC)/sema/editor_result_contract_unit.cpp $(call frontend_objs,cppgm)
	$(Q)$(CXX) $(GPU_STAGE_UNIT_CXXFLAGS) $(INC) $(CXC_LINK_FLAGS) -o $@ $^

.PHONY: cxc-editor-type-kind-name-unit
cxc-editor-type-kind-name-unit: tests/editor_type_kind_name_unit.cpp
	$(Q)$(CXX) $(CXXFLAGS) $(INC) -UNDEBUG -o $@ $<

.PHONY: cxc-editor-type-attributes-unit
cxc-editor-type-attributes-unit: src/sema/editor_type_attributes_unit.cpp
	$(Q)$(CXX) $(CC_FLAGS) $(INC) -o $@ $<
