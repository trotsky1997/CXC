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

// Canonicalize only the standard identity-preserving value-category casts.
// Do not follow arbitrary borrowed-return contracts, which can name a set
// of sources rather than the exact optional object or input parameter.
static tree
forwarding_source (tree x)
{
  for (unsigned depth = 0; x && depth < 32; ++depth)
    {
      x = strip (x);
      tree fn = call_p (x) ? callee (x) : NULL_TREE;
      if (!fn || DECL_IOBJ_MEMBER_FUNCTION_P (fn)
          || !is_move_cast (x) || arg_count (x) != 1
          || !in_system_header_at (DECL_SOURCE_LOCATION (fn))
          || !TYPE_REF_P (TREE_TYPE (TREE_TYPE (fn))))
        break;
      x = arg (x, 0);
    }
  return strip (x);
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

} // namespace cx_check
#include "cxc-safety-extent.inc"
namespace cx_check {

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
  *value = arg (test, 0);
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
  tree returned_type = TREE_TYPE (TREE_TYPE (fn));
  if (captured.count (owner) || captures_reference (value_type (x))
      || captures_reference (returned_type))
    reject (loc, 2006, "returning a lambda with borrowed captures");
  if (callback_carrier (returned_type))
    for (const auto &cb : callback_inputs (x, scope))
      {
        if (cb.borrowed)
          reject (loc, 2006, "returning a callable with borrowed captures");
        emit (action::callback_return, cb.source, loc);
      }
  if (!borrow_result)
    return;
  if ((TYPE_REF_P (returned_type) || TYPE_PTR_P (returned_type))
      && reference_optional (TREE_TYPE (returned_type)))
    {
      tree slot = wrapper_slot (owner);
      if (storage (slot) && !TYPE_REF_P (TREE_TYPE (slot))
          && reference_optional (value_type (slot))
          && (local_storage (slot) || TREE_CODE (slot) == PARM_DECL))
        reject (loc, 2004, "returning a borrow of a local optional wrapper",
                DECL_SOURCE_LOCATION (slot));
    }
  provenance info;
  if (!TYPE_REF_P (returned_type) && !TYPE_PTR_P (returned_type))
    info.expected_value_type = returned_type;
  info.needs_parent = retains_parent (returned_type);
  info.collect (x);
  if (info.exhausted)
    reject (loc, 2011, "unable to resolve return provenance");
  if (info.temporary || info.extended)
    reject (loc, 2004, "returning a borrow of a temporary object");
  tree item = reference_optional (returned_type);
  for (tree v : info.values)
    {
      tree slot = wrapper_slot (v);
      emit (action::escape, slot, loc,
            local_optional_target (item, slot) ? slot : info.target (v));
    }
}

// Evaluate escapes only after the control-flow graph has resolved all
// possible owners reaching this return, including paths around a loop.
void
graph::returned_source (tree storage_owner, location_t loc)
{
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
  if (DECL_IOBJ_MEMBER_FUNCTION_P (fn) && storage_owner == DECL_ARGUMENTS (fn))
    {
      // Attribute indexes name explicit parameters. A reference to a
      // member requires a separate edge even if other exits return a
      // reference to a parameter.
      if (!declared_sources.empty ())
        reject (loc, 2011, "return borrows the receiver outside the declared sources",
                DECL_SOURCE_LOCATION (fn));
      if (std::find (observed_sources.begin (), observed_sources.end (), 0u)
          == observed_sources.end ())
        observed_sources.push_back (0);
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

#include "cxc-safety-effects.inc"
#include "cxc-safety-reborrow.inc"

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

// A position or iterator is not the transferred element. Consult the
// selected overload, including forwarding-reference collapse. An xvalue
// can still bind a copy overload or transfer a scalar without consuming it.
static bool
insertion_sink (tree target, tree actual, int i, int n)
{
  const char *name = name_of (target);
  if (!one_of (name, {"push_back", "push_front", "emplace_back", "emplace_front",
                      "insert", "emplace", "insert_after", "emplace_after"}))
    return false;
  tree param = parameter_type (target, i);
  if (!param || !TYPE_REF_P (param) || !TYPE_REF_IS_RVALUE (param))
    return false;
  tree type = TREE_TYPE (param);
  if (CP_TYPE_CONST_P (type) || !CLASS_TYPE_P (type) || !COMPLETE_TYPE_P (type)
      || !TYPE_HAS_COMPLEX_MOVE_CTOR (type))
    return false;

  tree container = object_type (target);
  if (one_of (type_name (container), {"vector", "deque", "list", "forward_list"}))
    {
      bool positioned = one_of (name, {"insert", "emplace", "insert_after", "emplace_after"});
      int payload = positioned ? 2 : 1;
      if (i < payload)
        return false;
      if (n == payload + 1)
        {
          tree args = specialization_args (container);
          if (args && TREE_VEC_LENGTH (args) && TYPE_P (TREE_VEC_ELT (args, 0))
              && same_type_ignoring_top_level_qualifiers_p (TREE_VEC_ELT (args, 0), type))
            return CLASSTYPE_LAZY_MOVE_CTOR (type) || classtype_has_non_deleted_move_ctor (type);
        }
      // A forwarding constructor can also consume non-element arguments.
      return is_move_cast (actual);
    }
  return i == 1 && is_move_cast (actual);
}

// Conditional glvalues and returned references can denote several storage
// roots. Reuse the declared or inferred return contract. Fork only the
// effect of the consuming call. The argument itself was already evaluated.
void
graph::consume_argument (tree x, location_t loc)
{
  x = strip (x);
  while (is_move_cast (x))
    x = strip (arg (x, 0));
  if (!x || TREE_CODE (x) == TARGET_EXPR)
    return;
  tree fn = call_p (x) ? callee (x) : NULL_TREE;
  if (TREE_CODE (x) != COND_EXPR && !(fn && TYPE_REF_P (TREE_TYPE (TREE_TYPE (fn)))))
    {
      emit (action::consume, subject (x), loc);
      return;
    }
  provenance inputs;
  inputs.collect (x);
  if (inputs.exhausted)
    {
      reject (loc, 2099, "unable to resolve the sources of a consuming argument");
      return;
    }
  if (inputs.values.empty ())
    return;
  if (inputs.values.size () == 1)
    {
      emit (action::consume, *inputs.values.begin (), loc);
      return;
    }
  auto incoming = tail;
  vector<unsigned> exits;
  for (tree source : inputs.values)
    {
      tail = incoming;
      exits.push_back (push (action::consume, source, loc));
    }
  tail = std::move (exits);
  push (action::nop, NULL_TREE, loc);
}

// Only a direct address of an object can be used as evidence of a full
// write. In particular subject (&object.field) is not a proof for object.
static tree
output_address (tree t)
{
  while (t && (TREE_CODE (t) == NOP_EXPR || TREE_CODE (t) == CONVERT_EXPR
               || TREE_CODE (t) == NON_LVALUE_EXPR || TREE_CODE (t) == PAREN_EXPR))
    t = TREE_OPERAND (t, 0);
  if (!t || TREE_CODE (t) != ADDR_EXPR)
    return NULL_TREE;
  tree object = TREE_OPERAND (t, 0);
  if (!storage (object) || TYPE_REF_P (TREE_TYPE (object)))
    return NULL_TREE;
  return object;
}

static tree
output_object (tree t)
{
  t = strip (t);
  if (t && TREE_CODE (t) == TARGET_EXPR)
    t = strip (TARGET_EXPR_INITIAL (t));
  tree ctor = call_p (t) ? callee (t) : NULL_TREE;
  if (!ctor || !DECL_CONSTRUCTOR_P (ctor) || arg_count (t) != 2
      || cpp2_wrapper (object_type (ctor)) != wrapper::output)
    return NULL_TREE;
  tree dst = output_address (arg (t, 1));
  tree type = parameter_type (ctor, 1);
  if (!dst || !type || !TYPE_PTR_P (type)
      || !same_type_ignoring_top_level_qualifiers_p (TREE_TYPE (type), value_type (dst)))
    return NULL_TREE;
  return dst;
}

// Only compare identifiable lvalues. subject() also returns the base of
// two different fields, arbitrary calls and array subscripts. None of
// those imply that the selected references denote the same object.
static void
collect_call_loans (vector<call_loan> &loans, tree x, tree fn, int n,
                    bool member, location_t loc)
{
  if (n - member < 2 || decl_in_std_namespace_p (fn) || in_ranges (fn)
      || DECL_ARTIFICIAL (fn))
    return;
  tree p = TYPE_ARG_TYPES (TREE_TYPE (fn));
  for (int i = 0; i < n && p; ++i, p = TREE_CHAIN (p))
    {
      if (member && !i)
        continue;
      tree formal = TREE_VALUE (p);
      tree a = arg (x, i);
      if (!formal || !a)
        continue;
      if (!TYPE_REF_P (formal))
        {
          if (cpp2_wrapper (formal) == wrapper::output)
            if (tree dst = output_object (a))
              loans.push_back ({dst, NULL_TREE, place (a, loc), true});
          continue;
        }
      if (TYPE_REF_IS_RVALUE (formal))
        continue;
      tree t = strip (a);
      tree field = NULL_TREE;
      if (t && TREE_CODE (t) == COMPONENT_REF)
        {
          field = TREE_OPERAND (t, 1);
          if (!field || TREE_CODE (field) != FIELD_DECL)
            continue;
          t = strip (TREE_OPERAND (t, 0));
        }
      if (!storage (t) || !same_type_ignoring_top_level_qualifiers_p (
            TREE_TYPE (formal), field ? TREE_TYPE (field) : value_type (t)))
        continue;
      loans.push_back ({t, field, place (a, DECL_SOURCE_LOCATION (t)),
                        !CP_TYPE_CONST_P (TREE_TYPE (formal))});
    }
}

// The SDK stores decayed values. A forwarding reference to a scalar
// copies the scalar. An array decays to a data pointer, and the address
// of an object can be passed without first naming a pointer variable.
static bool
sends_borrow (tree argument)
{
  tree type = value_type (argument);
  if (!type)
    return true;
  if (TREE_CODE (type) == ARRAY_TYPE)
    {
      tree base = strip (argument);
      return !base || TREE_CODE (base) != STRING_CST;
    }
  if (TYPE_PTR_P (type))
    {
      if (TYPE_PTRFN_P (type))
        return false;
      tree value = strip (argument);
      if (value && TREE_CODE (value) == TARGET_EXPR)
        value = TARGET_EXPR_INITIAL (value);
      return !value || !integer_zerop (value);
    }
  return payload_borrows (type);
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
  HOST_WIDE_INT slot = direct_slot;
  if (member && !ctor && nullable (type))
    slot = tested_slot (arg (x, 0), receiver);
  const char *klass = type_name (type);
  const char *name = name_of (target);
  // A proven return does not justify arbitrary wrapper transfers. Until
  // their selected payload and storage roots are modeled, reject copies,
  // moves, converting constructors and assignment for this borrowed shape.
  if (mutable_expected_child (type)
      && (assignment || (ctor && n > 1
                         && selected_expected_init (x, type) == expected_init::unknown)))
    {
      reject (loc, 2011, "unable to prove borrowed expected transfer");
      return;
    }
  bool releases = one_of (name, {"free", "__builtin_free"})
                  || (DECL_LANG_SPECIFIC (target) && DECL_NAME (target)
                      && (DECL_OVERLOADED_OPERATOR_IS (target, DELETE_EXPR)
                          || DECL_OVERLOADED_OPERATOR_IS (target, VEC_DELETE_EXPR)));
  bool optional_slot = standard && !ctor && slot == direct_slot
                       && receiver == wrapper_slot (forwarding_source (arg (x, 0)))
                       && storage (receiver) && reference_optional (type)
                       && reference_optional (value_type (receiver))
                       && (!TYPE_REF_P (TREE_TYPE (receiver)) || TREE_CODE (receiver) == PARM_DECL)
                       && in_system_header_at (DECL_SOURCE_LOCATION (target));
  bool rebind = optional_slot && n == 2 && !strcmp (name, "emplace");
  bool clear_ref = optional_slot && n == 1 && !strcmp (name, "reset");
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
      if (array_slot (x, receiver, false, loc))
        return;
      // A nested call can itself change a checked owner, even when
      // subject() finds a declaration inside its argument list.
      if (!receiver || !storage (strip (arg (x, 0))))
        visit (arg (x, 0), loc);
      if (!rebind && !clear_ref)
        emit (action::read, receiver, loc);
    }
  // Evaluate the receiver and all arguments (including nested value()
  // reads) before committing a construction or a verified out call.
  auto wrapper_kind = cpp2_wrapper (type);
  if (wrapper_kind != wrapper::ordinary && !strcmp (name, "value"))
    {
      if (storage (receiver))
        emit (action::require_payload, receiver, loc);
      else
        reject (loc, 2007, "cannot establish the lifetime of this Cpp2 payload");
    }
  bool resets = standard && one_of (name, {"emplace", "reset"});
  bool project_call = !standard && !cast_only && !DECL_ARTIFICIAL (target)
                      && !decl_in_std_namespace_p (target) && !in_ranges (target)
                      && wrapper_kind == wrapper::ordinary;
  bool observes = project_call && observer (target);
  auto setter = project_call ? effect_of (target) : nullptr;
  if (setter && (setter->optional_output < 0 || setter->optional_output >= n
                 || setter->optional_input >= n))
    setter = nullptr;
  vector<int> possible_writes;
  live_set writes;
  if (project_call && !observes && !setter && member && !ctor && carries_mutable_owner (type))
    receiver_effect (target, arg (x, 0), loc, writes);
  for (int i = member ? 1 : 0; i < n; ++i)
    {
      tree a = arg (x, i);
      tree src = subject (a);
      // Binding an output slot takes the address of its destination. The
      // payload is not read by the adapter constructor.
      if (ctor && wrapper_kind == wrapper::output && i == 1 && output_address (a))
        continue;
      if (spawns && sends_borrow (a))
        require (loc, "concurrency", 1015,
                 "transferring a borrow to an asynchronous task requires unsafe(concurrency)");
      else if (spawns && callback_carrier (value_type (a)))
        for (const auto &cb : callback_inputs (a, scope))
          {
            if (cb.borrowed)
              require (loc, "concurrency", 1015,
                       "transferring a borrowed callable requires unsafe(concurrency)");
            emit (action::callback_send, cb.source, loc);
          }
      if (releases && !i)
        {
          if (!src && slots.count (strip (a)))
            src = slots.at (strip (a));
          emit (action::release, src, loc);
          continue;
        }
      tree formal = project_call ? parameter_type (target, i) : NULL_TREE;
      if (formal && (mutable_owner_reference (formal)
                     || carries_mutable_owner (non_reference (formal))))
        {
          if (!observes && !setter)
            {
              if (mutable_owner_reference (formal) && reference_optional (TREE_TYPE (formal)))
                possible_writes.push_back (i);
              collect_effect (a, loc, writes);
            }
        }
      else if (src && !member && !cast_only && !setter && !decl_in_std_namespace_p (target)
               && !in_ranges (target) && mutable_argument (target, i))
        {
          tree actual = value_type (src);
          if (!std_type (actual))
            {
              emit (action::mutate, src, loc);
              continue;
            }
          // A parameter of type int& can bind to a vector element or an
          // optional payload. Evaluate the access before classifying it.
          if (!effect_owner (actual) || !formal
              || same_type_ignoring_top_level_qualifiers_p (actual, non_reference (formal)))
            {
              emit (action::invalidate, src, loc);
              if (nullable (actual))
                emit (action::forget_value, src, loc);
              continue;
            }
        }
      visit (a, loc);
      // A by-value class parameter can already have consumed its source
      // in the constructor visited above. The outer call owns the temporary.
      tree supplied = strip (a);
      bool temporary = supplied && (TREE_CODE (supplied) == TARGET_EXPR
                                    || TREE_CODE (supplied) == AGGR_INIT_EXPR);
      if (src && !cast_only && !temporary && (!setter || setter->optional_output != i))
        emit (action::read, src, loc);
      if (sink && assignment && i == 1 && src && receiver == src && !temporary)
        reject (loc, 2002, "a move assignment must not consume its own destination",
                DECL_SOURCE_LOCATION (src));
      if ((sink && i == 1) || (standard && insertion_sink (target, a, i, n)))
        consume_argument (a, loc);
    }
  vector<call_loan> simultaneous;
  collect_call_loans (simultaneous, x, target, n, member, loc);
  if (simultaneous.size () > 1
      && std::any_of (simultaneous.begin (), simultaneous.end (),
                      [] (const call_loan &a) { return a.writable; }))
    {
      unsigned site = push (action::call_loans, NULL_TREE, loc);
      code[site].operation.part = call_arguments.size ();
      call_arguments.push_back (std::move (simultaneous));
    }
  // A nested const call can still change the index through an alias.
  if (dynamic_tests && project_call && !observes)
    push (action::forget_indices, NULL_TREE, loc);
  // The callee can write only after its arguments have been evaluated.
  for (tree v : writes)
    emit (action::revoke, wrapper_slot (v), loc);
  if (setter)
    {
      tree object = strip (arg (x, setter->optional_output));
      tree dest = exchange_slot (object);
      if (!dest)
        {
          reject (loc, 2011, "unable to resolve the optional output of a call");
          return;
        }
      tree input = setter->optional_input < 0 ? NULL_TREE : arg (x, setter->optional_input);
      bool field = !storage (object);
      if (!input && !field)
        clear_reference (dest, loc);
      else
        {
          if (input)
            {
              tree source = strip (input);
              if (setter->engaged && source && TREE_CODE (source) == TARGET_EXPR)
                reject (loc, 2004, "an optional binding would outlive a temporary argument");
              bind (dest, input, loc, field);
            }
          if (field || !input || setter->engaged)
            {
              HOST_WIDE_INT part = field ? tested_slot (object, dest) : direct_slot;
              tag (!input ? action::prove_empty
                   : setter->engaged ? action::prove_value : action::forget_value,
                   dest, loc, part);
            }
        }
      return;
    }
  // No checked write summary. The old binding can survive, and any
  // borrowed input can be retained. By-value scalars cannot supply
  // persistent storage. Keep every candidate until a definite overwrite.
  for (int output : possible_writes)
    {
      tree object = strip (arg (x, output));
      tree dest = exchange_slot (object);
      if (!dest)
        {
          reject (loc, 2011, "unable to resolve the optional output of a call");
          continue;
        }
      // A reference optional has its own presence bit. Revoking the
      // referent alone does not invalidate a check on the wrapper.
      HOST_WIDE_INT part = storage (object) ? direct_slot : tested_slot (object, dest);
      tag (action::forget_value, dest, loc, part);
      for (int i = 0; i < n; ++i)
        if (i != output)
          {
            tree input = parameter_type (target, i);
            if (!input || TYPE_REF_P (input) || borrow_parameter (input))
              bind (dest, arg (x, i), loc, true);
          }
    }
  if (!ctor && !assignment && wrapper_kind != wrapper::ordinary
      && !strcmp (name, "construct"))
    {
      if (wrapper_kind == wrapper::deferred)
        emit (action::require_vacant, receiver, loc);
      emit (action::prove_value, receiver, loc);
    }
  if (!ctor && n && checked_outputs.count (DECL_UID (target)))
    {
      tree p = TYPE_ARG_TYPES (TREE_TYPE (target));
      for (int i = 0; i < n && p; ++i, p = TREE_CHAIN (p))
        {
          tree formal = TREE_VALUE (p);
          if (!formal || TYPE_REF_P (formal) || cpp2_wrapper (formal) != wrapper::output)
            continue;
          tree dst = output_object (arg (x, i));
          if (!dst)
            continue;
          // A verified output writes the entire direct object, or starts
          // the payload lifetime of a deferred or forwarded output slot.
          if (cpp2_wrapper (value_type (dst)) == wrapper::ordinary)
            emit (action::assign, dst, loc);
          else
            emit (action::prove_value, dst, loc);
        }
    }
  if (tree original = optional_exchange (x))
    {
      tree dest = exchange_slot (original);
      if (!dest)
        {
          reject (loc, 2011, "unable to resolve the optional reference slot");
          return;
        }
      unsigned site = push (action::lend, x, loc);
      code[site].operation.part = bindings.size ();
      if (storage (original))
        code[site].operation.expression = dest;
      bindings.push_back ({{dest}, {}, false});
      tree rhs = arg (x, 1);
      tree input = value_type (rhs);
      bool empty = class_in_std (input) && !strcmp (type_name (input), "nullopt_t");
      if (!storage (original))
        {
          if (!empty)
            bind (dest, rhs, loc, true);
          HOST_WIDE_INT part = tested_slot (original, dest);
          tag (empty ? action::prove_empty : action::forget_value, dest, loc, part);
        }
      else if (empty)
        clear_reference (dest, loc);
      else
        {
          bind (dest, rhs, loc);
          tree item = reference_optional (value_type (dest));
          if (item && input && same_type_ignoring_top_level_qualifiers_p (input, item))
            tag (action::prove_value, dest, loc, direct_slot);
        }
      return;
    }
  // A partial update of an aggregate cannot replace the bindings of
  // sibling fields. Keep all possible origins for the enclosing object.
  if (standard && !ctor && !optional_slot && reference_optional (type)
      && (assignment || !strcmp (name, "emplace")) && n == 2
      && in_system_header_at (DECL_SOURCE_LOCATION (target)))
    {
      tree object = strip (arg (x, 0));
      if (slot >= 0 && source_alias (receiver) && !TYPE_REF_P (TREE_TYPE (receiver)))
        {
          tree input = value_type (arg (x, 1));
          bool empty = assignment && class_in_std (input)
                       && !strcmp (type_name (input), "nullopt_t");
          if (!empty)
            bind (receiver, arg (x, 1), loc, true);
          tag (empty ? action::prove_empty : assignment ? action::forget_value
                                                       : action::prove_value,
               receiver, loc, slot);
        }
      else if (!object || TREE_CODE (object) != TARGET_EXPR)
        reject (loc, 2011, "unable to resolve the optional reference slot");
      return;
    }
  // [optional.ref.assign] updates only the pointer in the destination.
  // Keep copies of its old value alive, and commit only after evaluating
  // the argument. The owning optional's emplacement path remains below.
  if (rebind)
    {
      bind (receiver, arg (x, 1), loc);
      tag (action::prove_value, receiver, loc, direct_slot);
      return;
    }
  if (clear_ref)
    {
      clear_reference (receiver, loc);
      return;
    }
  if (optional_slot && assignment && n == 2)
    {
      tree input = value_type (arg (x, 1));
      if (class_in_std (input) && !strcmp (type_name (input), "nullopt_t"))
        clear_reference (receiver, loc);
      else
        bind (receiver, arg (x, 1), loc);
      return;
    }
  if (ctor || assignment)
    {
      if (receiver)
        {
          // A write through a field, this pointer or reference_wrapper
          // cannot replace the enclosing object with the payload argument.
          bool part = assignment && nullable (type) && !view_type (type)
                      && !same_type_ignoring_top_level_qualifiers_p (type, value_type (receiver));
          if (part)
            tag (action::revoke, receiver, loc, slot);
          bool through_reference = assignment && TYPE_REF_P (TREE_TYPE (receiver));
          if (!part)
            emit (through_reference ? action::store : action::assign, receiver, loc);
          if (!part && !through_reference && n > 1
              && (source_alias (receiver) || callback_carrier (type)))
            bind (receiver, ctor && (tuple_like_wrapper (type) || callable_view (type))
                            ? x : arg (x, 1), loc);
          if (ctor && n > 2 && carries_mutable_owner (type))
            for (int i = 2; i < n; ++i)
              if (mutable_owner_reference (parameter_type (target, i)))
                bind (receiver, arg (x, i), loc, true);
          if (ctor && wrapper_kind == wrapper::deferred)
            emit (action::prove_empty, receiver, loc);
          if (nullable (type))
            {
              tree input = n > 1 ? value_type (arg (x, 1)) : NULL_TREE;
              bool always = input && !nullable (input) && !TYPE_PTR_P (input)
                            && TREE_CODE (input) != NULLPTR_TYPE
                            && !one_of (type_name (input), {"nullopt_t", "unexpected"});
              bool error = !strcmp (klass, "expected") && class_in_std (input)
                           && one_of (type_name (input), {"unexpected", "unexpect_t"});
              tag (error ? action::prove_empty : always ? action::prove_value
                                                        : action::forget_value, receiver, loc, slot);
            }
        }
      return;
    }
  if (n >= 1 && !member && decl_in_std_namespace_p (target)
      && one_of (name, {"erase", "erase_if"}))
    emit (action::invalidate, subject (arg (x, 0)), loc);
  bool swap = !strcmp (name, "swap") && (standard || (!member && decl_in_std_namespace_p (target)));
  bool ranges_swap = n == 3 && member && !strcmp (klass, "_Swap")
                     && in_ranges (target) && DECL_OVERLOADED_OPERATOR_IS (target, CALL_EXPR);
  // [optional.ref.swap] exchanges two pointers, retaining all
  // independent loans. Capture both incoming values before writing.
  if (((n == 2 && swap) || ranges_swap) && in_system_header_at (DECL_SOURCE_LOCATION (target)))
    {
      tree left = strip (arg (x, n - 2));
      tree right = strip (arg (x, n - 1));
      tree first = parameter_type (target, n - 2);
      tree left_type = member && !ranges_swap ? type
                       : first && TYPE_REF_P (first) ? TREE_TYPE (first) : NULL_TREE;
      tree second = parameter_type (target, n - 1);
      tree item = reference_optional (left_type);
      if (item && second && TYPE_REF_P (second)
          && same_type_ignoring_top_level_qualifiers_p (left_type, TREE_TYPE (second)))
        {
          tree a = exchange_slot (left);
          tree b = exchange_slot (right);
          // Ranges may dispatch to a user overload found by ADL.
          if (!a || !b || (ranges_swap && !ARITHMETIC_TYPE_P (item)))
            reject (loc, 2011, "unable to establish the optional reference exchange");
          else if (a != b)
            emit (action::exchange_refs, a, loc, b);
          else if (!storage (left) || !storage (right))
            emit (action::forget_value, a, loc);
          return;
        }
    }
  if (swap)
    {
      // Both arguments can lose their referents. A successful presence
      // test before the swap says nothing about either new value.
      for (int i = 0; i < n && i < 2; ++i)
        if (tree item = subject (arg (x, i)))
          {
            emit (action::invalidate, item, loc);
            if (nullable (value_type (item)))
              emit (action::forget_value, item, loc);
          }
      return;
    }
  if (sequence_method (target) && element_access (target))
    check_element (x, target, loc);
  if (standard && receiver)
    {
      if (one_of (name, {"push_back", "push_front", "emplace", "emplace_back", "emplace_front",
                         "reserve", "resize", "shrink_to_fit", "clear", "erase", "insert",
                         "pop_back", "pop_front", "reset", "release", "assign",
                         "append", "replace", "remove", "remove_if", "rehash",
                         "append_range", "prepend_range", "assign_range", "insert_range",
                         "insert_range_after", "replace_with_range", "resize_and_overwrite"}))
        tag (action::invalidate, receiver, loc, slot);
      if (nullable (type))
        {
          if (DECL_OVERLOADED_OPERATOR_IS (target, INDIRECT_REF)
              || DECL_OVERLOADED_OPERATOR_IS (target, COMPONENT_REF))
            tag (action::require_value, receiver, loc, slot);
          if (!strcmp (klass, "expected") && !strcmp (name, "error"))
            tag (action::require_error, receiver, loc, slot);
          // optional::emplace destroys the old value before constructing
          // its replacement. An exception can leave neither value live.
          if (!strcmp (klass, "optional") && !strcmp (name, "emplace")
              && !exceptions.empty () && !TREE_NOTHROW (x) && !TREE_NOTHROW (target))
            {
              emit (action::forget_value, receiver, loc);
              throwing ();
            }
          if (resets || !strcmp (name, "release"))
            tag (!strcmp (name, "emplace") ? action::prove_value : action::forget_value,
                 receiver, loc, slot);
        }
    }
  else if (member && !DECL_ARTIFICIAL (target) && !DECL_CONST_MEMFUNC_P (target))
    emit (action::mutate, receiver, loc, target);
}

// Keep the two exits separate until the caller actually joins them.
// In a && b the second test runs only after a succeeded, and it can
// invalidate an earlier fact. Never reassert a by rescanning the syntax.
graph::paths
graph::predicate (tree test, location_t loc)
{
  tree simple = strip (test);
  if (simple && TREE_CODE (simple) == TRUTH_NOT_EXPR)
    {
      auto nested = predicate (TREE_OPERAND (simple, 0), loc);
      std::swap (nested.yes, nested.no);
      return nested;
    }
  if (simple && (TREE_CODE (simple) == TRUTH_ANDIF_EXPR
                 || TREE_CODE (simple) == TRUTH_ORIF_EXPR))
    {
      bool both = TREE_CODE (simple) == TRUTH_ANDIF_EXPR;
      auto first = predicate (TREE_OPERAND (simple, 0), loc);
      tail = std::move (both ? first.yes : first.no);
      auto second = predicate (TREE_OPERAND (simple, 1), loc);
      const auto &skipped = both ? first.no : first.yes;
      auto &merge = both ? second.no : second.yes;
      merge.insert (merge.end (), skipped.begin (), skipped.end ());
      return second;
    }
  visit (test, loc);
  if (!simple || TREE_CODE (simple) == INTEGER_CST)
    return simple && integer_zerop (simple) ? paths{{}, tail} : paths{tail, {}};
  extent_fact bigger, smaller;
  if (flag_cxc_portable && size_test (simple, bigger, smaller))
    {
      // A potential size snapshot may be an ordinary integer instead.
      // Preserve the existing numeric refinements on both paths too.
      assumption numeric_yes, numeric_no;
      bool numeric = test_fact (simple, numeric_yes, numeric_no);
      auto incoming = tail;
      assume_size (bigger, loc);
      if (numeric)
        assume (numeric_yes, loc);
      auto yes = std::move (tail);
      tail = std::move (incoming);
      assume_size (smaller, loc);
      if (numeric)
        assume (numeric_no, loc);
      return {std::move (yes), tail};
    }
  assumption yes_fact, no_fact;
  if (flag_cxc_portable && test_fact (simple, yes_fact, no_fact))
    {
      auto incoming = tail;
      assume (yes_fact, loc);
      auto yes = std::move (tail);
      tail = std::move (incoming);
      assume (no_fact, loc);
      return {std::move (yes), tail};
    }
  tree checked = NULL_TREE;
  bool positive = true;
  if (!boolean_check (test, &checked, &positive))
    return {tail, tail};
  tree root = subject (checked);
  HOST_WIDE_INT slot = tested_slot (checked, root);
  auto incoming = tail;
  tag (positive ? action::prove_value : action::prove_empty, root, loc, slot);
  auto yes = std::move (tail);
  tail = std::move (incoming);
  tag (positive ? action::prove_empty : action::prove_value, root, loc, slot);
  return {std::move (yes), tail};
}

void
graph::branch (tree test, tree yes, tree no, location_t loc)
{
  auto path = predicate (test, loc);
  tail = std::move (path.yes);
  visit (yes, loc);
  auto success = std::move (tail);
  tail = std::move (path.no);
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
  vector<unsigned> exit;
  auto test_condition = [&] {
    auto path = predicate (test, loc);
    tail = std::move (path.yes);
    exit = std::move (path.no);
  };
  if (!after)
    test_condition ();
  visit (body, loc);
  tail.insert (tail.end (), continues.back ().begin (), continues.back ().end ());
  visit (inc, loc);
  if (after)
    test_condition ();
  for (unsigned end : tail)
    edge (end, head);
  tail = std::move (exit);
  tail.insert (tail.end (), breaks.back ().begin (), breaks.back ().end ());
  breaks.pop_back ();
  continues.pop_back ();
  push (action::nop, NULL_TREE, loc);
}

} // namespace cx_check
