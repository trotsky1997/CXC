/* SPDX-License-Identifier: GPL-3.0-or-later
   Collect events on a typed control-flow graph while references, explicit
   moves and standard-library operations are still visible.  The same graph
   is available to -fsyntax-only. */
namespace cx_check {

enum class action {
  nop, start_uninit, read, assign, mutate, lend, consume, destroy, release,
  load, invalidate, require_value, require_error, prove_value, prove_empty,
  forget_value, abandon, part_read, part_write
};
struct event {
  action what;
  tree value;
  location_t loc;
  HOST_WIDE_INT part = -1;
};
struct loan {
  tree source;
  location_t loc;
  bool writable;
};
using live_set = set<tree>;
struct step {
  event operation;
  vector<unsigned> successors;
  vector<unsigned> predecessors;
};
struct stamp {
  unsigned code;
  location_t cause;
};
struct state {
  map<tree, stamp> invalid;
  live_set present, empty;
  map<tree, set<HOST_WIDE_INT> > initialized;
};

static bool
storage (tree v)
{
  return v && (TREE_CODE (v) == PARM_DECL || TREE_CODE (v) == VAR_DECL)
         && !DECL_ARTIFICIAL (v) && value_type (v) && DECL_NAME (v);
}

static bool
local_storage (tree v)
{
  return storage (v) && TREE_CODE (v) == VAR_DECL && !TREE_STATIC (v)
         && !DECL_EXTERNAL (v) && DECL_FUNCTION_SCOPE_P (v);
}

static bool
view_type (tree t)
{
  return t && (TYPE_REF_P (t) || one_of (type_name (t),
              {"basic_string_view", "span", "reference_wrapper", "__normal_iterator",
               "_List_iterator", "_List_const_iterator", "_Deque_iterator"}));
}

static tree
strip (tree t)
{
  while (t)
    switch (TREE_CODE (t))
      {
      case SAVE_EXPR: case NOP_EXPR: case CONVERT_EXPR: case VIEW_CONVERT_EXPR:
      case NON_LVALUE_EXPR: case PAREN_EXPR: case CLEANUP_POINT_EXPR:
      case ADDR_EXPR: case INDIRECT_REF: case IMPLICIT_CONV_EXPR:
        t = TREE_OPERAND (t, 0);
        break;
      default:
        return t;
      }
  return t;
}

static tree
callee (tree x)
{
  tree v = TREE_CODE (x) == CALL_EXPR ? CALL_EXPR_FN (x)
           : TREE_CODE (x) == AGGR_INIT_EXPR ? AGGR_INIT_EXPR_FN (x) : NULL_TREE;
  v = strip (v);
  return v && TREE_CODE (v) == FUNCTION_DECL ? v : NULL_TREE;
}

static int
arg_count (tree x)
{
  return TREE_CODE (x) == CALL_EXPR ? call_expr_nargs (x) : aggr_init_expr_nargs (x);
}

static tree
arg (tree call, int pos)
{
  if (pos < 0 || pos >= arg_count (call))
    return NULL_TREE;
  return TREE_CODE (call) == CALL_EXPR ? CALL_EXPR_ARG (call, pos) : AGGR_INIT_EXPR_ARG (call, pos);
}

static bool
call_p (tree t)
{
  return t && (TREE_CODE (t) == CALL_EXPR || TREE_CODE (t) == AGGR_INIT_EXPR);
}

static bool
std_type (tree type)
{
  type = non_reference (type);
  return CLASS_TYPE_P (type) && TYPE_NAME (type) && DECL_P (TYPE_NAME (type))
         && decl_in_std_namespace_p (TYPE_NAME (type));
}

static bool
source_alias (tree t)
{
  return storage (t) && (view_type (TREE_TYPE (t)) || TYPE_PTR_P (TREE_TYPE (t)));
}

// A materialized prvalue is sometimes represented as (TARGET_EXPR, slot)
// instead of TARGET_EXPR alone. Only follow the initializer when the slots
// match, so a genuine comma expression still borrows from its right operand.
static tree
result_expression (tree x)
{
  tree rhs = TREE_OPERAND (x, 1);
  if (TREE_CODE (x) == COMPOUND_EXPR)
    {
      tree lhs = strip (TREE_OPERAND (x, 0));
      if (lhs && TREE_CODE (lhs) == TARGET_EXPR && TARGET_EXPR_SLOT (lhs) == strip (rhs))
        return lhs;
    }
  return rhs;
}

static tree
subject (tree x, unsigned depth = 0)
{
  if (!x || depth > 40)
    return NULL_TREE;
  x = strip (x);
  if (storage (x))
    return x;
  if (!x)
    return NULL_TREE;
  switch (TREE_CODE (x))
    {
    case AGGR_INIT_EXPR: case CALL_EXPR:
      {
        tree fn = callee (x);
        int first = fn && DECL_CONSTRUCTOR_P (fn) ? 1 : 0;
        return subject (arg (x, first), depth + 1);
      }
    case TARGET_EXPR:
      return subject (TARGET_EXPR_INITIAL (x), depth + 1);
    case ARRAY_REF: case COMPONENT_REF: case MEM_REF: case POINTER_PLUS_EXPR:
      return subject (TREE_OPERAND (x, 0), depth + 1);
    case COMPOUND_EXPR: case INIT_EXPR: case MODIFY_EXPR:
      return subject (result_expression (x), depth + 1);
    default:
      return NULL_TREE;
    }
}

// Trace the materialized owner behind a view conversion. A temporary
// view is harmless when its actual owner is not temporary.
static bool
temporary_owner (tree x, unsigned depth = 0)
{
  if (!x || depth > 40)
    return false;
  x = strip (x);
  if (!x)
    return false;
  if (TREE_CODE (x) == COMPOUND_EXPR)
    return temporary_owner (result_expression (x), depth + 1);
  if (TREE_CODE (x) == TARGET_EXPR)
    {
      tree t = value_type (x);
      if (t && CLASS_TYPE_P (t) && !view_type (t)
          && one_of (type_name (t), {"basic_string", "vector", "array", "deque",
                                     "unique_ptr", "shared_ptr", "optional", "expected"}))
        return true;
      return temporary_owner (TARGET_EXPR_INITIAL (x), depth + 1);
    }
  if (call_p (x))
    {
      tree f = callee (x);
      int first = f && DECL_CONSTRUCTOR_P (f) ? 1 : 0;
      return temporary_owner (arg (x, first), depth + 1);
    }
  if (TREE_CODE (x) == COMPONENT_REF || TREE_CODE (x) == ARRAY_REF)
    return temporary_owner (TREE_OPERAND (x, 0), depth + 1);
  if (TREE_CODE (x) == COND_EXPR)
    return temporary_owner (TREE_OPERAND (x, 1), depth + 1)
           || temporary_owner (TREE_OPERAND (x, 2), depth + 1);
  return false;
}

static location_t
place (tree x, location_t fallback)
{
  if (x && EXPR_P (x) && EXPR_HAS_LOCATION (x))
    return EXPR_LOCATION (x);
  return fallback;
}

static vector<unsigned>
contract (tree fn)
{
  vector<unsigned> indexes;
  if (tree a = lookup_attribute ("cx", "returns_borrowed_from", DECL_ATTRIBUTES (fn)))
    for (tree arg = TREE_VALUE (a); arg; arg = TREE_CHAIN (arg))
      {
        tree number = TREE_VALUE (arg);
        if (!number || TREE_CODE (number) != INTEGER_CST || !tree_fits_uhwi_p (number)
            || tree_to_uhwi (number) == 0 || tree_to_uhwi (number) > 65535)
          {
            reject (DECL_SOURCE_LOCATION (fn), 2011, "borrowed return indexes must be positive integers");
            break;
          }
        indexes.push_back ((unsigned)tree_to_uhwi (number));
      }
  return indexes;
}

static map<unsigned, vector<unsigned> > returns_from;

struct graph {
  tree fn;
  vector<step> code;
  map<tree, loan> loans;
  vector<unsigned> tail;
  vector<vector<unsigned> > breaks, continues;
  struct dispatch { vector<unsigned> entry; bool has_default; };
  vector<dispatch> switches;
  map<tree, tree> slots;
  map<tree, unsigned HOST_WIDE_INT> aggregates;
  vector<unsigned> declared_sources;
  vector<unsigned> observed_sources;
  set<tree> visited;
  set<tree> captured;
  map<tree, int> depth_of;
  int scope = 0;
  bool borrow_result;
  bool reachable = true;
  unsigned fuel = 200000;

  graph (tree f) : fn (f)
  {
    tree ret = TREE_TYPE (TREE_TYPE (fn));
    borrow_result = ret && (view_type (ret) || TYPE_PTR_P (ret));
    declared_sources = contract (f);
    if (!declared_sources.empty ())
      {
        unsigned argc = 0;
        for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p))
          if (!DECL_ARTIFICIAL (p))
            ++argc;
        for (unsigned i : declared_sources)
          if (!borrow_result || i > argc)
            reject (DECL_SOURCE_LOCATION (fn), 2011, "invalid borrowed return contract");
      }
    push (action::nop, NULL_TREE, DECL_SOURCE_LOCATION (fn));
  }

  tree root (tree v) const
  {
    for (size_t i = 0; i < loans.size (); ++i)
      {
        auto l = loans.find (v);
        if (l == loans.end () || l->second.source == v)
          break;
        v = l->second.source;
      }
    return v;
  }

  void edge (unsigned a, unsigned b)
  {
    code[a].successors.push_back (b);
    code[b].predecessors.push_back (a);
  }

  unsigned push (action what, tree value, location_t loc)
  {
    unsigned index = code.size ();
    code.push_back ({{what, value, loc}, {}, {}});
    for (unsigned a : tail)
      edge (a, index);
    tail.assign (1, index);
    return index;
  }

  void emit (action op, tree v, location_t loc)
  {
    if (storage (v))
      push (op, v, loc);
  }

  void bind (tree v, tree x, location_t loc)
  {
    if (!storage (v) || !x)
      return;
    tree owner = subject (x);
    tree type = TREE_TYPE (v);
    if (!TYPE_REF_P (type) && view_type (type) && temporary_owner (x))
      reject (loc, 2004, "view would outlive a temporary owner");
    if (source_alias (v) && owner && owner != v)
      {
        if (depth_of.count (v) && depth_of.count (owner)
            && depth_of[v] < depth_of[owner] && local_storage (owner))
          reject (loc, 2004, "a borrow would outlive its storage", DECL_SOURCE_LOCATION (owner));
        bool write = TYPE_REF_P (type) && !CP_TYPE_CONST_P (TREE_TYPE (type));
        if (view_type (type))
          {
            loans[v] = {owner, loc, write};
            emit (action::lend, v, loc);
          }
        else if (TREE_CODE (strip (x)) != CALL_EXPR)
          loans[v] = {owner, loc, false};
      }
    if (LAMBDA_TYPE_P (value_type (v)) && captures_reference (value_type (v)))
      captured.insert (v);
  }

  static bool captures_reference (tree type)
  {
    if (!type || !LAMBDA_TYPE_P (type))
      return false;
    for (tree field = TYPE_FIELDS (type); field; field = DECL_CHAIN (field))
      if (TREE_CODE (field) == FIELD_DECL && TYPE_REF_P (TREE_TYPE (field)))
        return true;
    return false;
  }

  bool projection (tree x, location_t loc, bool write);
  void returning (tree expr, location_t loc);
  void visit_call (tree x, location_t loc);
  void visit (tree t, location_t loc);
  void branch (tree test, tree yes, tree no, location_t loc);
  void loop (tree test, tree body, tree inc, bool after, location_t loc);
  void analyze ();
  void transfer (const event &, state &, const live_set &);
};

} // namespace cx_check
