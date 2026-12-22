/* SPDX-License-Identifier: GPL-3.0-or-later
   Effects on owners passed by reference, including mutable references
   held inside a const object. Included inside namespace cx_check. */

// Only these SDK objects participate in this invalidation rule. Merely
// passing an element by reference does not resize its enclosing sequence.
static bool
effect_owner (tree type)
{
  return class_in_std (type)
         && one_of (type_name (type), {"optional", "expected", "unique_ptr", "shared_ptr",
                                       "vector", "deque", "basic_string", "list", "forward_list",
                                       "map", "multimap", "set", "multiset", "unordered_set",
                                       "unordered_multiset", "unordered_map", "unordered_multimap"});
}

static bool
mutable_owner_reference (tree type)
{
  return type && TYPE_REF_P (type) && !CP_TYPE_CONST_P (TREE_TYPE (type))
         && effect_owner (TREE_TYPE (type));
}

static bool
carries_mutable_owner (tree type)
{
  if (!type || !CLASS_TYPE_P (type))
    return false;
  if (class_in_std (type))
    {
      if (strcmp (type_name (type), "reference_wrapper"))
        return false;
      tree args = specialization_args (type);
      tree item = args ? TREE_VEC_ELT (args, 0) : NULL_TREE;
      return item && TYPE_P (item) && !CP_TYPE_CONST_P (item) && effect_owner (item);
    }
  tree decl = TYPE_NAME (TYPE_MAIN_VARIANT (type));
  if (!decl || !DECL_P (decl) || !project (DECL_SOURCE_LOCATION (decl))
      || cpp2_wrapper (type) != wrapper::ordinary)
    return false;
  for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
    if (TREE_CODE (f) == FIELD_DECL && !DECL_ARTIFICIAL (f)
        && mutable_owner_reference (TREE_TYPE (f)))
      return true;
  return false;
}

// A separate, deliberately small no-memory expression language. These
// summaries preserve dynamic extents only for this exact checked body;
// constexpr, a function name, or a scalar signature alone proves nothing.
static set<unsigned> scalar_queries;

// Fixed enums can hold every value of their underlying type, including
// unnamed values. Never substitute the enumerator min/max range for that
// full domain, and never infer the domain of an unfixed enum.
static tree
query_scalar_type (tree type)
{
  if (!type || type == error_mark_node || TYPE_VOLATILE (type))
    return NULL_TREE;
  if (TREE_CODE (type) == ENUMERAL_TYPE)
    {
      type = TYPE_MAIN_VARIANT (type);
      if (!ENUM_FIXED_UNDERLYING_TYPE_P (type))
        return NULL_TREE;
      type = ENUM_UNDERLYING_TYPE (type);
    }
  return integer_width (type) ? type : NULL_TREE;
}

// Preserve the proven range through a chain of promotions. For example,
// unsigned char -> int -> unsigned int retains 0..255, even though the
// whole int type also has negative values. Other expressions keep their
// full typed domain and still need the independent structural body proof.
static bool
query_value_range (tree expr, interval &value, unsigned depth = 0)
{
  if (!expr || depth >= 16)
    return false;
  tree type = query_scalar_type (TREE_TYPE (expr));
  if (!type)
    return false;
  interval domain = limits (type);
  bound constant;
  if (literal (expr, constant))
    {
      value = {constant, constant};
      return value.inside (domain);
    }
  switch (TREE_CODE (expr))
    {
    case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
    case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
      return query_value_range (TREE_OPERAND (expr, 0), value, depth + 1)
             && value.inside (domain);
    default:
      value = domain;
      return true;
    }
}

struct scalar_query_check {
  tree function;
  unsigned budget = 64;
  bool returned = false;

  bool inspect (tree t)
  {
    if (!t || !budget)
      return false;
    --budget;
    switch (TREE_CODE (t))
      {
      case STATEMENT_LIST:
        for (tree_stmt_iterator it = tsi_start (t); !tsi_end_p (it); tsi_next (&it))
          if (!inspect (tsi_stmt (it)))
            return false;
        return true;
      case BIND_EXPR:
        return !BIND_EXPR_VARS (t) && inspect (BIND_EXPR_BODY (t));
      case RETURN_EXPR:
        returned = true;
        return inspect (TREE_OPERAND (t, 0));
      case CLEANUP_POINT_EXPR: case EXPR_STMT: case MUST_NOT_THROW_EXPR:
        return inspect (TREE_OPERAND (t, 0));
      case INIT_EXPR:
        return TREE_OPERAND (t, 0) == DECL_RESULT (function)
               && query_scalar_type (TREE_TYPE (TREE_OPERAND (t, 0)))
               && inspect (TREE_OPERAND (t, 1));
      case PARM_DECL:
        return DECL_CONTEXT (t) == function && query_scalar_type (TREE_TYPE (t))
               && !TREE_THIS_VOLATILE (t) && !TYPE_VOLATILE (TREE_TYPE (t));
      case INTEGER_CST:
        return !TREE_OVERFLOW (t) && query_scalar_type (TREE_TYPE (t));
      case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
      case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
        {
          tree inner = TREE_OPERAND (t, 0);
          interval from;
          tree to = query_scalar_type (TREE_TYPE (t));
          return to && query_value_range (inner, from) && from.inside (limits (to))
                 && inspect (inner);
        }
      case BIT_NOT_EXPR: case TRUTH_NOT_EXPR:
        return query_scalar_type (TREE_TYPE (t)) && inspect (TREE_OPERAND (t, 0));
      case BIT_AND_EXPR: case BIT_IOR_EXPR: case BIT_XOR_EXPR:
      case EQ_EXPR: case NE_EXPR: case LT_EXPR: case LE_EXPR: case GT_EXPR: case GE_EXPR:
      case TRUTH_ANDIF_EXPR: case TRUTH_ORIF_EXPR:
        return query_scalar_type (TREE_TYPE (t)) && inspect (TREE_OPERAND (t, 0))
               && inspect (TREE_OPERAND (t, 1));
      default:
        // No globals, locals, references, pointers, memory operations,
        // nested calls, mutation, asm, or arithmetic with UB obligations.
        return false;
      }
  }
  // Generic fallthrough helpers do not interpret every raw C++ wrapper
  // at this pre-genericize point. In this already-inspected language, only
  // an actual unconditional statement return establishes completion.
  bool finishes (tree t, unsigned &fuel)
  {
    if (!t || !fuel)
      return false;
    --fuel;
    switch (TREE_CODE (t))
      {
      case RETURN_EXPR:
        return true;
      case BIND_EXPR:
        return !BIND_EXPR_VARS (t) && finishes (BIND_EXPR_BODY (t), fuel);
      case STATEMENT_LIST:
        for (tree_stmt_iterator it = tsi_start (t); !tsi_end_p (it); tsi_next (&it))
          if (finishes (tsi_stmt (it), fuel))
            return true;
        return false;
      case CLEANUP_POINT_EXPR: case EXPR_STMT: case MUST_NOT_THROW_EXPR:
        return finishes (TREE_OPERAND (t, 0), fuel);
      default:
        // A conditional expression can contain a return without returning
        // on every path. Never search inside arbitrary expressions here.
        return false;
      }
  }
};

static bool
scalar_query (tree fn)
{
  return fn && scalar_queries.count (DECL_UID (fn));
}

// Run only while finish_function still has the complete pre-genericize
// definition, before constant-use folding and NRVO. Header origin grants
// nothing: system and project definitions satisfy the same body proof.
static void
record_scalar_query (tree fn)
{
  if (!flag_cxc_portable || !fn || !DECL_SAVED_TREE (fn)
      || DECL_ARTIFICIAL (fn) || fndecl_built_in_p (fn) || DECL_VIRTUAL_P (fn)
      || DECL_IOBJ_MEMBER_FUNCTION_P (fn) || stdarg_p (TREE_TYPE (fn))
      || TREE_THIS_VOLATILE (fn) || DECL_HAS_CONTRACTS_P (fn)
      || !query_scalar_type (TREE_TYPE (TREE_TYPE (fn)))
      || lookup_attribute ("no_sanitize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("optimize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("naked", DECL_ATTRIBUTES (fn)))
    return;
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p))
    if (!query_scalar_type (TREE_TYPE (p)) || TREE_THIS_VOLATILE (p))
      return;
  scalar_query_check query{fn};
  unsigned return_fuel = 64;
  if (query.inspect (DECL_SAVED_TREE (fn)) && query.returned
      && query.finishes (DECL_SAVED_TREE (fn), return_fuel))
    scalar_queries.insert (DECL_UID (fn));
}

// A successful proof applies only to this exact definition. GCC emits
// distinct constructor/destructor entry points for an original body.
struct checked_effect {
  set<unsigned> resets;
  int identity = -1;
  // A verified single write. With a destination, a missing source means
  // reset. An emplace or assignment from the referent proves engagement.
  int optional_output = -1;
  int optional_input = -1;
  bool engaged = false;
};
static map<unsigned, checked_effect> simple_effects;

static const checked_effect *
effect_of (tree fn)
{
  if (!fn || DECL_VIRTUAL_P (fn))
    return nullptr;
  if (DECL_CLONED_FUNCTION_P (fn))
    fn = DECL_CLONED_FUNCTION (fn);
  if (!fn)
    return nullptr;
  auto found = simple_effects.find (DECL_UID (fn));
  return found == simple_effects.end () ? nullptr : &found->second;
}

static bool
observer (tree fn)
{
  const auto *effects = effect_of (fn);
  return effects && effects->resets.empty () && effects->optional_output < 0;
}

// Recognize a small expression language that cannot replace the designated
// owner or change its discriminant. Calls outside this set stay opaque.
// In particular, a const member may still mutate a reference member.
struct effect_check {
  unsigned budget = 128;
  checked_effect result;
  tree returned = NULL_TREE;

  bool reset_field (tree call, tree type)
  {
    // A scalar payload has no destructor capable of a second side effect.
    if (strcmp (type_name (type), "optional") || strcmp (name_of (callee (call)), "reset"))
      return false;
    tree args = specialization_args (type);
    tree item = args ? TREE_VEC_ELT (args, 0) : NULL_TREE;
    tree field = strip (arg (call, 0));
    if (!item || !TYPE_P (item) || !SCALAR_TYPE_P (item)
        || !field || TREE_CODE (field) != COMPONENT_REF || TREE_OPERAND (field, 2)
        || !mutable_owner_reference (TREE_TYPE (field)))
      return false;
    tree root = strip (TREE_OPERAND (field, 0));
    if (!storage (root) || DECL_NAME (root) != this_identifier)
      return false;
    result.resets.insert (DECL_UID (TREE_OPERAND (field, 1)));
    return true;
  }

  bool inspect (tree t)
  {
    if (!t)
      return true;
    if (!budget)
      return false;
    --budget;
    switch (TREE_CODE (t))
      {
      case STATEMENT_LIST:
        for (tree_stmt_iterator it = tsi_start (t); !tsi_end_p (it); tsi_next (&it))
          if (!inspect (tsi_stmt (it)))
            return false;
        return true;
      case BIND_EXPR:
        return !BIND_EXPR_VARS (t) && inspect (BIND_EXPR_BODY (t));
      case CLEANUP_STMT:
        {
          // GCC's final clobber of *this in a destructor has no call.
          tree x = CLEANUP_EXPR (t);
          return !CLEANUP_DECL (t) && x && TREE_CODE (x) == MODIFY_EXPR
                 && TREE_CLOBBER_P (TREE_OPERAND (x, 1)) && inspect (CLEANUP_BODY (t));
        }
      case RETURN_EXPR: case EXPR_STMT: case CLEANUP_POINT_EXPR:
      case MUST_NOT_THROW_EXPR: case VIEW_CONVERT_EXPR: case CONVERT_EXPR:
      case NON_LVALUE_EXPR: case NOP_EXPR: case PAREN_EXPR: case TRUTH_NOT_EXPR:
      case ADDR_EXPR: case INDIRECT_REF:
        return inspect (TREE_OPERAND (t, 0));
      case PARM_DECL: case INTEGER_CST: case VOID_CST:
        return true;
      case COMPONENT_REF:
        return !TREE_OPERAND (t, 2) && inspect (TREE_OPERAND (t, 0));
      case INIT_EXPR:
        {
          tree dst = TREE_OPERAND (t, 0);
          // A scalar result or binding a reference member performs no
          // mutation of its source. Do not infer this for assignment.
          bool output = TREE_CODE (dst) == RESULT_DECL && SCALAR_TYPE_P (TREE_TYPE (dst));
          if (TREE_CODE (dst) == RESULT_DECL && TYPE_REF_P (TREE_TYPE (dst)))
            {
              tree p = strip (TREE_OPERAND (t, 1));
              if (!p || TREE_CODE (p) != PARM_DECL || !TYPE_REF_P (TREE_TYPE (p))
                  || !same_type_ignoring_top_level_qualifiers_p (
                      value_type (p), non_reference (TREE_TYPE (dst)))
                  || (returned && p != returned))
                return false;
              returned = p;
              output = true;
            }
          bool binding = TREE_CODE (dst) == COMPONENT_REF
                         && mutable_owner_reference (TREE_TYPE (dst))
                         && inspect (dst);
          return (output || binding) && inspect (TREE_OPERAND (t, 1));
        }
      case CALL_EXPR:
        {
          tree fn = callee (t);
          if (!std_object (fn) || arg_count (t) != 1
              || !in_system_header_at (DECL_SOURCE_LOCATION (fn)))
            return false;
          tree type = object_type (fn);
          if (!DECL_CONST_MEMFUNC_P (fn))
            return reset_field (t, type);
          const char *name = name_of (fn);
          bool query = (nullable (type)
                        && (!strcmp (name, "has_value")
                            || (DECL_CONV_FN_P (fn) && TREE_TYPE (t) == boolean_type_node)))
                       || (sequence_method (fn) && one_of (name, {"size", "empty"}))
                       || (!strcmp (type_name (type), "reference_wrapper")
                           && !strcmp (name, "get"));
          return query && inspect (arg (t, 0));
        }
      default:
        return false;
      }
  }
};

// Lambda closure type declarations do not execute an initializer.
// Keep variables and unrelated class declarations outside this subset.
static bool
setter_type_decl (tree decl)
{
  return decl && TREE_CODE (decl) == TYPE_DECL && LAMBDA_TYPE_P (TREE_TYPE (decl));
}

static tree
setter_statement (tree expr, bool returns_reference, bool &returned)
{
  for (unsigned depth = 0; expr && depth < 64; ++depth)
    {
      if (TREE_CODE (expr) == STATEMENT_LIST)
        {
          tree only = NULL_TREE;
          bool tail = false;
          for (tree_stmt_iterator it = tsi_start (expr); !tsi_end_p (it); tsi_next (&it))
            {
              tree item = tsi_stmt (it);
              if (TREE_CODE (item) == DECL_EXPR && setter_type_decl (DECL_EXPR_DECL (item)))
                continue;
              if (!only)
                only = item;
              else
                {
                  tree last = strip (item);
                  tree fn = call_p (last) ? callee (last) : NULL_TREE;
                  bool finish = returns_reference
                    ? fn && fndecl_built_in_p (fn, BUILT_IN_UNREACHABLE_TRAP)
                    : TREE_CODE (item) == RETURN_EXPR && !TREE_OPERAND (item, 0);
                  if (tail || !finish)
                    return NULL_TREE;
                  tail = true;
                }
            }
          expr = only;
        }
      else if (TREE_CODE (expr) == BIND_EXPR)
        {
          for (tree decl = BIND_EXPR_VARS (expr); decl; decl = DECL_CHAIN (decl))
            if (!setter_type_decl (decl))
              return NULL_TREE;
          expr = BIND_EXPR_BODY (expr);
        }
      else if (TREE_CODE (expr) == IF_STMT && IF_STMT_CONSTEXPR_P (expr)
               && IF_COND (expr) && TREE_CODE (IF_COND (expr)) == INTEGER_CST)
        expr = integer_zerop (IF_COND (expr)) ? ELSE_CLAUSE (expr) : THEN_CLAUSE (expr);
      else if (TREE_CODE (expr) == RETURN_EXPR)
        {
          returned = true;
          expr = TREE_OPERAND (expr, 0);
          if (expr && (TREE_CODE (expr) == INIT_EXPR || TREE_CODE (expr) == MODIFY_EXPR)
              && TREE_CODE (TREE_OPERAND (expr, 0)) == RESULT_DECL)
            expr = TREE_OPERAND (expr, 1);
        }
      else if (TREE_CODE (expr) == EXPR_STMT || TREE_CODE (expr) == CLEANUP_POINT_EXPR
               || TREE_CODE (expr) == MUST_NOT_THROW_EXPR || TREE_CODE (expr) == CONVERT_EXPR
               || TREE_CODE (expr) == NOP_EXPR || TREE_CODE (expr) == VIEW_CONVERT_EXPR
               || TREE_CODE (expr) == PAREN_EXPR || TREE_CODE (expr) == NON_LVALUE_EXPR)
        expr = TREE_OPERAND (expr, 0);
      else
        return expr;
    }
  return NULL_TREE;
}

// A literal, empty closure has no capture initialization or destructor call.
// In particular, a factory returning that same closure type is not accepted.
static bool
setter_argument (tree value)
{
  value = strip (value);
  if (!value)
    return false;
  if (TREE_CODE (value) == PARM_DECL || CONSTANT_CLASS_P (value))
    return true;
  if (TREE_CODE (value) != TARGET_EXPR)
    return false;
  tree type = TREE_TYPE (value), init = TARGET_EXPR_INITIAL (value);
  return type && LAMBDA_TYPE_P (type) && !TYPE_HAS_NONTRIVIAL_DESTRUCTOR (type)
         && !LAMBDA_EXPR_CAPTURE_LIST (CLASSTYPE_LAMBDA_EXPR (type))
         && init && TREE_CODE (init) == CONSTRUCTOR && CONSTRUCTOR_NELTS (init) == 0;
}

// Infer one unconditional optional-reference write. Forwarding a previously
// checked write composes parameter identities; every other argument must be
// a parameter, constant, or literal empty closure. Runtime locals, extra
// writes, effectful factories and unresolved control flow remain opaque.
static bool
optional_setter (tree fn, checked_effect &effect)
{
  tree result_type = TREE_TYPE (TREE_TYPE (fn));
  bool returns_reference = TYPE_REF_P (result_type), returned = false;
  if ((!VOID_TYPE_P (result_type) && !returns_reference) || DECL_CONSTRUCTOR_P (fn)
      || DECL_DESTRUCTOR_P (fn))
    return false;
  tree expr = setter_statement (DECL_SAVED_TREE (fn), returns_reference, returned);
  if (!expr)
    return false;
  tree dest = NULL_TREE, source = NULL_TREE;
  bool present = false;
  if (TREE_CODE (expr) == CALL_EXPR)
    {
      tree target = callee (expr);
      if (!target)
        return false;
      if (!std_object (target) || !reference_optional (object_type (target))
          || !in_system_header_at (DECL_SOURCE_LOCATION (target)))
        {
          const auto *summary = effect_of (target);
          int count = arg_count (expr);
          if (!summary || !summary->resets.empty () || summary->optional_output < 0
              || summary->optional_output >= count || summary->optional_input >= count)
            return false;
          for (int i = 0; i < count; ++i)
            if (i != summary->optional_output && i != summary->optional_input
                && !setter_argument (arg (expr, i)))
              return false;
          dest = forwarding_source (arg (expr, summary->optional_output));
          source = summary->optional_input < 0 ? NULL_TREE
                   : forwarding_source (arg (expr, summary->optional_input));
          present = summary->engaged;
        }
      else
        {
          dest = forwarding_source (arg (expr, 0));
          if (arg_count (expr) == 2 && !strcmp (name_of (target), "emplace"))
            {
              source = forwarding_source (arg (expr, 1));
              present = true;
            }
          else if (arg_count (expr) == 2 && DECL_ASSIGNMENT_OPERATOR_P (target))
            {
              tree input = strip (arg (expr, 1));
              // A by-value nullopt_t can be lowered to (nullopt, empty).
              // A call in the left operand can write a second output.
              if (input && TREE_CODE (input) == COMPOUND_EXPR && !TREE_SIDE_EFFECTS (input)
                  && TREE_CODE (TREE_OPERAND (input, 1)) == EMPTY_CLASS_EXPR)
                input = strip (TREE_OPERAND (input, 0));
              tree input_type = value_type (input);
              if (!class_in_std (input_type) || strcmp (type_name (input_type), "nullopt_t")
                  || (TREE_CODE (input) != EMPTY_CLASS_EXPR
                      && (!VAR_P (input) || !decl_in_std_namespace_p (input)
                          || strcmp (name_of (input), "nullopt"))))
                return false;
            }
          else if (arg_count (expr) != 1 || strcmp (name_of (target), "reset"))
            return false;
        }
    }
  else if (TREE_CODE (expr) == MODIFY_EXPR)
    {
      dest = strip (TREE_OPERAND (expr, 0));
      source = strip (TREE_OPERAND (expr, 1));
      if (source && TREE_CODE (source) == TARGET_EXPR)
        {
          tree init = TARGET_EXPR_INITIAL (source);
          tree ctor = call_p (init) ? callee (init) : NULL_TREE;
          if (!ctor || !DECL_CONSTRUCTOR_P (ctor) || arg_count (init) != 2
              || !in_system_header_at (DECL_SOURCE_LOCATION (ctor))
              || !reference_optional (DECL_CONTEXT (ctor)))
            return false;
          source = strip (arg (init, 1));
          present = true;
        }
      if (!source)
        return false;
    }
  else
    return false;
  dest = forwarding_source (dest);
  source = forwarding_source (source);
  tree item = reference_optional (value_type (dest));
  if (returns_reference
      && (!item || !returned || !present || !source
          || !same_type_ignoring_top_level_qualifiers_p (non_reference (result_type), item)))
    return false;
  if (!item || TREE_CODE (dest) != PARM_DECL || !mutable_owner_reference (TREE_TYPE (dest)))
    return false;
  if (source && (TREE_CODE (source) != PARM_DECL || !TYPE_REF_P (TREE_TYPE (source))
                 || !same_type_ignoring_top_level_qualifiers_p (
                      value_type (source), present ? item : value_type (dest))))
    return false;
  int index = 0;
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p), ++index)
    {
      if (p == dest)
        effect.optional_output = index;
      if (p == source)
        effect.optional_input = index;
    }
  effect.engaged = present;
  return effect.optional_output >= 0 && (!source || effect.optional_input >= 0);
}

static void
record_effect (tree fn)
{
  if (DECL_VIRTUAL_P (fn) || !DECL_SAVED_TREE (fn))
    return;
  // Destruction of an object passed by value can itself change the owner.
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p))
    if (TREE_TYPE (p) && CLASS_TYPE_P (TREE_TYPE (p))
        && TYPE_HAS_NONTRIVIAL_DESTRUCTOR (TREE_TYPE (p)))
      return;
  effect_check check;
  if (!check.inspect (DECL_SAVED_TREE (fn)))
    {
      checked_effect setter;
      if (optional_setter (fn, setter))
        simple_effects.emplace (DECL_UID (fn), std::move (setter));
      return;
    }
  if (check.returned)
    {
      int index = 0;
      for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p), ++index)
        if (p == check.returned)
          check.result.identity = index;
    }
  simple_effects.emplace (DECL_UID (fn), std::move (check.result));
}

// Resolve an lvalue through typed return origins and conditional operands.
// Never choose the first argument of an arbitrary call as its sole owner.
static void
collect_effect (tree a, location_t loc, live_set &writes)
{
  provenance origins;
  origins.collect (a);
  if (origins.exhausted)
    reject (loc, 2011, "unable to resolve the owner changed by a call");
  writes.insert (origins.values.begin (), origins.values.end ());
}

// A checked reset of one reference member can preserve a sibling's facts.
// Fall back to every borrowed input for an opaque body or constructor.
void
graph::receiver_effect (tree target, tree object, location_t loc, live_set &writes)
{
  const auto *effect = effect_of (target);
  auto held = held_fields.find (strip (object));
  if (effect && !effect->resets.empty () && held != held_fields.end ())
    {
      bool complete = true;
      for (unsigned uid : effect->resets)
        {
          auto found = held->second.find (uid);
          if (found == held->second.end () || found->second.empty ())
            {
              complete = false;
              break;
            }
          writes.insert (found->second.begin (), found->second.end ());
        }
      if (complete)
        return;
    }
  collect_effect (object, loc, writes);
}

// Distinguish fields, integer indices and nested payloads. A borrowed-return
// contract describes possible sources, not exact identity. Only a checked
// reference forwarding body may identify an argument as the tested object.
HOST_WIDE_INT
graph::tested_slot (tree x, tree &root)
{
  enum { field, index, variable, conversion, first, last, payload, error };
  vector<pair<unsigned, HOST_WIDE_INT> > path;
  bool dynamic = false, plain_field = false;
  for (unsigned depth = 0; x && depth < 32; ++depth)
    {
      x = strip (x);
      if (!x)
        break;
      if (storage (x))
        {
          root = wrapper_slot (x);
          if (path.empty ())
            return nullable (value_type (x)) ? direct_slot : unknown_slot;
          auto key = slots_tested.emplace (path, 2 * slots_tested.size () + dynamic);
          dynamic_tests |= dynamic;
          if (plain_field && path.size () == 1)
            independent_fields.insert (key.first->second);
          return key.first->second;
        }
      if (TREE_CODE (x) == COMPONENT_REF)
        {
          tree member = TREE_OPERAND (x, 1);
          if (!member || TREE_CODE (member) != FIELD_DECL || TREE_OPERAND (x, 2))
            break;
          tree container = DECL_CONTEXT (member);
          plain_field = !TYPE_REF_P (TREE_TYPE (member)) && !DECL_ARTIFICIAL (member)
                        && container && TREE_CODE (container) == RECORD_TYPE;
          path.push_back ({field, DECL_UID (member)});
          x = TREE_OPERAND (x, 0);
          continue;
        }
      tree subscript = NULL_TREE;
      if (TREE_CODE (x) == ARRAY_REF)
        {
          subscript = TREE_OPERAND (x, 1);
          x = TREE_OPERAND (x, 0);
        }
      else if (call_p (x))
        {
          tree fn = callee (x);
          if (!fn)
            break;
          const auto *summary = effect_of (fn);
          if (summary && summary->identity >= 0)
            {
              x = arg (x, summary->identity);
              continue;
            }
          if (is_move_cast (x))
            {
              x = arg (x, 0);
              continue;
            }
          if (sequence_method (fn))
            {
              if (DECL_OVERLOADED_OPERATOR_IS (fn, ARRAY_REF) || !strcmp (name_of (fn), "at"))
                subscript = arg (x, 1);
              else if (one_of (name_of (fn), {"front", "back"}))
                path.push_back ({!strcmp (name_of (fn), "front") ? first : last, 0});
              else
                break;
            }
          else if (nullable (object_type (fn))
                   && (DECL_OVERLOADED_OPERATOR_IS (fn, INDIRECT_REF)
                       || DECL_OVERLOADED_OPERATOR_IS (fn, COMPONENT_REF)
                       || one_of (name_of (fn), {"value", "error"})))
            path.push_back ({!strcmp (name_of (fn), "error") ? error : payload, 0});
          else
            break;
          x = arg (x, 0);
        }
      else
        break;
      if (subscript)
        {
          // Preserve the conversion chain. A narrowing cast of i does
          // not select the same element as i in general.
          for (unsigned steps = 0; steps < 12
               && (TREE_CODE (subscript) == NOP_EXPR || TREE_CODE (subscript) == CONVERT_EXPR
                   || TREE_CODE (subscript) == VIEW_CONVERT_EXPR
                   || TREE_CODE (subscript) == NON_LVALUE_EXPR); ++steps)
            {
              path.push_back ({conversion, TYPE_UID (TREE_TYPE (subscript))});
              subscript = TREE_OPERAND (subscript, 0);
            }
          if (TREE_CODE (subscript) == INTEGER_CST && tree_fits_shwi_p (subscript))
            path.push_back ({index, tree_to_shwi (subscript)});
          else if (storage (subscript) && INTEGRAL_TYPE_P (value_type (subscript))
                   && !TYPE_VOLATILE (value_type (subscript)))
            {
              path.push_back ({variable, DECL_UID (subscript)});
              dynamic = true;
            }
          else
            break;
        }
    }
  return unknown_slot;
}
