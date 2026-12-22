/* SPDX-License-Identifier: GPL-3.0-or-later
   Size predicates and bounds for the selected standard operations. */
namespace cx_check {

static bool
sequence_method (tree f)
{
  return std_object (f) && one_of (type_name (object_type (f)),
         {"vector", "array", "span", "basic_string", "basic_string_view", "deque"});
}

static bool
element_access (tree f)
{
  return DECL_OVERLOADED_OPERATOR_IS (f, ARRAY_REF)
         || one_of (name_of (f), {"front", "back", "pop_front", "pop_back"});
}

static bool
preserves_size (tree f)
{
  return sequence_method (f)
         && (DECL_OVERLOADED_OPERATOR_IS (f, ARRAY_REF)
             || one_of (name_of (f), {"front", "back", "size", "empty", "at"}));
}

// Intern an exact direct member path inside one function. The owner
// declaration and FIELD_DECL are both part of identity; two different
// objects or two different fields never borrow one another's bounds.
using member_receivers = map<pair<tree, tree>, tree>;
static map<unsigned, member_receivers> sequence_members;

static tree
direct_member (tree receiver)
{
  if (TREE_CODE (receiver) != COMPONENT_REF || TREE_OPERAND (receiver, 2)
      || TREE_THIS_VOLATILE (receiver) || TYPE_VOLATILE (TREE_TYPE (receiver))
      || !current_function_decl)
    return NULL_TREE;
  tree field = TREE_OPERAND (receiver, 1);
  tree owner = strip (TREE_OPERAND (receiver, 0));
  if (!field || TREE_CODE (field) != FIELD_DECL || DECL_BIT_FIELD (field)
      || TYPE_REF_P (TREE_TYPE (field)) || !storage (owner)
      || TREE_THIS_VOLATILE (owner) || TYPE_VOLATILE (TREE_TYPE (owner))
      || (VAR_P (owner) && (TREE_STATIC (owner) || DECL_EXTERNAL (owner))))
    return NULL_TREE;
  tree owner_type = value_type (owner);
  if (TYPE_PTR_P (owner_type))
    {
      // Unlike an arbitrary local pointer, this cannot be reseated
      // through a second pointer/reference declaration.
      if (TREE_CODE (owner) != PARM_DECL || DECL_NAME (owner) != this_identifier)
        return NULL_TREE;
      owner_type = TREE_TYPE (owner_type);
    }
  if (!CLASS_TYPE_P (owner_type) || TREE_CODE (owner_type) == UNION_TYPE
      || !same_type_ignoring_top_level_qualifiers_p (owner_type, DECL_CONTEXT (field)))
    return NULL_TREE;
  // A base class can occur more than once in a complete object. This
  // increment admits direct fields only, retaining all base-path identity
  // questions as unsupported instead of collapsing them to the owner.
  auto &members = sequence_members[DECL_UID (current_function_decl)];
  auto inserted = members.emplace (std::make_pair (owner, field), receiver);
  return inserted.first->second;
}

static tree
sequence_object (tree call)
{
  tree receiver = strip (arg (call, 0));
  tree f = callee (call);
  tree type = value_type (receiver);
  if (!type || !CLASS_TYPE_P (type)
      || !same_type_ignoring_top_level_qualifiers_p (type, object_type (f)))
    return NULL_TREE;
  return storage (receiver) ? receiver : direct_member (receiver);
}

// Addressable is also set for the implicit move of a returned aggregate.
// That flag alone does not establish an escaping alias. Accept such a local
// only after a bounded whole-body use check; no alias contract is guessed.
static map<unsigned, map<tree, bool>> index_owner_safety;

static bool
direct_value_return (tree statement, tree owner)
{
  tree value = TREE_OPERAND (statement, 0);
  tree result = DECL_RESULT (current_function_decl);
  if (!value || TREE_CODE (value) != INIT_EXPR || TREE_OPERAND (value, 0) != result
      || TYPE_REF_P (TREE_TYPE (result))
      || !same_type_ignoring_top_level_qualifiers_p (TREE_TYPE (result), TREE_TYPE (owner))
      || TYPE_HAS_NONTRIVIAL_DESTRUCTOR (TREE_TYPE (owner)))
    return false;
  value = TREE_OPERAND (value, 1);
  if (TREE_CODE (value) == TARGET_EXPR)
    {
      if (TARGET_EXPR_CLEANUP (value))
        return false;
      value = TARGET_EXPR_INITIAL (value);
    }
  // Only compiler value/reference-category wrappers may surround the
  // same local. A call, comma, factory, constructor or other owner fails.
  return strip (value) == owner;
}

struct index_owner_scan {
  tree owner;
  unsigned budget = 4096;
};

static tree
inspect_index_owner (tree *input, int *walk, void *data)
{
  tree node = *input;
  auto &scan = *static_cast<index_owner_scan *> (data);
  if (!node)
    return NULL_TREE;
  if (!scan.budget-- || node == error_mark_node)
    return node;
  if (TREE_CODE (node) == RETURN_EXPR && direct_value_return (node, scan.owner))
    {
      *walk = 0;
      return NULL_TREE;
    }
  if (TREE_CODE (node) == LAMBDA_EXPR || TREE_CODE (node) == ASM_EXPR)
    return node;
  if (node == scan.owner
      || (EXPR_P (node) && TREE_TYPE (node)
          && (TYPE_PTR_P (TREE_TYPE (node)) || TYPE_REF_P (TREE_TYPE (node)))
          && subject (node) == scan.owner))
    return node;
  if (TYPE_P (node) || DECL_P (node))
    {
      *walk = 0;
      return NULL_TREE;
    }
  if (TREE_CODE (node) == COMPONENT_REF && !TREE_OPERAND (node, 2)
      && strip (TREE_OPERAND (node, 0)) == scan.owner)
    {
      // The parent must consume this field by value. Pointer/reference
      // propagation is rejected above before it can hide a field access.
      *walk = 0;
      return NULL_TREE;
    }
  if (TREE_CODE (node) == BIND_EXPR)
    {
      *walk = 0;
      for (tree local = BIND_EXPR_VARS (node); local; local = DECL_CHAIN (local))
        if (VAR_P (local) && DECL_INITIAL (local))
          {
            tree init = DECL_INITIAL (local);
            if (tree failure = cp_walk_tree_without_duplicates (&init, inspect_index_owner, data))
              return failure;
          }
      tree body = BIND_EXPR_BODY (node);
      return cp_walk_tree_without_duplicates (&body, inspect_index_owner, data);
    }
  if (TREE_CODE (node) == DECL_EXPR)
    {
      *walk = 0;
      tree local = DECL_EXPR_DECL (node);
      if (VAR_P (local) && DECL_INITIAL (local))
        {
          tree init = DECL_INITIAL (local);
          return cp_walk_tree_without_duplicates (&init, inspect_index_owner, data);
        }
    }
  return NULL_TREE;
}

static bool
unescaped_index_owner (tree owner)
{
  if (!TREE_ADDRESSABLE (owner))
    return true;
  auto &checked = index_owner_safety[DECL_UID (current_function_decl)];
  auto old = checked.find (owner);
  if (old != checked.end ())
    return old->second;
  index_owner_scan scan{owner};
  tree body = DECL_SAVED_TREE (current_function_decl);
  bool safe = body && !cp_walk_tree_without_duplicates (&body, inspect_index_owner, &scan);
  checked[owner] = safe;
  return safe;
}

// A direct integer field can name an index only for a local value owner
// with no escaping alias. Pointer, reference, this and escaped owner roots
// stay unsupported; no integer interval or class invariant is inferred here.
static tree
extent_index (tree expr)
{
  if (tree variable = guard_var (expr))
    return variable;
  for (unsigned depth = 0; expr && depth < 16; ++depth)
    {
      if (TREE_CODE (expr) == COMPONENT_REF)
        {
          tree owner = strip (TREE_OPERAND (expr, 0));
          if (!integer_width (TREE_TYPE (expr)) || TYPE_VOLATILE (TREE_TYPE (expr))
              || !local_storage (owner) || TYPE_REF_P (TREE_TYPE (owner))
              || !unescaped_index_owner (owner))
            return NULL_TREE;
          return direct_member (expr);
        }
      switch (TREE_CODE (expr))
        {
        case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
        case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
          {
            tree inner = TREE_OPERAND (expr, 0);
            if (!integer_width (TREE_TYPE (expr)) || !integer_width (TREE_TYPE (inner))
                || !limits (TREE_TYPE (inner)).inside (limits (TREE_TYPE (expr))))
              return NULL_TREE;
            expr = inner;
            break;
          }
        default:
          return NULL_TREE;
        }
    }
  return NULL_TREE;
}

static bound
fixed_extent (tree type)
{
  if (!one_of (type_name (type), {"array", "span"}))
    return -1;
  tree args = specialization_args (type);
  bound n;
  if (!args || TREE_VEC_LENGTH (args) != 2)
    return -1;
  tree size = TREE_VEC_ELT (args, 1);
  if (!literal (size, n) || !integer_width (TREE_TYPE (size)) || n < 0
      || (!strcmp (type_name (type), "span") && n == limits (TREE_TYPE (size)).high))
    return -1;
  return n;
}

static tree
size_receiver (tree x, const char *name)
{
  for (int i = 0; x && i < 12; ++i)
    {
      if (call_p (x))
        {
          tree f = callee (x);
          if (sequence_method (f) && !strcmp (name_of (f), name))
            return sequence_object (x);
          return NULL_TREE;
        }
      switch (TREE_CODE (x))
        {
        case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
        case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
          {
            tree inner = TREE_OPERAND (x, 0);
            if (!integer_width (TREE_TYPE (x)) || !integer_width (TREE_TYPE (inner))
                || !limits (TREE_TYPE (inner)).inside (limits (TREE_TYPE (x))))
              return NULL_TREE;
            x = inner;
            break;
          }
        default:
          return NULL_TREE;
        }
    }
  return NULL_TREE;
}

// Prove a common upper bound of an exact side-effect-free choice of
// standard size queries. Do not infer a minimum from a function name,
// arbitrary predicate, third receiver, narrowing cast or effectful arm.
static bool
capture_size (tree expr, size_capture &capture)
{
  if (tree receiver = size_receiver (expr, "size"))
    {
      capture = {{receiver}, true};
      return true;
    }
  for (unsigned depth = 0; expr && depth < 16; ++depth)
    {
      switch (TREE_CODE (expr))
        {
        case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
        case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
          {
            tree inner = TREE_OPERAND (expr, 0);
            if (!integer_width (TREE_TYPE (expr)) || !integer_width (TREE_TYPE (inner))
                || !limits (TREE_TYPE (inner)).inside (limits (TREE_TYPE (expr))))
              return false;
            expr = inner;
            continue;
          }
        default:
          break;
        }
      tree first, second;
      if (TREE_CODE (expr) == MIN_EXPR)
        {
          first = size_receiver (TREE_OPERAND (expr, 0), "size");
          second = size_receiver (TREE_OPERAND (expr, 1), "size");
        }
      else if (TREE_CODE (expr) == COND_EXPR)
        {
          tree test = TREE_OPERAND (expr, 0);
          if (!test || !EXPR_P (test))
            return false;
          tree_code comparison = TREE_CODE (test);
          if (comparison != LT_EXPR && comparison != LE_EXPR
              && comparison != GT_EXPR && comparison != GE_EXPR)
            return false;
          first = size_receiver (TREE_OPERAND (test, 0), "size");
          second = size_receiver (TREE_OPERAND (test, 1), "size");
          tree yes = size_receiver (TREE_OPERAND (expr, 1), "size");
          tree no = size_receiver (TREE_OPERAND (expr, 2), "size");
          bool forward = comparison == LT_EXPR || comparison == LE_EXPR;
          if (yes != (forward ? first : second) || no != (forward ? second : first))
            return false;
        }
      else
        return false;
      if (!first || !second)
        return false;
      capture = {{first, second}, first == second};
      return true;
    }
  return false;
}

static bool
size_test (tree x, extent_fact &yes, extent_fact &no)
{
  if (!x || !EXPR_P (x))
    return false;
  if (tree v = size_receiver (x, "empty"))
    {
      no = {v, NULL_TREE, 1};
      return true;
    }
  tree_code op = TREE_CODE (x);
  if (op != LT_EXPR && op != LE_EXPR && op != GT_EXPR && op != GE_EXPR
      && op != NE_EXPR && op != EQ_EXPR)
    return false;
  tree left = TREE_OPERAND (x, 0), right = TREE_OPERAND (x, 1);
  auto source = [] (tree expr, bool &snapshot) {
    if (tree receiver = size_receiver (expr, "size"))
      return receiver;
    snapshot = true;
    return guard_var (expr);
  };
  bool snapshot = false, remaining = false;
  tree amount = left, index = NULL_TREE;
  if (TREE_CODE (amount) == MINUS_EXPR)
    {
      index = extent_index (TREE_OPERAND (amount, 1));
      amount = TREE_OPERAND (amount, 0);
      remaining = true;
    }
  tree v = source (amount, snapshot);
  tree limit = right;
  // Initializers may already have moved out of DECL_INITIAL by this
  // phase. Resolve potential snapshots in flow state, never by rescanning
  // an initializer. For two variables select the strict-bound orientation;
  // a variable that is not a live size snapshot contributes no fact.
  bool reverse = !remaining && snapshot
                 && (size_receiver (right, "size")
                     || (guard_var (right) && (op == LT_EXPR || op == GE_EXPR)));
  if (!v || reverse)
    {
      amount = right;
      snapshot = false;
      remaining = TREE_CODE (amount) == MINUS_EXPR;
      index = remaining ? extent_index (TREE_OPERAND (amount, 1)) : NULL_TREE;
      if (remaining)
        amount = TREE_OPERAND (amount, 0);
      v = source (amount, snapshot);
      if (!v)
        return false;
      limit = left;
      op = op == LT_EXPR ? GT_EXPR : op == LE_EXPR ? GE_EXPR :
           op == GT_EXPR ? LT_EXPR : op == GE_EXPR ? LE_EXPR : op;
    }
  if (remaining)
    {
      bound n;
      if (!index || !integer_width (TREE_TYPE (amount))
          || !TYPE_UNSIGNED (TREE_TYPE (amount))
          || !limits (TREE_TYPE (amount)).inside (limits (TREE_TYPE (index)))
          || limits (TREE_TYPE (index)).low < 0
          || !constant_bound (limit, n) || n <= 0)
        return false;
      switch (op)
        {
        case GE_EXPR: yes = {v, index, n, snapshot, true}; break;
        case GT_EXPR: yes = {v, index, n + 1, snapshot, true}; break;
        case LT_EXPR: no = {v, index, n, snapshot, true}; break;
        case LE_EXPR: no = {v, index, n + 1, snapshot, true}; break;
        default: return false;
        }
      return true;
    }
  // Require a nonnegative index domain wide enough to contain size().
  // A narrow unsigned index plus an offset may wrap even below a size
  // represented in a wider type, so it must not receive this relation.
  if (tree variable = extent_index (limit))
    {
      if (!integer_width (TREE_TYPE (amount))
          || !limits (TREE_TYPE (amount)).inside (limits (TREE_TYPE (variable)))
          || limits (TREE_TYPE (variable)).low < 0)
        return false;
      if (op == GT_EXPR)
        yes = {v, variable, 1, snapshot};
      else if (op == LE_EXPR)
        no = {v, variable, 1, snapshot};
      else
        return false;
      return true;
    }
  bound n;
  if (!constant_bound (limit, n) || n < 0)
    return false;
  switch (op)
    {
    case GT_EXPR: yes = {v, NULL_TREE, n + 1}; break;
    case GE_EXPR: yes = {v, NULL_TREE, n}; break;
    case LE_EXPR: no = {v, NULL_TREE, n + 1}; break;
    case LT_EXPR: no = {v, NULL_TREE, n}; break;
    case EQ_EXPR:
      yes = {v, NULL_TREE, n};
      if (!n)
        no = {v, NULL_TREE, 1};
      break;
    case NE_EXPR:
      no = {v, NULL_TREE, n};
      if (!n)
        yes = {v, NULL_TREE, 1};
      break;
    default: return false;
    }
  yes.snapshot = no.snapshot = snapshot;
  return true;
}

void
graph::check_element (tree call, tree f, location_t loc)
{
  tree index = DECL_OVERLOADED_OPERATOR_IS (f, ARRAY_REF) ? arg (call, 1) : NULL_TREE;
  if (!index && DECL_OVERLOADED_OPERATOR_IS (f, ARRAY_REF))
    return;
  bound fixed = fixed_extent (object_type (f));
  if (fixed >= 0)
    {
      bound n = 0;
      tree folded = index ? fold_non_dependent_expr (index, tf_none) : NULL_TREE;
      if (folded && folded != error_mark_node)
        folded = maybe_constant_value (folded);
      if (!index || literal (folded, n))
        {
          if (n < 0 || n >= fixed)
            reject (loc, 3001, "constant access is outside the static extent");
          return;
        }
      if (!fixed)
        {
          reject (loc, 3001, "access to an empty static extent");
          return;
        }
    }
  if (!flag_cxc_portable || permitted (loc, "unchecked_index"))
    return;
  unsigned site = push (action::element, NULL_TREE, loc);
  code[site].operation.part = accesses.size ();
  accesses.push_back ({sequence_object (call), index, fixed});
}

// An uninitialized std::array of scalars has the same per-element
// obligations as a built-in array. A write through operator[] constructs
// no proof for the other slots. Fetching size() reads no slot at all.
bool
graph::array_slot (tree call, tree receiver, bool write, location_t loc)
{
  if (!receiver || !aggregates.count (receiver) || !call_p (call))
    return false;
  tree target = callee (call);
  if (!sequence_method (target) || strcmp (type_name (object_type (target)), "array"))
    return false;
  const char *name = name_of (target);
  if (!write && one_of (name, {"empty", "size", "max_size"}))
    return true;
  if (!write && !strcmp (name, "fill"))
    {
      visit (arg (call, 1), loc);
      emit (action::assign, receiver, loc);
      return true;
    }
  if (element_access (target))
    check_element (call, target, loc);
  else if (strcmp (name, "at"))
    return false;
  HOST_WIDE_INT key = -1;
  if (!strcmp (name, "front"))
    key = 0;
  else if (!strcmp (name, "back"))
    key = aggregates.at (receiver) - 1;
  else
    {
      tree index = arg (call, 1);
      visit (index, loc);
      if (!const_integer (index, &key) || key < 0
          || (unsigned HOST_WIDE_INT) key >= aggregates.at (receiver))
        key = -1;
    }
  unsigned pos = push (write ? action::part_write : action::part_read, receiver, loc);
  code[pos].operation.part = key;
  return true;
}
} // namespace cx_check
