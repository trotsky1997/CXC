/* SPDX-License-Identifier: GPL-3.0-or-later
   Conservative direct mutable-view carrier reborrows. Included inside
   cx_check, after typed standard operations and checked scalar effects. */

static bool
sdk_span (tree type)
{
  type = type ? non_reference (type) : NULL_TREE;
  return type && class_in_std (type) && !strcmp (type_name (type), "span")
         && TYPE_NAME (type) && DECL_P (TYPE_NAME (type))
         && in_system_header_at (DECL_SOURCE_LOCATION (TYPE_NAME (type)));
}

static bool
carrier_shape (tree type, tree &field)
{
  field = NULL_TREE;
  type = type ? non_reference (type) : NULL_TREE;
  if (sdk_span (type))
    return writable_loan (type);
  if (!type || TREE_CODE (type) != RECORD_TYPE || !CLASS_TYPE_P (type)
      || class_in_std (type) || TYPE_HAS_NONTRIVIAL_DESTRUCTOR (type)
      || (TYPE_BINFO (type) && BINFO_N_BASE_BINFOS (TYPE_BINFO (type))))
    return false;
  for (tree item = TYPE_FIELDS (type); item; item = DECL_CHAIN (item))
    if (TREE_CODE (item) == FIELD_DECL && !DECL_ARTIFICIAL (item))
      {
        tree part = TREE_TYPE (item);
        if (TYPE_REF_P (part) || TYPE_PTR_P (part) || TYPE_VOLATILE (part)
            || DECL_BIT_FIELD (item))
          return false;
        if (sdk_span (part) && writable_loan (part))
          {
            if (field)
              return false;
            field = item;
          }
        else if (!SCALAR_TYPE_P (part))
          return false;
      }
  return field != NULL_TREE;
}

static bool
owned_array (tree source)
{
  source = strip (source);
  if (!local_storage (source) || TYPE_REF_P (TREE_TYPE (source))
      || TYPE_PTR_P (TREE_TYPE (source)) || source_alias (source))
    return false;
  tree type = value_type (source);
  if (TREE_CODE (type) == ARRAY_TYPE)
    return SCALAR_TYPE_P (TREE_TYPE (type));
  if (class_in_std (type) && !strcmp (type_name (type), "array")
      && TYPE_NAME (type) && DECL_P (TYPE_NAME (type))
      && in_system_header_at (DECL_SOURCE_LOCATION (TYPE_NAME (type))))
    {
      tree args = specialization_args (type);
      return args && TREE_VEC_LENGTH (args) == 2
             && SCALAR_TYPE_P (TREE_VEC_ELT (args, 0));
    }
  return false;
}

// An initial view must have an independently established backing identity.
// This first increment accepts a direct SDK span construction over an owned
// local scalar array, and an aggregate field initialized by that expression.
// User constructors/factories and raw pointer/count construction are opaque.
static bool
array_span_birth (tree expr, unsigned depth = 0)
{
  if (!expr || depth > 24)
    return false;
  expr = strip (expr);
  if (TREE_CODE (expr) == TARGET_EXPR)
    return array_span_birth (TARGET_EXPR_INITIAL (expr), depth + 1);
  if (TREE_CODE (expr) == COMPOUND_EXPR || TREE_CODE (expr) == INIT_EXPR)
    return array_span_birth (result_expression (expr), depth + 1);
  tree fn = call_p (expr) ? callee (expr) : NULL_TREE;
  return fn && DECL_CONSTRUCTOR_P (fn) && sdk_span (DECL_CONTEXT (fn))
         && in_system_header_at (DECL_SOURCE_LOCATION (fn)) && arg_count (expr) == 2
         && owned_array (arg (expr, 1));
}

static bool
checked_carrier_birth (tree expr, tree type, tree hint, tree &field)
{
  tree selected;
  if (!carrier_shape (type, selected))
    return false;
  field = selected;
  if (!selected)
    return array_span_birth (expr);
  if (hint)
    return hint == selected && array_span_birth (expr);
  expr = strip (expr);
  if (!expr || TREE_CODE (expr) != CONSTRUCTOR)
    return false;
  unsigned HOST_WIDE_INT index;
  tree member, value;
  bool found = false;
  FOR_EACH_CONSTRUCTOR_ELT (CONSTRUCTOR_ELTS (expr), index, member, value)
    if (member == selected)
      found = array_span_birth (value);
    else if (TREE_SIDE_EFFECTS (value))
      return false; // Later metadata initialization cannot rebind the view.
  return found;
}

enum class origin_kind { unknown, empty, carrier };
struct carrier_origin {
  origin_kind kind = origin_kind::unknown;
  tree parameter = NULL_TREE;
  tree field = NULL_TREE;
};

static carrier_origin
join_origin (carrier_origin left, carrier_origin right)
{
  if (left.kind == origin_kind::unknown || right.kind == origin_kind::unknown)
    return {};
  if (left.kind == origin_kind::empty)
    return right;
  if (right.kind == origin_kind::empty)
    return left;
  return left.parameter == right.parameter && left.field == right.field ? left : carrier_origin{};
}

static carrier_origin
direct_carrier (tree expr, tree fn)
{
  expr = strip (expr);
  if (!expr || !sdk_span (value_type (expr)) || !writable_loan (value_type (expr)))
    return {};
  tree field = NULL_TREE, parameter = expr;
  if (TREE_CODE (expr) == COMPONENT_REF && !TREE_OPERAND (expr, 2))
    {
      field = TREE_OPERAND (expr, 1);
      parameter = strip (TREE_OPERAND (expr, 0));
      if (!field || TREE_CODE (field) != FIELD_DECL || TYPE_REF_P (TREE_TYPE (field)))
        return {};
    }
  if (!parameter || TREE_CODE (parameter) != PARM_DECL || DECL_CONTEXT (parameter) != fn)
    return {};
  tree owner = value_type (parameter);
  if (TYPE_PTR_P (owner))
    {
      if (!DECL_IOBJ_MEMBER_FUNCTION_P (fn) || parameter != DECL_ARGUMENTS (fn))
        return {};
      owner = TREE_TYPE (owner);
    }
  tree expected;
  if (!carrier_shape (owner, expected) || expected != field)
    return {};
  return {origin_kind::carrier, parameter, field};
}

// Only a typed default-constructed empty span is empty. A global, an owned
// subobject, an arbitrary call and a missing origin are all unknown.
static carrier_origin
returned_carrier (tree expr, tree fn, unsigned depth = 0)
{
  if (!expr || depth > 32)
    return {};
  expr = strip (expr);
  switch (TREE_CODE (expr))
    {
    case INIT_EXPR: case MODIFY_EXPR: case COMPOUND_EXPR:
      return returned_carrier (result_expression (expr), fn, depth + 1);
    case TARGET_EXPR:
      return returned_carrier (TARGET_EXPR_INITIAL (expr), fn, depth + 1);
    case COND_EXPR:
      return join_origin (returned_carrier (TREE_OPERAND (expr, 1), fn, depth + 1),
                          returned_carrier (TREE_OPERAND (expr, 2), fn, depth + 1));
    default: break;
    }
  auto direct = direct_carrier (expr, fn);
  if (direct.kind == origin_kind::carrier)
    return direct;
  tree called = call_p (expr) ? callee (expr) : NULL_TREE;
  if (!called || !in_system_header_at (DECL_SOURCE_LOCATION (called)))
    return {};
  if (DECL_CONSTRUCTOR_P (called))
    {
      tree product = DECL_CONTEXT (called);
      if (!sdk_span (product))
        return {};
      if (arg_count (expr) == 1)
        return {origin_kind::empty, NULL_TREE, NULL_TREE};
      return arg_count (expr) == 2
             ? returned_carrier (arg (expr, 1), fn, depth + 1) : carrier_origin{};
    }
  if (!DECL_IOBJ_MEMBER_FUNCTION_P (called) || !sdk_span (object_type (called))
      || !DECL_CONST_MEMFUNC_P (called) || !sdk_span (TREE_TYPE (TREE_TYPE (called))))
    return {};
  return direct_carrier (arg (expr, 0), fn);
}

struct stable_carrier_scan {
  tree function, parameter, field;
  unsigned budget = 4096;

  bool field_read (tree expr) const
  {
    expr = strip (expr);
    if (!expr)
      return false;
    if (!field)
      return expr == parameter;
    return TREE_CODE (expr) == COMPONENT_REF && !TREE_OPERAND (expr, 2)
           && TREE_OPERAND (expr, 1) == field
           && strip (TREE_OPERAND (expr, 0)) == parameter;
  }

  bool check (tree node)
  {
    if (!node)
      return true;
    if (!budget)
      return false;
    --budget;
    if (TYPE_P (node) || DECL_P (node))
      return node != parameter || !field;
    switch (TREE_CODE (node))
      {
      case STATEMENT_LIST:
        for (tree_stmt_iterator it = tsi_start (node); !tsi_end_p (it); tsi_next (&it))
          if (!check (tsi_stmt (it))) return false;
        return true;
      case BIND_EXPR:
        for (tree v = BIND_EXPR_VARS (node); v; v = DECL_CHAIN (v))
          if (VAR_P (v) && !check (DECL_INITIAL (v))) return false;
        return check (BIND_EXPR_BODY (node));
      case DECL_EXPR:
        return !VAR_P (DECL_EXPR_DECL (node)) || check (DECL_INITIAL (DECL_EXPR_DECL (node)));
      case LAMBDA_EXPR: case ASM_EXPR: case MEM_REF:
        return false;
      case INIT_EXPR: case MODIFY_EXPR: case PREINCREMENT_EXPR: case POSTINCREMENT_EXPR:
      case PREDECREMENT_EXPR: case POSTDECREMENT_EXPR:
        {
          tree lhs = strip (TREE_OPERAND (node, 0));
          if (TREE_CODE (node) == INIT_EXPR && lhs == DECL_RESULT (function))
            return check (TREE_OPERAND (node, 1));
          if (lhs == parameter || (field && TREE_CODE (lhs) == COMPONENT_REF
                                  && TREE_OPERAND (lhs, 1) == field))
            return false;
          // A different scalar field is independent; do not interpret a
          // write through an unclassified pointer or whole-record alias.
          if (TREE_CODE (lhs) == COMPONENT_REF)
            {
              if (!SCALAR_TYPE_P (TREE_TYPE (lhs)) || TYPE_PTR_P (TREE_TYPE (lhs))
                  || TYPE_REF_P (TREE_TYPE (lhs))) return false;
            }
          else if (!storage (lhs) || TYPE_REF_P (TREE_TYPE (lhs))) return false;
          return TREE_CODE_LENGTH (TREE_CODE (node)) < 2 || check (TREE_OPERAND (node, 1));
        }
      case CALL_EXPR: case AGGR_INIT_EXPR:
        {
          tree called = callee (node);
          if (!called) return false;
          bool span = in_system_header_at (DECL_SOURCE_LOCATION (called))
                      && sdk_span (object_type (called));
          bool constructor = DECL_CONSTRUCTOR_P (called);
          unsigned first = 0;
          if (span)
            {
              if (constructor)
                {
                  if (field_read (arg (node, 0)) || subject (arg (node, 0)) == parameter) return false;
                }
              else if (!DECL_CONST_MEMFUNC_P (called)) return false;
              first = 1;
            }
          else if (!scalar_query (called))
            return false; // No const-signature or unknown-callee trust.
          if (span && !constructor && !field_read (arg (node, 0))
              && !check (arg (node, 0))) return false;
          for (unsigned i = first; i < unsigned (arg_count (node)); ++i)
            if (!field_read (arg (node, i)) && !check (arg (node, i))) return false;
          return true;
        }
      case COMPONENT_REF:
        if (!TREE_OPERAND (node, 2) && strip (TREE_OPERAND (node, 0)) == parameter)
          return TREE_OPERAND (node, 1) == field
                 || (SCALAR_TYPE_P (TREE_TYPE (node)) && !TYPE_PTR_P (TREE_TYPE (node))
                     && !TYPE_REF_P (TREE_TYPE (node)));
        break;
      case ADDR_EXPR:
        if (subject (node) == parameter) return false;
        break;
      default: break;
      }
    if (EXPR_P (node))
      for (int i = 0; i < TREE_OPERAND_LENGTH (node); ++i)
        if (!check (TREE_OPERAND (node, i))) return false;
    if (TREE_CODE (node) == CONSTRUCTOR)
      {
        unsigned HOST_WIDE_INT i; tree v;
        FOR_EACH_CONSTRUCTOR_VALUE (CONSTRUCTOR_ELTS (node), i, v)
          if (!check (v)) return false;
      }
    return true;
  }
};

struct returned_carrier_scan {
  tree function;
  carrier_origin origin{origin_kind::empty, NULL_TREE, NULL_TREE};
  unsigned budget = 4096;
  bool seen = false;
};

static tree
inspect_returned_carrier (tree *input, int *walk, void *data)
{
  auto &scan = *static_cast<returned_carrier_scan *> (data);
  tree node = *input;
  if (!node) return NULL_TREE;
  if (!scan.budget--) return node;
  if (TYPE_P (node) || DECL_P (node)) { *walk = 0; return NULL_TREE; }
  if (TREE_CODE (node) == LAMBDA_EXPR) return node;
  if (TREE_CODE (node) == RETURN_EXPR)
    {
      *walk = 0;
      scan.seen = true;
      auto origin = returned_carrier (TREE_OPERAND (node, 0), scan.function);
      scan.origin = join_origin (scan.origin, origin);
      return origin.kind == origin_kind::unknown ? node : NULL_TREE;
    }
  return NULL_TREE;
}

static map<unsigned, tree> stable_carrier_fields;

static void
record_reborrow_contract (tree fn, bool complete_returns)
{
  if (!DECL_SAVED_TREE (fn) || DECL_VIRTUAL_P (fn) || DECL_HAS_CONTRACTS_P (fn)
      || legacy (DECL_SOURCE_LOCATION (fn))
      || lookup_attribute ("cx", "unsafe", DECL_ATTRIBUTES (fn)))
    return;
  // Cache the field-identity effect while the complete checked source
  // body still exists. Re-inspecting a later folded body is not a proof.
  tree first = DECL_ARGUMENTS (fn);
  if (first)
    {
      tree owner = value_type (first);
      if (DECL_IOBJ_MEMBER_FUNCTION_P (fn) && TYPE_PTR_P (owner)) owner = TREE_TYPE (owner);
      tree field;
      if (carrier_shape (owner, field))
        {
          stable_carrier_scan stable{fn, first, field};
          if (stable.check (DECL_SAVED_TREE (fn))) stable_carrier_fields[DECL_UID (fn)] = field;
        }
    }
  // This increment proves direct span children only. Optional-bearing
  // carriers require their own selected-alternative construction proof.
  if (!complete_returns || !sdk_span (TREE_TYPE (TREE_TYPE (fn))) || TYPE_REF_P (TREE_TYPE (TREE_TYPE (fn)))
      || TYPE_PTR_P (TREE_TYPE (TREE_TYPE (fn))))
    return;
  returned_carrier_scan scan{fn}; tree body = DECL_SAVED_TREE (fn);
  if (cp_walk_tree_without_duplicates (&body, inspect_returned_carrier, &scan)
      || !scan.seen || scan.origin.kind != origin_kind::carrier)
    return;
  stable_carrier_scan stable{fn, scan.origin.parameter, scan.origin.field};
  if (!stable.check (body)) return;
  stable_carrier_fields[DECL_UID (fn)] = scan.origin.field;
  unsigned i = 0;
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p), ++i)
    if (p == scan.origin.parameter)
      reborrow_returns[DECL_UID (fn)] = {i, scan.origin.field};
}

static bool
preserves_borrow_field (tree fn, tree field)
{
  if (!fn || DECL_HAS_CONTRACTS_P (fn)) return false;
  auto proof = stable_carrier_fields.find (DECL_UID (fn));
  return proof != stable_carrier_fields.end () && proof->second == field;
}

static tree
checked_reborrow_parent (tree expr)
{
  for (unsigned depth = 0; expr && depth < 24; ++depth)
    {
      expr = strip (expr);
      if (TREE_CODE (expr) == TARGET_EXPR) { expr = TARGET_EXPR_INITIAL (expr); continue; }
      if (TREE_CODE (expr) == INIT_EXPR || TREE_CODE (expr) == COMPOUND_EXPR)
        { expr = result_expression (expr); continue; }
      tree fn = call_p (expr) ? callee (expr) : NULL_TREE;
      if (!fn) return NULL_TREE;
      auto contract = reborrow_returns.find (DECL_UID (fn));
      if (contract == reborrow_returns.end ()) return NULL_TREE;
      tree parent = strip (arg (expr, contract->second.argument));
      tree selected;
      if (!local_storage (parent) || TYPE_REF_P (TREE_TYPE (parent)) || TYPE_PTR_P (TREE_TYPE (parent))
          || !carrier_shape (value_type (parent), selected) || selected != contract->second.field)
        return NULL_TREE;
      return parent;
    }
  return NULL_TREE;
}

static bool
reborrow_transparent_call (tree call)
{
  tree fn = callee (call);
  if (!fn) return false;
  if (scalar_query (fn) || is_move_cast (call)) return true;
  if (!in_system_header_at (DECL_SOURCE_LOCATION (fn))) return false;
  if (sequence_method (fn) && preserves_size (fn)) return true;
  tree type = object_type (fn);
  if (!type || DECL_CONSTRUCTOR_P (fn) || DECL_ASSIGNMENT_OPERATOR_P (fn) || !nullable (type))
    return false;
  return DECL_CONV_FN_P (fn) || DECL_OVERLOADED_OPERATOR_IS (fn, INDIRECT_REF)
         || DECL_OVERLOADED_OPERATOR_IS (fn, COMPONENT_REF)
         || one_of (name_of (fn), {"has_value", "value", "error"});
}
