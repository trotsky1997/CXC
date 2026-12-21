/* SPDX-License-Identifier: GPL-3.0-or-later
   Hooks reached after lookup or when the corresponding operator is built.
   Enforce primitive capabilities even when GCC later folds the operation. */
namespace cx_check {

static tree
value_type (tree e)
{
  if (!e || error_operand_p (e) || !TREE_TYPE (e) || TREE_TYPE (e) == error_mark_node)
    return NULL_TREE;
  return non_reference (TREE_TYPE (e));
}

static bool
raw_pointer (tree e)
{
  tree t = value_type (e);
  return t && TYPE_PTR_P (t) && !TYPE_PTRFN_P (t) && e != current_class_ptr;
}

static const char *
name_of (tree d)
{
  if (d && DECL_P (d) && DECL_NAME (d))
    return IDENTIFIER_POINTER (DECL_NAME (d));
  return "";
}

static const char *
type_name (tree t)
{
  if (t && t != error_mark_node)
    {
      t = non_reference (t);
      if (TYPE_PTR_P (t))
        t = TREE_TYPE (t);
      if (CLASS_TYPE_P (t))
        t = TYPE_MAIN_VARIANT (t);
      if (CLASS_TYPE_P (t) && TYPE_NAME (t))
        return name_of (TYPE_NAME (t));
    }
  return "";
}

static bool
one_of (const char *name, std::initializer_list<const char *> names)
{
  for (const char *s : names)
    if (!strcmp (name, s))
      return true;
  return false;
}

static bool
const_integer (tree t, HOST_WIDE_INT *result)
{
  if (!t || !value_type (t) || !INTEGRAL_TYPE_P (value_type (t)))
    return false;
  t = fold_non_dependent_expr (t, tf_none);
  if (!t || t == error_mark_node)
    return false;
  t = maybe_constant_value (t);
  if (!t || TREE_CODE (t) != INTEGER_CST || !tree_fits_shwi_p (t))
    return false;
  *result = tree_to_shwi (t);
  return true;
}

static bool
untrusted_pointer (tree p)
{
  if (!p || !raw_pointer (p))
    return false;
  STRIP_NOPS (p);
  /* The language-generated access behind a C++ reference or *this is
     different from dereferencing a raw pointer expression.  */
  return p != current_class_ptr && !REFERENCE_REF_P (p);
}

// GCC lowers a range-for to three hidden declarations in sk_for. While it
// builds ++begin and *begin, the active scope is the immediately nested
// block. User expressions at the same location (including macro expansions)
// must never inherit an exemption from the generated cursor.
static bool
generated_range_cursor (tree cursor)
{
  if (processing_template_decl || !cursor || !VAR_P (cursor)
      || !DECL_ARTIFICIAL (cursor) || DECL_NAME (cursor) != for_begin__identifier
      || !raw_pointer (cursor))
    return false;
  cxx_binding *begin = IDENTIFIER_BINDING (for_begin__identifier);
  cxx_binding *end = IDENTIFIER_BINDING (for_end__identifier);
  cxx_binding *range = IDENTIFIER_BINDING (for_range__identifier);
  if (!begin || !end || !range || begin->value != cursor || !begin->scope
      || begin->scope->kind != sk_for || end->scope != begin->scope
      || range->scope != begin->scope || !current_binding_level
      || current_binding_level->kind != sk_block
      || current_binding_level->level_chain != begin->scope)
    return false;
  tree limit = end->value, source = range->value;
  if (!source || !VAR_P (source) || !DECL_ARTIFICIAL (source)
      || !limit || !VAR_P (limit) || !DECL_ARTIFICIAL (limit)
      || DECL_CONTEXT (cursor) != current_function_decl
      || DECL_CONTEXT (limit) != current_function_decl
      || DECL_CONTEXT (source) != current_function_decl
      || !value_type (limit) || !same_type_p (TREE_TYPE (cursor), TREE_TYPE (limit)))
    return false;
  tree type = value_type (source), element = TREE_TYPE (TREE_TYPE (cursor));
  if (!type || !element || element == error_mark_node)
    return false;
  if (TREE_CODE (type) == ARRAY_TYPE)
    {
      tree domain = TYPE_DOMAIN (type);
      return domain && TYPE_MAX_VALUE (domain)
             && TREE_CODE (TYPE_MAX_VALUE (domain)) == INTEGER_CST
             && same_type_p (element, TREE_TYPE (type));
    }

  // Arbitrary user begin/end implementations can return unrelated raw
  // pointers. Require the SDK's primary library template and element type.
  type = TYPE_MAIN_VARIANT (type);
  if (!CLASS_TYPE_P (type) || !CLASSTYPE_TEMPLATE_INSTANTIATION (type)
      || !CLASSTYPE_TEMPLATE_INFO (type) || CP_TYPE_CONTEXT (type) != std_node
      || !in_system_header_at (DECL_SOURCE_LOCATION (TYPE_MAIN_DECL (type))))
    return false;
  tree primary = CLASSTYPE_TI_TEMPLATE (type);
  if (!primary || TREE_CODE (primary) != TEMPLATE_DECL || !PRIMARY_TEMPLATE_P (primary)
      || !in_system_header_at (DECL_SOURCE_LOCATION (primary)))
    return false;
  tree args = CLASSTYPE_TI_ARGS (type);
  if (!args || TREE_CODE (args) != TREE_VEC || TREE_VEC_LENGTH (args) < 1)
    return false;
  tree item = TREE_VEC_ELT (args, 0);
  if (!item || !TYPE_P (item)
      || !same_type_ignoring_top_level_qualifiers_p (element, item))
    return false;
  if (is_std_init_list (type))
    return TREE_VEC_LENGTH (args) == 1 && CP_TYPE_CONST_P (element);
  return DECL_NAME (primary) == get_identifier ("array")
         && TREE_VEC_LENGTH (args) == 2 && TREE_VEC_ELT (args, 1)
         && TREE_CODE (TREE_VEC_ELT (args, 1)) == INTEGER_CST;
}

static void
indexed (location_t loc, tree base, tree subscript)
{
  tree t = value_type (base);
  if (!t || !subscript || !value_type (subscript))
    return;
  if (TYPE_PTR_P (t))
    {
      require (loc, "pointer_arithmetic", 1004,
               "indexing a raw pointer requires unsafe(pointer_arithmetic)");
      return;
    }
  if (TREE_CODE (t) != ARRAY_TYPE)
    return;
  tree domain = TYPE_DOMAIN (t);
  HOST_WIDE_INT last = 0, i = 0;
  bool sized = domain && const_integer (TYPE_MAX_VALUE (domain), &last);
  if (const_integer (subscript, &i))
    {
      if (i < 0 || (sized && i > last))
        reject (loc, 3001, "constant array index is outside the array");
      else if (!sized)
        require (loc, "unchecked_index", 3002, "array extent is unknown");
    }
  else if (!sized)
    require (loc, "unchecked_index", 3002, "unbounded array access requires unsafe(unchecked_index)");
  else if (flag_cxc_portable)
    prove_later (loc, ARRAY_REF, 3003, "portable mode needs a proven array index or checked access",
                 subscript);
}

static void
check_c_api (location_t loc, tree fn, const char *name)
{
  if (!strncmp (name, "__builtin_", 10))
    name += 10;
  if (one_of (name, {"setjmp", "longjmp", "_setjmp", "_longjmp", "sigsetjmp",
                     "siglongjmp", "__sigsetjmp", "unreachable"}))
    reject (loc, 1013, "non-local jumps and unchecked unreachable paths are forbidden");
  else if (one_of (name, {"malloc", "calloc", "aligned_alloc", "realloc", "alloca",
                          "posix_memalign", "valloc", "strdup", "strndup"}))
    require (loc, "allocation", 1001, "raw allocation requires unsafe(allocation)");
  else if (one_of (name, {"free", "cfree"}))
    require (loc, "deallocation", 1002, "raw release requires unsafe(deallocation)");
  else if (one_of (name, {"memcpy", "mempcpy", "memset", "memmove", "memcmp", "bcopy",
                          "strcpy", "strcat", "strncpy", "strncat", "gets", "sprintf",
                          "vsprintf", "memchr", "strlen", "strchr", "strstr", "strcmp",
                          "__memcpy_chk", "__memmove_chk", "__memset_chk"}))
    require (loc, "raw_memory", 1006, "raw memory operation requires unsafe(raw_memory)");
  else if (stdarg_p (TREE_TYPE (fn)))
    require (loc, "variadic", 1009, "C variadic call requires unsafe(variadic)");
  else if (!fndecl_built_in_p (fn) && !DECL_ARTIFICIAL (fn)
           && !lookup_attribute ("cx", "unsafe", DECL_ATTRIBUTES (fn))
           && !one_of (name, {"abort", "exit", "_Exit", "terminate"}))
    require (loc, "ffi", 1011, "C linkage call requires unsafe(ffi)");
}
} // namespace cx_check

void
cxc_check_operation (location_t loc, cxc_operation op, tree value, tree other)
{
  using namespace cx_check;
  if (!checking (loc))
    return;
  /* Leave type-dependent expressions to instantiation.  Syntactically
     dangerous operations have to be checked in template definitions too. */
  switch (op)
    {
    case CX_RAW_NEW:
      require (loc, "allocation", 1001, "raw allocation requires unsafe(allocation)");
      break;
    case CX_RAW_DELETE:
      require (loc, "deallocation", 1002, "raw delete requires unsafe(deallocation)");
      break;
    case CX_REINTERPRET:
    case CX_CONST_CAST:
      require (loc, "cast", 1005, "reinterpret_cast and const_cast require unsafe(cast)");
      break;
    case CX_STATIC_CAST:
      if (!processing_template_decl && other && other != error_mark_node
          && TYPE_PTR_P (other) && raw_pointer (value)
          && !same_type_ignoring_top_level_qualifiers_p (TREE_TYPE (other),
                                                         TREE_TYPE (value_type (value)))
          && !VOID_TYPE_P (TREE_TYPE (other)))
        {
          tree old = TREE_TYPE (value_type (value)), dest = TREE_TYPE (other);
          // A conversion to a base subobject is checked by the language.
          if (!CLASS_TYPE_P (dest) || !CLASS_TYPE_P (old)
              || !DERIVED_FROM_P (dest, old))
            require (loc, "cast", 1005, "raw pointer downcast requires unsafe(cast)");
        }
      break;
    case CX_C_CAST:
      if (other && other != error_mark_node && !VOID_TYPE_P (other))
        reject (loc, 1012, "use an explicit named conversion instead of a C-style cast");
      break;
    case CX_ASM:
      require (loc, "asm", 1008, "inline assembly requires unsafe(asm)");
      break;
    case CX_STAR:
    case CX_ARROW:
      if (value && (!processing_template_decl || !type_dependent_expression_p (value))
          && untrusted_pointer (value)
          && !(op == CX_STAR && generated_range_cursor (value)))
        require (loc, "pointer_deref", 1003, "raw pointer access requires unsafe(pointer_deref)");
      break;
    case CX_INDEX:
      if (!processing_template_decl)
        indexed (loc, value, other);
      break;
    case CX_RETURN_LOCAL:
      // A reference to an automatic object cannot outlive this call.
      // Do this before implicit move changes the value category or GCC
      // substitutes a null address for a diagnosed dangling reference.
      if (value && !processing_template_decl && other && TYPE_REF_P (other))
        {
          tree v = tree_strip_any_location_wrapper (value);
          while (v && TREE_CODE (v) == PAREN_EXPR)
            v = tree_strip_any_location_wrapper (TREE_OPERAND (v, 0));
          if (v && (VAR_P (v) || TREE_CODE (v) == PARM_DECL) && !DECL_ARTIFICIAL (v)
              && !TREE_STATIC (v) && !DECL_EXTERNAL (v) && !TYPE_REF_P (TREE_TYPE (v))
              && DECL_CONTEXT (v) == current_function_decl)
            reject (loc, 2004, "returning a reference to a local object",
                    DECL_SOURCE_LOCATION (v));
        }
      break;
    case CX_POINTER_ARITHMETIC:
      require (loc, "pointer_arithmetic", 1004,
               "raw pointer arithmetic requires unsafe(pointer_arithmetic)");
      break;
    }
}

void
cxc_check_binary (location_t loc, tree_code op, tree lhs, tree rhs)
{
  using namespace cx_check;
  if (processing_template_decl || !checking (loc) || !value_type (lhs))
    return;
  tree t = value_type (lhs);
  if (CLASS_TYPE_P (t) || (rhs && value_type (rhs) && CLASS_TYPE_P (value_type (rhs))))
    return;
  bool step = op == PREINCREMENT_EXPR || op == POSTINCREMENT_EXPR
              || op == PREDECREMENT_EXPR || op == POSTDECREMENT_EXPR;
  if ((op == PLUS_EXPR || op == MINUS_EXPR || step)
      && (raw_pointer (lhs) || raw_pointer (rhs) || TREE_CODE (t) == ARRAY_TYPE
          || (value_type (rhs) && TREE_CODE (value_type (rhs)) == ARRAY_TYPE)))
    {
      if (op == PREINCREMENT_EXPR && !rhs && generated_range_cursor (lhs))
        return;
      cxc_check_operation (loc, CX_POINTER_ARITHMETIC, lhs);
      return;
    }
  if (!INTEGRAL_TYPE_P (t) || (rhs && (!value_type (rhs)
                                       || !INTEGRAL_TYPE_P (value_type (rhs)))))
    return;
  HOST_WIDE_INT a = 0, b = 0;
  // Use the target's integer widths, including Windows LLP64. A conversion
  // to unsigned is well-defined and is never diagnosed as signed overflow.
  const unsigned promoted = TYPE_PRECISION (integer_type_node);
  const unsigned width_a = MAX (promoted, TYPE_PRECISION (t));
  tree right = rhs ? value_type (rhs) : t;
  const unsigned width_b = MAX (promoted, TYPE_PRECISION (right));
  const unsigned width = MAX (width_a, width_b);
  bool signed_result = !(TYPE_UNSIGNED (t) && TYPE_PRECISION (t) >= width)
                       && !(TYPE_UNSIGNED (right) && TYPE_PRECISION (right) >= width);
  const bool binary_arithmetic = op == PLUS_EXPR || op == MINUS_EXPR || op == MULT_EXPR;
  if (signed_result && (binary_arithmetic || op == TRUNC_DIV_EXPR || op == TRUNC_MOD_EXPR
                        || op == NEGATE_EXPR) && const_integer (lhs, &a)
      && (op == NEGATE_EXPR || const_integer (rhs, &b)))
    {
      wide_int x = wi::shwi (a, width);
      wide_int y = wi::shwi (b, width);
      wi::overflow_type overflow = wi::OVF_NONE;
      if (op == PLUS_EXPR)
        wi::add (x, y, SIGNED, &overflow);
      else if (op == MINUS_EXPR)
        wi::sub (x, y, SIGNED, &overflow);
      else if (op == MULT_EXPR)
        wi::mul (x, y, SIGNED, &overflow);
      else if (op == NEGATE_EXPR)
        wi::neg (x, &overflow);
      else if (b == -1 && wi::eq_p (x, wi::min_value (width, SIGNED)))
        reject (loc, 3004, "signed minimum divided by minus one is not representable");
      if (overflow != wi::OVF_NONE)
        reject (loc, 3009, "constant signed arithmetic overflows the promoted type");
    }
  if (op == TRUNC_DIV_EXPR || op == TRUNC_MOD_EXPR)
    {
      if (const_integer (rhs, &b) && b == 0)
        reject (loc, 3004, "constant integer divisor is zero");
      else if (flag_cxc_portable && (!const_integer (rhs, &b)
               || (b == -1 && !TYPE_UNSIGNED (t) && !const_integer (lhs, &a))))
        prove_later (loc, op, 3005, "portable division requires a proven divisor or a checked operation");
    }
  else if (op == LSHIFT_EXPR || op == RSHIFT_EXPR)
    {
      if (const_integer (rhs, &b))
        {
          if (b < 0 || (unsigned HOST_WIDE_INT) b >= width_a)
            reject (loc, 3006, "invalid shift count");
        }
      else if (flag_cxc_portable)
        prove_later (loc, op, 3007, "portable shift requires a proven count");
    }
  else if (flag_cxc_portable && (step ? !TYPE_UNSIGNED (t) : signed_result)
           && (op == PLUS_EXPR || op == MINUS_EXPR || op == MULT_EXPR
               || op == NEGATE_EXPR || step)
           && (step || !const_integer (lhs, &a) || (rhs && !const_integer (rhs, &b))))
    prove_later (loc, op, 3008, "use checked arithmetic for unproven signed operations in portable mode");
}

void
cxc_verify_call (location_t loc, tree fn, int, tree *)
{
  using namespace cx_check;
  if (processing_template_decl || !fn || TREE_CODE (fn) != FUNCTION_DECL
      || !checking (loc))
    return;
  const char *name = name_of (fn);
  if (tree attr = lookup_attribute ("cx", "unsafe", DECL_ATTRIBUTES (fn)))
    {
      string needed = capability (TREE_VALUE (attr), loc);
      if (needed == "*")
        needed = "unsafe_call";
      require (loc, needed.c_str (), 1010, "calling an unsafe function requires its explicit capability");
    }
  if (DECL_LANG_SPECIFIC (fn) && DECL_NAME (fn))
    {
      if (DECL_OVERLOADED_OPERATOR_IS (fn, NEW_EXPR)
          || DECL_OVERLOADED_OPERATOR_IS (fn, VEC_NEW_EXPR))
        require (loc, "allocation", 1001, "allocation operator requires unsafe(allocation)");
      if (DECL_OVERLOADED_OPERATOR_IS (fn, DELETE_EXPR)
          || DECL_OVERLOADED_OPERATOR_IS (fn, VEC_DELETE_EXPR))
        require (loc, "deallocation", 1002, "release operator requires unsafe(deallocation)");
    }
  if (legacy (DECL_SOURCE_LOCATION (fn)))
    require (loc, "ffi", 1011, "legacy dependency call requires unsafe(ffi)");
  else if (DECL_EXTERN_C_P (fn) || fndecl_built_in_p (fn))
    check_c_api (loc, fn, name);
  else if (!DECL_ARTIFICIAL (fn) && stdarg_p (TREE_TYPE (fn)))
    require (loc, "variadic", 1009, "C variadic call requires unsafe(variadic)");
}
