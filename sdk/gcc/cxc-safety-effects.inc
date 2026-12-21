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

// A successful proof applies only to this exact definition. GCC emits
// distinct constructor/destructor entry points for an original body.
struct checked_effect {
  set<unsigned> resets;
  int identity = -1;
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
  return effects && effects->resets.empty ();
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
    return;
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
