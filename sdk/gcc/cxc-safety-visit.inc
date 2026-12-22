/* SPDX-License-Identifier: GPL-3.0-or-later
   Build event edges from C++ statements before genericization. */
namespace cx_check {

static bool
const_object (tree x)
{
  return TREE_READONLY (x) || CP_TYPE_CONST_P (TREE_TYPE (x))
         || (VAR_P (x) && DECL_LANG_SPECIFIC (x) && DECL_DECLARED_CONSTEXPR_P (x));
}

// Track directly accessed scalar fields and elements without allocating an
// entry per element of large uninitialized arrays. A dynamic index does not
// prove any specific element assigned.
static unsigned HOST_WIDE_INT
track_parts (tree type)
{
  if (TREE_CODE (type) == ARRAY_TYPE && SCALAR_TYPE_P (TREE_TYPE (type)))
    {
      tree d = TYPE_DOMAIN (type);
      if (d && TYPE_MAX_VALUE (d) && tree_fits_uhwi_p (TYPE_MAX_VALUE (d)))
        return tree_to_uhwi (TYPE_MAX_VALUE (d)) + 1;
    }
  if (TREE_CODE (type) != RECORD_TYPE || !CLASS_TYPE_P (type)
      || !TYPE_HAS_TRIVIAL_DFLT (type))
    return 0;
  if (class_in_std (type) && !strcmp (type_name (type), "array"))
    {
      tree args = specialization_args (type);
      bound count = fixed_extent (type);
      if (args && count > 0 && count <= HOST_WIDE_INT_MAX
          && SCALAR_TYPE_P (TREE_VEC_ELT (args, 0)))
        return (unsigned HOST_WIDE_INT) count;
      return 0;
    }
  unsigned count = 0;
  for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
    if (TREE_CODE (f) == FIELD_DECL && DECL_NAME (f) && !DECL_ARTIFICIAL (f)
        && SCALAR_TYPE_P (TREE_TYPE (f)))
      ++count;
  return count;
}

bool
graph::projection (tree x, location_t loc, bool write)
{
  if (!x || (TREE_CODE (x) != COMPONENT_REF && TREE_CODE (x) != ARRAY_REF))
    return false;
  tree owner = strip (TREE_OPERAND (x, 0));
  if (!aggregates.count (owner))
    return false;
  HOST_WIDE_INT key = -1;
  tree part = TREE_OPERAND (x, 1);
  if (TREE_CODE (x) == ARRAY_REF)
    {
      if (write)
        observe (x);
      visit (part, loc);
      if (!const_integer (part, &key))
        key = -1;
    }
  else if (TREE_CODE (part) == FIELD_DECL && SCALAR_TYPE_P (TREE_TYPE (part)))
    key = DECL_UID (part);
  else
    return false;
  unsigned i = push (write ? action::part_write : action::part_read, owner, loc);
  code[i].operation.part = key;
  return true;
}

// Each handler starts at the exceptional edges of the protected body.
// Handlers are alternatives. A rethrow or a fault in a handler propagates
// to an enclosing try, never to the adjacent handler.
void
graph::handlers (tree block, location_t loc)
{
  exceptions.push_back ({});
  visit (TRY_STMTS (block), loc);
  auto success = std::move (tail);
  auto failing = std::move (exceptions.back ());
  exceptions.pop_back ();
  std::sort (failing.begin (), failing.end ());
  failing.erase (std::unique (failing.begin (), failing.end ()), failing.end ());
  bool exhaustive = false;
  auto handle = [&] (tree clause) {
    tail = failing;
    if (clause && TREE_CODE (clause) == HANDLER && !HANDLER_TYPE (clause))
      exhaustive = true;
    visit (clause, loc);
    success.insert (success.end (), tail.begin (), tail.end ());
  };
  tree clauses = TRY_HANDLERS (block);
  if (clauses && TREE_CODE (clauses) == STATEMENT_LIST)
    for (tree_stmt_iterator it = tsi_start (clauses); !tsi_end_p (it); tsi_next (&it))
      handle (tsi_stmt (it));
  else if (clauses)
    handle (clauses);
  if (!exhaustive && !exceptions.empty ())
    exceptions.back ().insert (exceptions.back ().end (), failing.begin (), failing.end ());
  tail = std::move (success);
}

// Capture just the transfer edges added while this guard is alive. A
// break in an inner loop, a throw handled inside the scope or an earlier
// exceptional exit must not run the cleanup.
graph::cleanup_edge
graph::cleanup_at (tree call, location_t loc, bool eh_only)
{
  return {exceptions.empty () ? 0 : exceptions.back ().size (),
          breaks.empty () ? 0 : breaks.back ().size (),
          continues.empty () ? 0 : continues.back ().size (),
          cleanup_returns.size (), place (call, loc), eh_only,
          !TREE_NOTHROW (call) && !TREE_NOTHROW (callee (call)), {}};
}

void
graph::finish_cleanup (const cleanup_edge &guard)
{
  auto fallthrough = std::move (tail);
  // Keep the exit kinds separate. A throwing destructor on an ordinary
  // exit can reach the enclosing handler after modifying an owner.
  auto apply = [&] (vector<unsigned> &exits, size_t start, bool unwinding) {
    if (exits.size () <= start)
      return;
    tail.assign (exits.begin () + start, exits.end ());
    exits.resize (start);
    for (tree source : guard.writes)
      emit (action::revoke, source, guard.loc);
    if (!unwinding && guard.can_throw)
      throwing ();
    exits.insert (exits.end (), tail.begin (), tail.end ());
  };
  if (!exceptions.empty ())
    apply (exceptions.back (), guard.thrown, true);
  if (!guard.eh_only)
    {
      if (!breaks.empty ())
        apply (breaks.back (), guard.broken, false);
      if (!continues.empty ())
        apply (continues.back (), guard.continued, false);
      apply (cleanup_returns, guard.returned, false);
      apply (fallthrough, 0, false);
    }
  tail = std::move (fallthrough);
}

void
graph::cleanup (tree stmt, location_t loc)
{
  // GCC encloses precisely the statements following successful local
  // construction in CLEANUP_STMT.
  tree object = CLEANUP_DECL (stmt);
  tree call = strip (CLEANUP_EXPR (stmt));
  tree target = call_p (call) ? callee (call) : NULL_TREE;
  if (!local_storage (object) || !target || !DECL_DESTRUCTOR_P (target)
      || !carries_mutable_owner (value_type (object)) || observer (target))
    {
      visit (CLEANUP_BODY (stmt), loc);
      return;
    }
  auto guard = cleanup_at (call, loc, CLEANUP_EH_ONLY (stmt));
  receiver_effect (target, object, loc, guard.writes);
  ++active_cleanups;
  visit (CLEANUP_BODY (stmt), loc);
  finish_cleanup (guard);
  if (!--active_cleanups)
    cleanup_returns.clear ();
}

void
graph::defer_temporary (tree value, location_t loc)
{
  tree call = strip (TARGET_EXPR_CLEANUP (value));
  tree target = call_p (call) ? callee (call) : NULL_TREE;
  if (!target || !DECL_DESTRUCTOR_P (target) || observer (target)
      || !carries_mutable_owner (value_type (value)))
    return;
  auto guard = cleanup_at (call, loc, CLEANUP_EH_ONLY (value));
  collect_effect (TARGET_EXPR_INITIAL (value), loc, guard.writes);
  if (expression_depth)
    temporaries.push_back (std::move (guard));
  else
    finish_cleanup (guard);
}

void
graph::visit (tree t, location_t loc)
{
  if (!t || t == error_mark_node || TYPE_P (t) || !fuel)
    return;
  if (!--fuel)
    {
      reject (loc, 2099, "CXC safety analysis exceeded its expression budget");
      return;
    }
  loc = place (t, loc);
  observe (t);
  if (storage (t))
    {
      if (VAR_P (t) && (TREE_STATIC (t) || DECL_EXTERNAL (t)) && !const_object (t)
          && project (DECL_SOURCE_LOCATION (t)) && !DECL_THREAD_LOCAL_P (t)
          && strcmp (type_name (value_type (t)), "atomic") != 0)
        require (loc, "global", 1016, "mutable global access requires unsafe(global)");
      emit (action::read, t, loc);
      return;
    }
  switch (TREE_CODE (t))
    {
    case STATEMENT_LIST:
      for (tree_stmt_iterator it = tsi_start (t); !tsi_end_p (it); tsi_next (&it))
        visit (tsi_stmt (it), loc);
      return;
    case BIND_EXPR:
      ++scope;
      visit (BIND_EXPR_BODY (t), loc);
      for (tree v = BIND_EXPR_VARS (t); v; v = DECL_CHAIN (v))
        if (local_storage (v))
          emit (action::destroy, v, loc);
      --scope;
      return;
    case CLEANUP_POINT_EXPR:
      {
        // Temporary guards end at the full-expression boundary in
        // reverse order. The value computation precedes their destruction.
        size_t start = temporaries.size ();
        ++expression_depth;
        ++active_cleanups;
        visit (TREE_OPERAND (t, 0), loc);
        while (temporaries.size () > start)
          {
            finish_cleanup (temporaries.back ());
            temporaries.pop_back ();
          }
        --expression_depth;
        if (!--active_cleanups)
          cleanup_returns.clear ();
        return;
      }
    case CLEANUP_STMT:
      cleanup (t, loc);
      return;
    case DECL_EXPR:
      {
        tree v = DECL_EXPR_DECL (t);
        if (!local_storage (v))
          return;
        location_t where = DECL_SOURCE_LOCATION (v);
        depth_of[v] = scope;
        tree init = DECL_INITIAL (v);
        if (init == error_mark_node)
          return;
        if (cpp2_wrapper (TREE_TYPE (v)) == wrapper::deferred
            && !TYPE_REF_P (TREE_TYPE (v)))
          emit (action::prove_empty, v, where);
        if (SCALAR_TYPE_P (TREE_TYPE (v)))
          emit (action::start_uninit, v, where);
        else if (!init)
          if (auto size = track_parts (TREE_TYPE (v)))
            {
              aggregates[v] = size;
              emit (action::start_uninit, v, where);
            }
        if (init)
          {
            tree copied = forwarding_source (init);
            if (mutable_expected_child (TREE_TYPE (v)) && storage (copied)
                && same_type_ignoring_top_level_qualifiers_p (value_type (copied), value_type (v)))
              reject (where, 2011, "unable to prove borrowed expected initialization transfer");
            visit (init, where);
            emit (action::assign, v, where, init);
            bind (v, init, where);
            if (TYPE_PTR_P (TREE_TYPE (v)) && integer_zerop (init))
              emit (action::abandon, v, where);
          }
        return;
      }
    case RETURN_EXPR:
      {
        tree x = TREE_OPERAND (t, 0);
        visit (x, loc);
        returning (x, loc);
        normal_return (loc);
        if (active_cleanups)
          cleanup_returns.insert (cleanup_returns.end (), tail.begin (), tail.end ());
        tail.clear ();
        return;
      }
    case IF_STMT:
      branch (IF_COND (t), THEN_CLAUSE (t), ELSE_CLAUSE (t), loc);
      return;
    case COND_EXPR:
      branch (TREE_OPERAND (t, 0), TREE_OPERAND (t, 1), TREE_OPERAND (t, 2), loc);
      return;
    case TRUTH_ANDIF_EXPR:
      branch (TREE_OPERAND (t, 0), TREE_OPERAND (t, 1), NULL_TREE, loc);
      return;
    case TRUTH_ORIF_EXPR:
      branch (TREE_OPERAND (t, 0), NULL_TREE, TREE_OPERAND (t, 1), loc);
      return;
    case FOR_STMT:
      visit (FOR_INIT_STMT (t), loc);
      loop (FOR_COND (t), FOR_BODY (t), FOR_EXPR (t), false, loc);
      return;
    case RANGE_FOR_STMT:
      visit (RANGE_FOR_INIT_STMT (t), loc);
      visit (RANGE_FOR_EXPR (t), loc);
      loop (boolean_true_node, RANGE_FOR_BODY (t), NULL_TREE, false, loc);
      return;
    case WHILE_STMT:
      loop (WHILE_COND (t), WHILE_BODY (t), NULL_TREE, false, loc);
      return;
    case DO_STMT:
      loop (DO_COND (t), DO_BODY (t), NULL_TREE, true, loc);
      return;
    case BREAK_STMT:
    case CONTINUE_STMT:
      {
        auto &targets = TREE_CODE (t) == BREAK_STMT ? breaks : continues;
        if (!targets.empty ())
          targets.back ().insert (targets.back ().end (), tail.begin (), tail.end ());
        tail.clear ();
        return;
      }
    case SWITCH_STMT:
      {
        visit (SWITCH_STMT_COND (t), loc);
        switches.push_back ({tail, false});
        breaks.push_back ({});
        tail.clear ();
        visit (SWITCH_STMT_BODY (t), loc);
        tail.insert (tail.end (), breaks.back ().begin (), breaks.back ().end ());
        const auto &branch = switches.back ();
        if (!branch.has_default && !SWITCH_STMT_ALL_CASES_P (t))
          tail.insert (tail.end (), branch.entry.begin (), branch.entry.end ());
        switches.pop_back ();
        breaks.pop_back ();
        return;
      }
    case CASE_LABEL_EXPR:
      if (!switches.empty ())
        {
          auto &branch = switches.back ();
          branch.has_default |= !CASE_LOW (t);
          tail.insert (tail.end (), branch.entry.begin (), branch.entry.end ());
        }
      return;
    case TRY_BLOCK:
      handlers (t, loc);
      return;
    case HANDLER:
      visit (HANDLER_BODY (t), loc);
      return;
    case THROW_EXPR:
      visit (TREE_OPERAND (t, 0), loc);
      throwing ();
      tail.clear ();
      return;
    case GOTO_EXPR:
      reject (loc, 1013, "unstructured goto is outside the strict control-flow subset");
      return;
    case CALL_EXPR:
    case AGGR_INIT_EXPR:
      {
        tree target = callee (t);
        bool can_throw = !exceptions.empty () && !TREE_NOTHROW (t)
                         && !(target && TREE_NOTHROW (target));
        if (can_throw)
          throwing ();
        visit_call (t, loc);
        if (!reborrow_transparent_call (t))
          {
            unsigned barrier = push (action::reborrow_barrier, NULL_TREE, loc);
            code[barrier].operation.expression = t;
          }
        if (flag_cxc_portable && !preserves_size (target) && !scalar_query (target))
          push (action::unknown_sizes, NULL_TREE, loc);
        // A callee can modify an argument and then throw. Keep both
        // states at the exceptional merge when the effects are unknown.
        if (can_throw)
          throwing ();
        return;
      }
    case TARGET_EXPR:
      if (TARGET_EXPR_SLOT (t) && TYPE_PTR_P (TREE_TYPE (TARGET_EXPR_SLOT (t))))
        {
          tree init = strip (TARGET_EXPR_INITIAL (t));
          if (tree source = subject (init))
            slots[TARGET_EXPR_SLOT (t)] = source;
          if (call_p (init) && !strcmp (name_of (callee (init)), "__cxa_allocate_exception"))
            exception_slots.insert (TARGET_EXPR_SLOT (t));
        }
      visit (TARGET_EXPR_INITIAL (t), loc);
      if (TARGET_EXPR_CLEANUP (t))
        defer_temporary (t, loc);
      return;
    case SAVE_EXPR:
      if (visited.insert (t).second)
        visit (TREE_OPERAND (t, 0), loc);
      return;
    case CONSTRUCTOR:
      {
        unsigned HOST_WIDE_INT i;
        tree value;
        FOR_EACH_CONSTRUCTOR_VALUE (CONSTRUCTOR_ELTS (t), i, value)
          visit (value, loc);
        return;
      }
    case INIT_EXPR:
    case MODIFY_EXPR:
      {
        tree lhs = TREE_OPERAND (t, 0), rhs = TREE_OPERAND (t, 1);
        tree v = strip (lhs);
        if ((TREE_CODE (t) == MODIFY_EXPR && mutable_expected_child (TREE_TYPE (lhs)))
            || borrowed_expected_memory_transfer (lhs))
          reject (loc, 2011, "unable to prove borrowed expected assignment transfer");
        visit (rhs, loc);
        // GCC has already lowered a throw into the initialization of
        // a dedicated exception object followed by __cxa_throw.
        if (exception_slots.count (v) && TREE_CODE (lhs) == INDIRECT_REF
            && borrow_parameter (TREE_TYPE (lhs)))
          {
            provenance info;
            info.collect (rhs);
            if (info.temporary || info.extended || info.exhausted)
              reject (loc, 2004, "exception would outlive its borrowed storage");
            tree item = reference_optional (TREE_TYPE (lhs));
            for (tree source : info.values)
              {
                tree slot = wrapper_slot (source);
                emit (action::throw_alias, slot, loc,
                      local_optional_target (item, slot) ? slot : info.target (source));
              }
          }
        if (TREE_CODE (t) == INIT_EXPR && TREE_CODE (lhs) == COMPONENT_REF
            && callback_carrier (TREE_TYPE (lhs)))
          {
            tree carrier = strip (TREE_OPERAND (lhs, 0));
            if (local_storage (carrier) && callback_carrier (value_type (carrier)))
              {
                bind (carrier, rhs, loc, true);
                return;
              }
          }
        // GCC can split the initialization of a reference or view field
        // from the constant portion of a project aggregate's CONSTRUCTOR.
        if (TREE_CODE (t) == INIT_EXPR && TREE_CODE (lhs) == COMPONENT_REF
            && borrowed_element (TREE_TYPE (lhs)))
          {
            tree carrier = strip (TREE_OPERAND (lhs, 0));
            if (local_storage (carrier) && source_alias (carrier)
                && !class_in_std (value_type (carrier))
                && cpp2_wrapper (value_type (carrier)) == wrapper::ordinary)
              {
                bind (carrier, rhs, loc, true, TREE_OPERAND (lhs, 1));
                return;
              }
          }
        if (TREE_CODE (t) == MODIFY_EXPR && reference_optional (TREE_TYPE (lhs))
            && v && TREE_CODE (v) == COND_EXPR)
          {
            reject (loc, 2011, "unable to resolve the optional reference slot");
            return;
          }
        if (TREE_CODE (t) == MODIFY_EXPR && TREE_CODE (lhs) == COMPONENT_REF
            && reference_optional (TREE_TYPE (lhs)))
          {
            tree carrier = subject (lhs);
            if (local_storage (carrier) && source_alias (carrier)
                && !class_in_std (value_type (carrier)))
              {
                bind (carrier, rhs, loc, true);
                HOST_WIDE_INT slot = tested_slot (lhs, carrier);
                tag (action::forget_value, carrier, loc, slot);
                return;
              }
          }
        if (projection (lhs, loc, true))
          return;
        if (TREE_CODE (lhs) == INDIRECT_REF && call_p (v)
            && array_slot (v, subject (arg (v, 0)), true, place (v, loc)))
          return;
        if (storage (v) && (TREE_CODE (lhs) != INDIRECT_REF || !TYPE_PTR_P (TREE_TYPE (v))))
          {
            if (TREE_CODE (t) == MODIFY_EXPR && TYPE_REF_P (TREE_TYPE (v))
                && reference_optional (value_type (v))
                && reference_optional (value_type (lhs)))
              {
                tree dest = wrapper_slot (v);
                if (dest == v && local_storage (v))
                  reject (loc, 2011, "unable to resolve the optional reference slot");
                else
                  bind (dest, rhs, loc);
              }
            else if (TREE_CODE (t) == MODIFY_EXPR && TYPE_REF_P (TREE_TYPE (v)))
              emit (action::store, v, loc);
            else
              {
                emit (action::assign, v, loc, rhs);
                if (source_alias (v) || callback_carrier (value_type (v)))
                  bind (v, rhs, loc);
              }
            if (TYPE_PTR_P (TREE_TYPE (v)) && integer_zerop (rhs))
              emit (action::abandon, v, loc);
            if (nullable (value_type (v)) && known_owner_factory (rhs))
              emit (action::prove_value, v, loc);
            if (TREE_CODE (t) == MODIFY_EXPR && TREE_CODE (v) == VAR_DECL
                && (TREE_STATIC (v) || DECL_EXTERNAL (v)) && project (DECL_SOURCE_LOCATION (v)))
              require (loc, "global", 1016, "mutable global access requires unsafe(global)");
          }
        else
          {
            visit (lhs, loc);
            emit (action::mutate, subject (lhs), loc);
          }
        return;
      }
    case PREINCREMENT_EXPR: case POSTINCREMENT_EXPR:
    case PREDECREMENT_EXPR: case POSTDECREMENT_EXPR:
      visit (TREE_OPERAND (t, 0), loc);
      emit (action::mutate, subject (TREE_OPERAND (t, 0)), loc, t);
      return;
    case ARRAY_REF:
      if (projection (t, loc, false))
        return;
      break;
    case COMPONENT_REF:
      {
        if (projection (t, loc, false))
          return;
        tree x = TREE_OPERAND (t, 0);
        if (value_type (x) && TREE_CODE (value_type (x)) == UNION_TYPE)
          require (loc, "union", 1007, "union member access requires unsafe(union)");
        visit (x, loc);
        return;
      }
    case INDIRECT_REF:
      {
        tree ptr = TREE_OPERAND (t, 0);
        if (value_type (ptr) && TYPE_PTR_P (value_type (ptr)))
          {
            if (integer_zerop (ptr))
              reject (loc, 2010, "dereferencing a null pointer");
            emit (action::load, subject (ptr), loc);
          }
        visit (ptr, loc);
        return;
      }
    case ADDR_EXPR:
      if (!storage (TREE_OPERAND (t, 0)))
        visit (TREE_OPERAND (t, 0), loc);
      return;
    case TREE_LIST:
      for (tree e = t; e; e = TREE_CHAIN (e))
        visit (TREE_VALUE (e), loc);
      return;
    default:
      break;
    }
  if (!EXPR_P (t))
    return;
  for (int i = 0; i < TREE_OPERAND_LENGTH (t); ++i)
    visit (TREE_OPERAND (t, i), loc);
}
} // namespace cx_check
