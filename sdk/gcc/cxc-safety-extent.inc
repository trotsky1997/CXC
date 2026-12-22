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

static tree
sequence_object (tree call)
{
  tree receiver = strip (arg (call, 0));
  if (!storage (receiver) || !CLASS_TYPE_P (value_type (receiver)))
    return NULL_TREE;
  // A member or an accessor result cannot be identified by the declaration
  // of an enclosing object. Require an exact receiver for dynamic facts.
  tree f = callee (call);
  if (!same_type_ignoring_top_level_qualifiers_p (value_type (receiver), object_type (f)))
    return NULL_TREE;
  return receiver;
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
      index = guard_var (TREE_OPERAND (amount, 1));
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
      index = remaining ? guard_var (TREE_OPERAND (amount, 1)) : NULL_TREE;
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
  if (tree variable = guard_var (limit))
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
