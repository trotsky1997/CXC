/* SPDX-License-Identifier: GPL-3.0-or-later
   Effects of typed C++ calls.  Passing an rvalue does not by itself
   consume the argument: the selected special member has to consume it. */
namespace cx_check {
static bool
is_move_cast (tree t)
{
  t = strip (t);
  tree d = call_p (t) ? callee (t) : NULL_TREE;
  return d && decl_in_std_namespace_p (d) && one_of (name_of (d), {"move", "forward"});
}

static tree
object_type (tree f)
{
  if (!f || !DECL_IOBJ_MEMBER_FUNCTION_P (f))
    return NULL_TREE;
  return DECL_CONTEXT (f);
}

static bool
std_object (tree f)
{
  tree t = object_type (f);
  return t && CLASS_TYPE_P (t) && std_type (t);
}

static bool
nullable (tree type)
{
  return type && std_type (type) && one_of (type_name (type),
         {"optional", "expected", "unique_ptr", "shared_ptr"});
}

static bool
boolean_check (tree test, tree *value, bool *positive)
{
  test = strip (test);
  if (!test)
    return false;
  if (TREE_CODE (test) == TRUTH_NOT_EXPR)
    {
      *positive = !*positive;
      return boolean_check (TREE_OPERAND (test, 0), value, positive);
    }
  if ((TREE_CODE (test) == EQ_EXPR || TREE_CODE (test) == NE_EXPR)
      && integer_zerop (TREE_OPERAND (test, 1)))
    {
      if (TREE_CODE (test) == EQ_EXPR)
        *positive = !*positive;
      return boolean_check (TREE_OPERAND (test, 0), value, positive);
    }
  tree f = call_p (test) ? callee (test) : NULL_TREE;
  if (!f || !nullable (object_type (f)))
    return false;
  if (!DECL_CONV_FN_P (f) && strcmp (name_of (f), "has_value") != 0)
    return false;
  *value = subject (arg (test, 0));
  return *value != NULL_TREE;
}

void
graph::returning (tree x, location_t loc)
{
  if (!x)
    return;
  x = strip (x);
  if (!x)
    return;
  if (TREE_CODE (x) == COND_EXPR)
    {
      returning (TREE_OPERAND (x, 1), loc);
      returning (TREE_OPERAND (x, 2), loc);
      return;
    }
  if (TREE_CODE (x) == INIT_EXPR || TREE_CODE (x) == MODIFY_EXPR
      || TREE_CODE (x) == COMPOUND_EXPR)
    {
      returning (result_expression (x), loc);
      return;
    }
  if (TREE_CODE (x) == TARGET_EXPR)
    {
      if (captures_reference (value_type (x)))
        reject (loc, 2006, "returning a lambda with borrowed captures");
      returning (TARGET_EXPR_INITIAL (x), loc);
      return;
    }
  tree owner = subject (x);
  if (captured.count (owner) || captures_reference (value_type (x)))
    reject (loc, 2006, "returning a lambda with borrowed captures");
  if (!borrow_result)
    return;
  if (temporary_owner (x))
    {
      reject (loc, 2004, "returning a borrow of a temporary object");
      return;
    }
  if (call_p (x))
    {
      tree target = callee (x);
      if (target && !DECL_CONSTRUCTOR_P (target))
        {
          auto source = contract (target);
          if (source.empty () && returns_from.count (DECL_UID (target)))
            source = returns_from[DECL_UID (target)];
          if (!source.empty ())
            {
              for (unsigned i : source)
                returning (arg (x, i - 1 + !!object_type (target)), loc);
              return;
            }
        }
    }
  tree storage_owner = root (owner);
  if (!storage_owner)
    return;
  if (local_storage (storage_owner))
    {
      reject (loc, 2004, "returning a borrow of a local object",
              DECL_SOURCE_LOCATION (storage_owner));
      return;
    }
  if (TREE_CODE (storage_owner) != PARM_DECL)
    return;
  if (!source_alias (storage_owner))
    {
      reject (loc, 2004, "returning a borrow of a by-value parameter",
              DECL_SOURCE_LOCATION (storage_owner));
      return;
    }
  unsigned index = 0;
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p))
    {
      if (DECL_ARTIFICIAL (p))
        continue;
      ++index;
      if (p == storage_owner)
        {
          if (!declared_sources.empty ()
              && std::find (declared_sources.begin (), declared_sources.end (), index)
                 == declared_sources.end ())
            reject (loc, 2011, "return expression violates the declared borrow sources",
                    DECL_SOURCE_LOCATION (p));
          if (std::find (observed_sources.begin (), observed_sources.end (), index)
              == observed_sources.end ())
            observed_sources.push_back (index);
          return;
        }
    }
}

static bool
mutable_argument (tree callee_decl, int index)
{
  tree p = TYPE_ARG_TYPES (TREE_TYPE (callee_decl));
  for (int i = 0; p && i < index; ++i)
    p = TREE_CHAIN (p);
  if (!p || !TREE_VALUE (p) || !TYPE_REF_P (TREE_VALUE (p)))
    return false;
  return !CP_TYPE_CONST_P (TREE_TYPE (TREE_VALUE (p)));
}

static bool
known_owner_factory (tree x)
{
  x = strip (x);
  if (x && TREE_CODE (x) == TARGET_EXPR)
    x = strip (TARGET_EXPR_INITIAL (x));
  tree f = call_p (x) ? callee (x) : NULL_TREE;
  return f && decl_in_std_namespace_p (f)
         && one_of (name_of (f), {"make_unique", "make_shared", "allocate_shared",
                                  "make_unique_for_overwrite", "make_shared_for_overwrite",
                                  "make_optional"});
}

void
graph::visit_call (tree x, location_t loc)
{
  tree target = callee (x);
  int n = arg_count (x);
  if (!target)
    {
      if (TREE_CODE (x) == CALL_EXPR && CALL_EXPR_FN (x))
        {
          tree ptr = CALL_EXPR_FN (x);
          if (TREE_CODE (ptr) != OBJ_TYPE_REF)
            require (loc, "indirect_call", 1014, "an indirect call requires unsafe(indirect_call)");
          visit (ptr, loc);
        }
      for (int i = 0; i < n; ++i)
        visit (arg (x, i), loc);
      return;
    }
  if (DECL_DESTRUCTOR_P (target))
    return;
  tree type = object_type (target);
  bool member = type != NULL_TREE;
  bool ctor = DECL_CONSTRUCTOR_P (target);
  bool assignment = DECL_ASSIGNMENT_OPERATOR_P (target);
  bool standard = std_object (target);
  tree receiver = member ? subject (arg (x, 0)) : NULL_TREE;
  const char *klass = type_name (type);
  const char *name = name_of (target);
  bool releases = one_of (name, {"free", "__builtin_free"})
                  || (DECL_LANG_SPECIFIC (target) && DECL_NAME (target)
                      && (DECL_OVERLOADED_OPERATOR_IS (target, DELETE_EXPR)
                          || DECL_OVERLOADED_OPERATOR_IS (target, VEC_DELETE_EXPR)));
  bool sink = (ctor || assignment) && move_fn_p (target);
  bool cast_only = is_move_cast (x);
  bool spawns = standard && one_of (klass, {"thread", "jthread"}) && ctor;
  spawns |= decl_in_std_namespace_p (target) && !strcmp (name, "async");

  /* Calls can be rewritten before this pass.  Use the selected declaration
     again to catch instantiated, defaulted or deferred call sites. */
  if (lookup_attribute ("cx", "unsafe", DECL_ATTRIBUTES (target))
      || legacy (DECL_SOURCE_LOCATION (target)))
    cxc_verify_call (loc, target, n, nullptr);

  if (member && !ctor && !assignment)
    {
      emit (action::read, receiver, loc);
      if (!receiver)
        visit (arg (x, 0), loc);
    }
  bool resets = standard && one_of (name, {"emplace", "reset"});
  for (int i = member ? 1 : 0; i < n; ++i)
    {
      tree a = arg (x, i);
      tree src = subject (a);
      if (spawns && (captured.count (src) || captures_reference (value_type (a))
                     || (src && source_alias (src)) || view_type (value_type (a))))
        require (loc, "concurrency", 1015,
                 "transferring a borrow to an asynchronous task requires unsafe(concurrency)");
      if (releases && !i)
        {
          if (!src && slots.count (strip (a)))
            src = slots.at (strip (a));
          emit (action::release, src, loc);
          continue;
        }
      if (src && !member && !cast_only && !decl_in_std_namespace_p (target)
          && mutable_argument (target, i))
        {
          tree actual = value_type (src);
          if (std_type (actual))
            {
              emit (action::invalidate, src, loc);
              if (nullable (actual))
                emit (action::forget_value, src, loc);
            }
          else
            emit (action::mutate, src, loc);
          continue;
        }
      visit (a, loc);
      if (src && !cast_only)
        emit (action::read, src, loc);
      if ((sink && i == 1)
          || (standard && i == 1 && is_move_cast (a)
              && one_of (name, {"insert", "emplace", "push_back", "emplace_back"})))
        emit (action::consume, src, loc);
    }
  if (ctor || assignment)
    {
      if (receiver)
        {
          emit (action::assign, receiver, loc);
          if (n > 1 && source_alias (receiver))
            bind (receiver, arg (x, 1), loc);
          if (nullable (type))
            {
              tree input = n > 1 ? value_type (arg (x, 1)) : NULL_TREE;
              bool always = input && !nullable (input) && !TYPE_PTR_P (input)
                            && TREE_CODE (input) != NULLPTR_TYPE
                            && !one_of (type_name (input), {"nullopt_t", "unexpected"});
              emit (always ? action::prove_value : action::forget_value, receiver, loc);
            }
        }
      return;
    }
  if (standard && receiver)
    {
      if (one_of (name, {"push_back", "push_front", "emplace", "emplace_back", "emplace_front",
                         "reserve", "resize", "shrink_to_fit", "clear", "erase", "insert",
                         "pop_back", "pop_front", "swap", "reset", "release", "assign",
                         "append", "replace", "remove", "remove_if", "rehash"}))
        emit (action::invalidate, receiver, loc);
      if (nullable (type))
        {
          if (DECL_OVERLOADED_OPERATOR_IS (target, INDIRECT_REF)
              || DECL_OVERLOADED_OPERATOR_IS (target, COMPONENT_REF))
            emit (action::require_value, receiver, loc);
          if (!strcmp (klass, "expected") && !strcmp (name, "error"))
            emit (action::require_error, receiver, loc);
          if (!strcmp (name, "swap"))
            {
              emit (action::forget_value, receiver, loc);
              emit (action::forget_value, subject (arg (x, 1)), loc);
            }
          if (resets || !strcmp (name, "release"))
            emit (!strcmp (name, "emplace") ? action::prove_value : action::forget_value,
                  receiver, loc);
        }
      if (flag_cxc_portable && DECL_OVERLOADED_OPERATOR_IS (target, ARRAY_REF)
          && one_of (klass, {"vector", "array", "span", "basic_string", "basic_string_view", "deque"}))
        require (loc, "unchecked_index", 3003, "portable indexing requires checked access");
    }
  else if (member && !DECL_ARTIFICIAL (target) && !DECL_CONST_MEMFUNC_P (target))
    emit (action::mutate, receiver, loc);
}

void
graph::branch (tree test, tree yes, tree no, location_t loc)
{
  visit (test, loc);
  tree checked = NULL_TREE;
  bool positive = true;
  bool guard = boolean_check (test, &checked, &positive);
  vector<unsigned> incoming = tail;
  tree simple = strip (test);
  bool always = simple && TREE_CODE (simple) == INTEGER_CST;
  if (always && integer_zerop (simple))
    tail.clear ();
  if (guard)
    emit (positive ? action::prove_value : action::prove_empty, checked, loc);
  visit (yes, loc);
  vector<unsigned> success = tail;
  tail = incoming;
  if (always && !integer_zerop (simple))
    tail.clear ();
  if (guard)
    emit (positive ? action::prove_empty : action::prove_value, checked, loc);
  visit (no, loc);
  tail.insert (tail.end (), success.begin (), success.end ());
  push (action::nop, NULL_TREE, loc);
}

void
graph::loop (tree test, tree body, tree inc, bool after, location_t loc)
{
  unsigned head = push (action::nop, NULL_TREE, loc);
  breaks.push_back ({});
  continues.push_back ({});
  if (!after)
    visit (test, loc);
  auto exit = tail;
  if (!test || integer_nonzerop (test))
    exit.clear ();
  if (!after && test && integer_zerop (test))
    tail.clear ();
  tree checked = NULL_TREE;
  bool positive = true;
  if (!after && test && boolean_check (test, &checked, &positive))
    emit (positive ? action::prove_value : action::prove_empty, checked, loc);
  visit (body, loc);
  tail.insert (tail.end (), continues.back ().begin (), continues.back ().end ());
  visit (inc, loc);
  if (after)
    {
      visit (test, loc);
      exit = tail;
    }
  for (unsigned end : tail)
    edge (end, head);
  tail = exit;
  tail.insert (tail.end (), breaks.back ().begin (), breaks.back ().end ());
  breaks.pop_back ();
  continues.pop_back ();
  push (action::nop, NULL_TREE, loc);
}

} // namespace cx_check
