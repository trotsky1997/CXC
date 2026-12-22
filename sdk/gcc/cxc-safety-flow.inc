/* SPDX-License-Identifier: GPL-3.0-or-later
   Solve backwards liveness and forwards definite validity to a fixed point.
   An operation is accepted only if all reachable predecessors justify it. */
#include "cxc-safety-graph.inc"
#include "cxc-safety-calls.inc"
#include "cxc-safety-visit.inc"

namespace cx_check {
static const char *
reason (unsigned code)
{
  switch (code)
    {
    case 2002: return "use of a consumed value before reinitialization";
    case 2003: return "borrow invalidated by container mutation";
    case 2004: return "reference to expired storage";
    case 2007: return "value may be read before initialization";
    case 2009: return "access after release";
    case 2010: return "dereferencing a known null pointer";
    default: return "value may no longer be valid";
    }
}

static bool
merge (state &to, const state &from, bool back_edge)
{
  bool changed = join_facts (to.known, from.known, back_edge);
  changed |= to.sizes.join (from.sizes);
  // Reference provenance is a may fact. At a join every source on
  // either predecessor remains possible until the next assignment.
  for (auto &p : to.loans)
    if (!from.loans.count (p.first))
      {
        if (TREE_CODE (p.first) == PARM_DECL)
          changed |= p.second.sources.insert (p.first).second;
        if (p.second.carrier_ready)
          p.second.carrier_ready = false, changed = true;
        if (p.second.parent || p.second.parent_family || p.second.parent_grant)
          {
            p.second.parent = NULL_TREE;
            p.second.parent_family = 0;
            p.second.parent_grant = false;
            changed = true;
          }
      }
  for (const auto &p : from.loans)
    {
      auto added = to.loans.insert (p);
      auto &sources = added.first->second.sources;
      if (!added.second)
        {
          auto &old = added.first->second;
          if (old.carrier_ready
              && (!p.second.carrier_ready || old.carrier_field != p.second.carrier_field))
            old.carrier_ready = false, changed = true;
          if (old.family != p.second.family && old.family)
            old.family = 0, changed = true;
          if (old.parent != p.second.parent || old.parent_family != p.second.parent_family)
            {
              if (old.parent || old.parent_family || old.parent_grant)
                changed = true;
              old.parent = NULL_TREE;
              old.parent_family = 0;
              old.parent_grant = false;
            }
          else if (old.parent_grant && !p.second.parent_grant)
            old.parent_grant = false, changed = true;
        }
      if (p.second.local_target && !added.first->second.local_target)
        {
          added.first->second.local_target = true;
          changed = true;
        }
      if (added.second)
        {
          changed = true;
          if (TREE_CODE (p.first) == PARM_DECL)
            sources.insert (p.first);
        }
      else
        for (tree v : p.second.sources)
          changed |= sources.insert (v).second;
    }
  for (const auto &p : from.callbacks)
    if (!to.callbacks.count (p.first) || to.callbacks.at (p.first) < p.second)
      {
        to.callbacks[p.first] = p.second;
        changed = true;
      }
  for (const auto &p : from.invalid)
    {
      bool fresh = to.invalid.insert (p).second;
      changed |= fresh;
      if (p.second.code != 2007)
        continue;
      auto parts = from.initialized.find (p.first);
      if (fresh && parts != from.initialized.end ())
        to.initialized[p.first] = parts->second;
      else if (!fresh && to.initialized.count (p.first))
        {
          auto &known = to.initialized[p.first];
          for (auto it = known.begin (); it != known.end ();)
            if (parts == from.initialized.end () || !parts->second.count (*it))
              {
                it = known.erase (it);
                changed = true;
              }
            else
              ++it;
        }
    }
  changed |= to.tags.join (from.tags);
  return changed;
}

static bool
add_owners (live_set &owners, const state &s, tree v)
{
  auto bound = s.loans.find (v);
  if (bound == s.loans.end ())
    owners.insert (v);
  else
    owners.insert (bound->second.sources.begin (), bound->second.sources.end ());
  return bound != s.loans.end () && bound->second.local_target;
}

static bool
overlaps (const live_set &left, const live_set &right)
{
  for (tree item : left)
    if (right.count (item))
      return true;
  return false;
}

void
graph::check_destination (tree v, const live_set &roots, location_t loc)
{
  bool external = (TREE_CODE (v) == PARM_DECL && TYPE_REF_P (TREE_TYPE (v)))
                  || (VAR_P (v) && !local_storage (v));
  for (tree source : roots)
    {
      bool expires = depth_of.count (v) && depth_of.count (source)
                     && depth_of[v] < depth_of[source] && local_storage (source);
      if (external && reference_optional (value_type (v)))
        expires |= local_storage (source)
                   || (TREE_CODE (source) == PARM_DECL && !source_alias (source));
      if (expires)
        reject (loc, 2004, "a borrow would outlive its storage", DECL_SOURCE_LOCATION (source));
    }
}

// This first increment permits one direct child only. A capability edge
// is tied to the parent's actual binding family, never to equal roots.
static bool
reborrow_child (const state &s, tree child, tree parent, bool grant)
{
  auto c = s.loans.find (child), p = s.loans.find (parent);
  return c != s.loans.end () && p != s.loans.end () && c->second.parent == parent
         && c->second.parent_family && c->second.parent_family == p->second.family
         && (!grant || c->second.parent_grant);
}

void
graph::transfer (event &op, state &s, const live_set &live)
{
  action what = op.what;
  tree v = op.value;
  location_t loc = op.loc;
  if (what == action::reborrow_barrier)
    {
      tree call = op.expression;
      tree selected = call && call_p (call) ? callee (call) : NULL_TREE;
      tree parent = call ? checked_reborrow_parent (call) : NULL_TREE;
      // A scalar getter on the same exact named receiver can preserve its
      // field identity too, but only after a checked body stability proof.
      if (!parent && selected && DECL_IOBJ_MEMBER_FUNCTION_P (selected))
        {
          tree receiver = strip (arg (call, 0));
          if (local_storage (receiver)) parent = receiver;
        }
      for (auto &binding : s.loans)
        {
          binding.second.parent_grant = false;
          if (binding.first != parent || !selected
              || !preserves_borrow_field (selected, binding.second.carrier_field))
            binding.second.carrier_ready = false;
        }
      return;
    }
  bool accesses_parent = what == action::read || what == action::load
      || what == action::mutate || what == action::store || what == action::assign
      || what == action::consume || what == action::invalidate || what == action::release
      || what == action::require_value || what == action::require_payload;
  if (v && accesses_parent)
    for (tree child : live)
      if (child != v && reborrow_child (s, child, v, false) && !s.invalid.count (child))
        reject (loc, 2008, "parent borrow is suspended while its child is live", s.loans.at (child).loc);
  if (v && what == action::mutate && s.loans.count (v))
    {
      tree called = op.expression;
      if (!called || TREE_CODE (called) != FUNCTION_DECL
          || !preserves_borrow_field (called, s.loans.at (v).carrier_field))
        s.loans.at (v).carrier_ready = false;
    }
  bool replaces_family = what == action::assign || what == action::lend || what == action::attach
      || what == action::consume || what == action::destroy || what == action::start_uninit
      || what == action::invalidate || what == action::release || what == action::exchange_refs;
  if (v && replaces_family)
    for (auto &binding : s.loans)
      if (binding.second.parent == v
          || (what == action::exchange_refs && binding.second.parent == op.expression))
        {
          binding.second.parent_family = 0;
          binding.second.parent_grant = false;
        }
  if (what == action::call_loans)
    {
      // Parameter references have overlapping lifetimes during a call.
      // Resolve aliases at this point, after evaluating the arguments.
      // Two fields of the same aggregate remain distinct.
      struct usage {
        location_t first = UNKNOWN_LOCATION, writer = UNKNOWN_LOCATION;
      };
      struct object_uses {
        usage whole, any;
        map<tree, usage> fields;
      };
      map<tree, object_uses> seen;
      for (const call_loan &a : call_arguments.at (op.part))
        {
          live_set roots;
          if (TYPE_REF_P (TREE_TYPE (a.value)))
            add_owners (roots, s, a.value);
          else
            roots.insert (a.value);
          for (tree v : roots)
            {
              auto &object = seen[v];
              const auto conflict = [&] (const usage &u) {
                return a.writable ? u.first : u.writer;
              };
              const auto record = [&] (usage &u) {
                if (u.first == UNKNOWN_LOCATION)
                  u.first = a.loc;
                if (a.writable)
                  u.writer = a.loc;
              };
              auto &part = a.field ? object.fields[a.field] : object.whole;
              location_t first = conflict (a.field ? object.whole : object.any);
              if (first == UNKNOWN_LOCATION)
                first = conflict (part);
              if (first != UNKNOWN_LOCATION)
                {
                  reject (loc, 2001, "a mutable call argument overlaps another borrow",
                          first);
                  return;
                }
              record (part);
              record (object.any);
            }
        }
      return;
    }
  if (what == action::forget_indices)
    {
      s.tags.forget_indices ();
      return;
    }
  if (what == action::unknown_sizes)
    {
      s.sizes = {};
      return;
    }
  if (what == action::guard_size)
    {
      size_facts.at (op.part).apply (s.sizes);
      return;
    }
  if (what == action::element)
    {
      if (!accesses.at (op.part).valid (s.sizes, s.known))
        {
          op.failed = true;
          reject (loc, 3003, "portable access requires a proven bound or checked access");
        }
      return;
    }
  if (what == action::prove_math)
    {
      auto &check = arithmetic.at (op.part);
      if (!check.valid (s.known))
        {
          op.failed = true;
          reject (loc, check.rule->code, check.rule->message);
        }
      return;
    }
  if (what == action::nop || !v)
    return;
  if (what == action::refine)
    {
      constrain (s.known, conditions.at (op.part));
      return;
    }
  if (flag_cxc_portable)
    {
      if (what == action::assign || what == action::mutate || what == action::invalidate
          || what == action::store || what == action::consume || what == action::destroy
          || what == action::start_uninit)
        s.sizes.forget (v);
      if (what == action::destroy && CLASS_TYPE_P (TREE_TYPE (v))
          && TYPE_HAS_NONTRIVIAL_DESTRUCTOR (TREE_TYPE (v)))
        s.sizes = {};
      if (what == action::assign)
        {
          assign_fact (s.known, v, op.expression);
          if (tracked_integer (v) && op.expression
              && integer_width (TREE_TYPE (op.expression))
              && limits (TREE_TYPE (op.expression)).inside (limits (TREE_TYPE (v))))
            {
              size_capture capture;
              if (capture_size (op.expression, capture))
                s.sizes.snapshots[v] = std::move (capture);
            }
        }
      if (what == action::mutate)
        step_fact (s.known, v, op.expression);
      if (what == action::destroy || what == action::start_uninit
          || what == action::consume || what == action::invalidate)
        s.known.erase (v);
    }
  if (what == action::callback_save || what == action::callback_attach)
    {
      // Resolve copies here. Replacing the original after closure
      // creation leaves the copy unchanged. Separate field initializers
      // can add captures without erasing earlier ones.
      int level = 0;
      if (what == action::callback_attach && s.callbacks.count (v))
        level = s.callbacks.at (v);
      for (const auto &input : erased.at (op.part))
        {
          if (input.borrowed)
            level = MAX (level, depth_of.count (input.source)
                                ? depth_of.at (input.source) : input.level);
          auto old = s.callbacks.find (input.source);
          if (old != s.callbacks.end ())
            level = MAX (level, old->second);
        }
      if (level)
        {
          if (!depth_of.count (v) || depth_of[v] < level)
            reject (loc, 2006, "type-erased callable could outlive its capture",
                    DECL_SOURCE_LOCATION (v));
          s.callbacks[v] = level;
        }
      else
        s.callbacks.erase (v);
      return;
    }
  if (what == action::callback_return || what == action::callback_send)
    {
      if (s.callbacks.count (v))
        {
          if (what == action::callback_send)
            require (loc, "concurrency", 1015,
                     "transferring a borrowed callable requires unsafe(concurrency)");
          else
            reject (loc, 2006, "returning a callable with borrowed captures",
                    DECL_SOURCE_LOCATION (v));
        }
      return;
    }
  auto &loans = s.loans;
  if (what == action::exchange_refs)
    {
      tree other = op.expression;
      auto snapshot = [&] (tree source) {
        auto it = loans.find (source);
        if (it != loans.end ())
          return it->second;
        loan result;
        result.loc = loc;
        if (!local_storage (source))
          result.sources.insert (source);
        return result;
      };
      auto left = snapshot (v), right = snapshot (other);
      auto exchange = [&] (tree dest, loan replacement, bool present, bool empty) {
        check_destination (dest, replacement.sources, loc);
        if (!reference_optional (value_type (dest)))
          {
            // Only one field changes. The old roots can belong to a
            // sibling, so replacing the whole record would lose a loan.
            auto old = loans.find (dest);
            if (old != loans.end ())
              {
                replacement.sources.insert (old->second.sources.begin (), old->second.sources.end ());
                replacement.local_target |= old->second.local_target;
                replacement.writable |= old->second.writable;
              }
            present = empty = false;
          }
        loans[dest] = std::move (replacement);
        s.tags.forget (dest);
        if (present || empty)
          s.tags.prove (dest, direct_slot, present);
      };
      bool value = s.tags.holds (v, direct_slot, true);
      bool empty = s.tags.holds (v, direct_slot, false);
      exchange (v, std::move (right), s.tags.holds (other, direct_slot, true),
                s.tags.holds (other, direct_slot, false));
      exchange (other, std::move (left), value, empty);
      return;
    }
  if (what == action::lend || what == action::attach)
    {
      const auto &binding = bindings.at (op.part);
      live_set roots (binding.targets.begin (), binding.targets.end ());
      bool local_target = !binding.targets.empty ();
      bool keep_parent = retains_parent (TREE_TYPE (v)) || TYPE_REF_P (TREE_TYPE (v));
      for (tree arg : binding.sources)
        {
          if (binding.wrapper_alias)
            roots.insert (arg);
          else
            local_target |= add_owners (roots, s, arg);
          if (keep_parent && range_instance (value_type (arg))
              && !TYPE_REF_P (TREE_TYPE (arg)))
            roots.insert (arg);
        }
      check_destination (v, roots, loc);
      if (what == action::attach && loans.count (v))
        local_target |= add_owners (roots, s, v);
      tree parent = binding.reborrow_parent;
      auto prior = loans.find (parent);
      bool child = parent && parent != v && prior != loans.end () && prior->second.family
                   && !s.invalid.count (parent) && !prior->second.parent
                   && prior->second.carrier_ready
                   && depth_of.count (v) && depth_of.count (parent)
                   && depth_of[v] >= depth_of[parent];
      unsigned parent_family = child ? prior->second.family : 0;
      // The wrapper's shallow mutability does not describe its selected
      // span payload. A proven expected child carries that exclusive loan.
      bool writable = binding.writable || (child && mutable_expected_child (TREE_TYPE (v)));
      loans[v] = {std::move (roots), loc, writable, local_target,
                  unsigned (op.part) + 1, child ? parent : NULL_TREE, parent_family, child,
                  binding.carrier_birth, binding.carrier_field};
      if (what == action::attach)
        return;
    }
  live_set owners;
  bool local_target = false;
  if (what == action::escape || what == action::throw_alias
      || what == action::revoke || loans.count (v))
    local_target = add_owners (owners, s, v);
  else if (!loans.empty () || what == action::release)
    owners.insert (v);
  if (what == action::invalidate || what == action::mutate || what == action::revoke
      || what == action::store || what == action::assign || what == action::consume
      || what == action::destroy || what == action::start_uninit)
    {
      if (dynamic_tests)
        s.tags.forget_indices ();
      if (!slots_tested.empty ())
        {
          HOST_WIDE_INT part = (what == action::invalidate || what == action::revoke)
                               ? op.part : unknown_slot;
          s.tags.change_parts (v, part, independent_fields);
          for (tree source : owners)
            if (source != v)
              s.tags.change_parts (source, part, independent_fields);
        }
    }
  if (what == action::revoke)
    {
      // A call through a mutable reference can replace the contents but
      // does not end the lifetime of the owner itself. Keep references
      // to the whole owner usable for a new check after the call.
      for (tree source : owners)
        {
          if (source != v || op.part < 0)
            s.tags.forget (source);
          if (flag_cxc_portable)
            s.sizes.forget (source);
        }
      for (const auto &l : loans)
        {
          tree a = l.first;
          if (a == v || !overlaps (l.second.sources, owners))
            continue;
          s.tags.forget (a);
          bool whole = TYPE_REF_P (TREE_TYPE (a)) && effect_owner (value_type (a))
                       && std::all_of (l.second.sources.begin (), l.second.sources.end (),
                         [a] (tree root) {
                           return same_type_ignoring_top_level_qualifiers_p (
                                   value_type (root), value_type (a));
                         });
          if (!whole && !carries_mutable_owner (value_type (a)))
            s.invalid[a] = {2003, loc};
        }
      return;
    }
  if ((what == action::escape || what == action::throw_alias)
      && (local_target || op.expression == v))
    {
      reject (loc, 2004, "a borrow would outlive its target object",
              local_target ? loans.at (v).loc : DECL_SOURCE_LOCATION (v));
      return;
    }
  if (what == action::escape)
    {
      if (range_instance (value_type (v)) && !TYPE_REF_P (TREE_TYPE (v))
          && retains_parent (TREE_TYPE (TREE_TYPE (fn))))
        returned_source (v, loc);
      for (tree source : owners)
        returned_source (source, loc);
      return;
    }
  if (what == action::throw_alias)
    {
      for (tree source : owners)
        if (local_storage (source)
            || (TREE_CODE (source) == PARM_DECL && !source_alias (source)))
          reject (loc, 2004, "exception would outlive its borrowed storage",
                  DECL_SOURCE_LOCATION (source));
      return;
    }
  // A T& can alias an entire T or a subobject. Only a unique root of
  // the same type may receive proof of a full write or presence check.
  tree subject_value = v;
  if (TYPE_REF_P (TREE_TYPE (v)) && owners.size () == 1)
    {
      tree candidate = *owners.begin ();
      if (same_type_ignoring_top_level_qualifiers_p (value_type (v), value_type (candidate)))
        subject_value = candidate;
    }
  auto aliases = [&] (tree a) {
    auto l = loans.find (a);
    return l != loans.end () && overlaps (l->second.sources, owners);
  };
  if (what == action::part_write || what == action::part_read)
    {
      auto it = s.invalid.find (v);
      if (it != s.invalid.end () && it->second.code == 2007)
        {
          auto &known = s.initialized[v];
          if (what == action::part_write && op.part >= 0)
            {
              known.insert (op.part);
              if (known.size () == aggregates.at (v))
                {
                  s.invalid.erase (it);
                  s.initialized.erase (v);
                }
            }
          else if (what == action::part_read && (op.part < 0 || !known.count (op.part)))
            reject (loc, 2007, "field or array element may be read before initialization",
                    DECL_SOURCE_LOCATION (v));
          for (tree a : live)
            if (a != v && aliases (a)
                && (loans.at (a).writable || what == action::part_write))
              reject (loc, 2008, "aggregate access conflicts with a live borrow", loans.at (a).loc);
          return;
        }
      what = what == action::part_write ? action::mutate : action::read;
    }
  bool replace = what == action::assign || what == action::lend;
  bool mutate = what == action::mutate || what == action::consume
                || what == action::release || what == action::invalidate;
  bool use = (what == action::read || mutate || what == action::load || what == action::require_value);
  if (use)
    {
      auto f = s.invalid.find (v);
      if (f != s.invalid.end ())
        {
          unsigned code_id = f->second.code;
          if (code_id == 2009 && what == action::release)
            reject (loc, 2009, "possible double release", DECL_SOURCE_LOCATION (v), f->second.cause);
          else if (code_id != 2010 || what == action::load)
            reject (loc, code_id, reason (code_id), DECL_SOURCE_LOCATION (v), f->second.cause);
        }
      for (tree owner : owners)
        if (v != owner && s.invalid.count (owner))
          {
            const stamp &st = s.invalid.at (owner);
            if (st.code != 2010 || what == action::load)
              reject (loc, st.code, reason (st.code), DECL_SOURCE_LOCATION (owner), st.cause);
          }
    }
  if (what == action::require_payload && !s.tags.holds (subject_value, op.part, true))
    reject (loc, 2007, "a Cpp2 payload must be initialized on every reachable path",
            DECL_SOURCE_LOCATION (v));
  if (what == action::require_vacant && !s.tags.holds (subject_value, op.part, false))
    reject (loc, 2007, "a Cpp2 deferred object must be vacant before construction",
            DECL_SOURCE_LOCATION (v));
  if (what == action::require_error && !s.tags.holds (subject_value, op.part, false))
    require (loc, "unchecked_optional", 2005, "expected::error requires a dominating error check");
  if (what == action::require_value && !s.tags.holds (subject_value, op.part, true))
    require (loc, "unchecked_optional", 2005, "the nullable value has no dominating presence check");

  if (what == action::lend && view_type (TREE_TYPE (v)))
    {
      const loan &now = loans.at (v);
      for (tree a : live)
        if (a != v && aliases (a) && (now.writable || loans.at (a).writable)
            && view_type (TREE_TYPE (a)) && !s.invalid.count (a)
            && !reborrow_child (s, v, a, true))
          reject (loc, 2001, "conflicting live borrow", loans.at (a).loc);
    }
  if (what == action::mutate || what == action::assign || what == action::consume
      || what == action::store)
    for (tree a : live)
      if (a != v && aliases (a) && view_type (TREE_TYPE (a))
          && !s.invalid.count (a) && !(replace && loans.count (v))
          && !reborrow_child (s, v, a, true))
        reject (loc, 2008, "mutation while a borrow is live", loans.at (a).loc);
  if (what == action::read && !loans.count (v))
    for (tree a : live)
      if (a != v && aliases (a) && loans.at (a).writable && !s.invalid.count (a))
        reject (loc, 2001, "access through the owner during an exclusive borrow",
                loans.at (a).loc);
  if (what == action::destroy || what == action::invalidate
      || what == action::consume || what == action::release)
    for (const auto &l : loans)
      if (l.first != v && (l.second.sources.count (v)
          || (what != action::destroy && overlaps (l.second.sources, owners))))
        {
          unsigned why = what == action::invalidate ? 2003 : what == action::release ? 2009 : 2004;
          s.invalid[l.first] = {why, loc};
        }
  if (replace)
    {
      s.invalid.erase (v);
      s.initialized.erase (v);
      tree copied = what == action::lend ? op.expression : NULL_TREE;
      bool present = copied && s.tags.holds (copied, direct_slot, true);
      bool empty = copied && s.tags.holds (copied, direct_slot, false);
      s.tags.forget (v);
      if (present || empty)
        s.tags.prove (v, direct_slot, present);
    }
  switch (what)
    {
    case action::store:
      // A reference parameter may be the root itself. Assignment restores
      // a moved-from object but cannot restore an expired or invalid loan.
      if (s.invalid.count (v))
        {
          const stamp &st = s.invalid.at (v);
          if (st.code == 2002 && TREE_CODE (v) == PARM_DECL && !loans.count (v))
            s.invalid.erase (v);
          else if (st.code != 2007)
            reject (loc, st.code, reason (st.code), DECL_SOURCE_LOCATION (v), st.cause);
        }
      if (subject_value != v)
        {
          s.invalid.erase (subject_value);
          s.initialized.erase (subject_value);
        }
      for (tree source : owners)
        {
          s.tags.forget (source);
        }
      break;
    case action::start_uninit:
      loans.erase (v);
      s.initialized.erase (v);
      s.invalid[v] = {2007, loc};
      break;
    case action::consume:
      {
        // Moving through a reference consumes the object. The reference
        // itself stays bound and can be used to reinitialize a unique root.
        // A multi-source binding may consume any of its possible owners.
        bool resolved = false;
        s.tags.forget (v);
        if (TYPE_REF_P (TREE_TYPE (v)))
          for (tree owner : owners)
            if (same_type_ignoring_top_level_qualifiers_p (value_type (v), value_type (owner)))
              {
                s.invalid[owner] = {2002, loc};
                s.tags.forget (owner);
                if (flag_cxc_portable)
                  s.sizes.forget (owner);
                resolved = true;
              }
        if (!resolved)
          s.invalid[v] = {2002, loc};
        break;
      }
    case action::destroy:
      s.callbacks.erase (v);
      loans.erase (v);
      s.invalid[v] = {2004, loc};
      break;
    case action::release:
      for (tree owner : owners)
        s.invalid[owner] = {2009, loc};
      s.invalid[v] = {2009, loc};
      break;
    case action::abandon: s.invalid[v] = {2010, loc}; break;
    case action::prove_value: s.tags.prove (subject_value, op.part, true); break;
    case action::prove_empty: s.tags.prove (subject_value, op.part, false); break;
    case action::forget_value:
      if (op.part < 0)
        s.tags.forget (v);
      else
        s.tags.change_parts (v, op.part, independent_fields);
      for (tree source : owners)
        if (source != v)
          s.tags.forget (source);
      break;
    default: break;
    }
}

void
graph::analyze ()
{
  unsigned count = code.size ();
  vector<live_set> before (count), after (count);
  vector<unsigned> queue;
  vector<bool> pending (count, true);
  for (unsigned j = 0; j < count; ++j)
    queue.push_back (j);
  while (!queue.empty ())
    {
      unsigned j = queue.back ();
      queue.pop_back ();
      pending[j] = false;
      for (unsigned next : code[j].successors)
        after[j].insert (before[next].begin (), before[next].end ());
      const event &op = code[j].operation;
      live_set incoming = after[j];
      if (op.what == action::assign || op.what == action::lend || op.what == action::destroy
          || op.what == action::start_uninit)
        {
          // An assignment followed by binding its RHS is one transfer.
          // For v = v.substr(...), the RHS still needs v's old loan.
          // Preserve it only across the adjacent rebinding of this slot.
          bool reads_prior = false;
          if (op.what == action::assign && code[j].successors.size () == 1)
            {
              const event &next = code[code[j].successors.front ()].operation;
              reads_prior = next.what == action::lend && next.value == op.value
                            && bindings.at (next.part).sources.count (op.value);
            }
          if (!reads_prior)
            incoming.erase (op.value);
        }
      else if (source_alias (op.value) || optional_exchange (op.value))
        incoming.insert (op.value);
      if (op.what == action::exchange_refs)
        incoming.insert (op.expression);
      if (op.what == action::lend || op.what == action::attach)
        for (tree source : bindings.at (op.part).sources)
          if (source_alias (source) || optional_exchange (source))
            incoming.insert (source);
      if (op.what == action::call_loans)
        for (const auto &a : call_arguments.at (op.part))
          if (source_alias (a.value))
            incoming.insert (a.value);
      if (incoming != before[j])
        {
          before[j].swap (incoming);
          for (unsigned prev : code[j].predecessors)
            if (!pending[prev])
              {
                queue.push_back (prev);
                pending[prev] = true;
              }
        }
    }
  vector<state> entry (count);
  vector<bool> reached (count, false);
  reached[0] = true;
  queue.push_back (0);
  while (!queue.empty ())
    {
      unsigned j = queue.back ();
      queue.pop_back ();
      pending[j] = false;
      // Only joins need persistent input for a later fixed-point visit.
      // Move state through straight-line code, and keep the flattened
      // roots of a borrower even after the last use of its source alias.
      state out = code[j].predecessors.size () > 1 ? entry[j] : std::move (entry[j]);
      event &op = code[j].operation;
      transfer (op, out, after[j]);
      if (!out.loans.empty ())
        {
          if (op.value && !after[j].count (op.value))
            out.loans.erase (op.value);
          if (op.what == action::exchange_refs && !after[j].count (op.expression))
            out.loans.erase (op.expression);
          if (op.what == action::lend || op.what == action::attach)
            for (tree source : bindings.at (op.part).sources)
              if (!after[j].count (source))
                out.loans.erase (source);
        }
      if (op.what == action::call_loans)
        for (const auto &a : call_arguments.at (op.part))
          if (!after[j].count (a.value))
            out.loans.erase (a.value);
      const auto &targets = code[j].successors;
      for (size_t i = 0; i < targets.size (); ++i)
        {
          unsigned next = targets[i];
          if (reached[next] && code[next].predecessors.size () > 1)
            {
              if (!merge (entry[next], out, next <= j))
                continue;
            }
          else
            {
              if (i + 1 == targets.size ())
                entry[next] = std::move (out);
              else
                entry[next] = out;
              reached[next] = true;
            }
          if (!pending[next])
            {
              pending[next] = true;
              queue.push_back (next);
            }
        }
    }
  if (report && flag_cxc_portable)
    for (unsigned j = 0; j < count; ++j)
      {
        const auto &op = code[j].operation;
        if (!reached[j] || op.failed)
          continue;
        if (op.what == action::prove_math)
          proved (arithmetic.at (op.part).rule->code, op.loc);
        else if (op.what == action::element)
          proved (3003, op.loc);
      }
  // A strong borrowed-return postcondition cannot depend on the generic
  // fallthrough heuristics below. No reachable finite normal exit may
  // omit its return; throwing and nonterminating paths publish no child.
  complete_borrow_returns = true;
  for (unsigned n : tail)
    if (reached[n]) complete_borrow_returns = false;
  // Use the actual reachable exits, including both sides of conditional
  // returns. Fallthrough in main and in constructors has special semantics.
  if (!VOID_TYPE_P (TREE_TYPE (TREE_TYPE (fn))) && !DECL_MAIN_P (fn)
      && !DECL_CONSTRUCTOR_P (fn) && !DECL_DESTRUCTOR_P (fn)
      && !DECL_COROUTINE_P (fn) && !current_function_infinite_loop
      && block_may_fallthru (DECL_SAVED_TREE (fn)))
    for (unsigned n : tail)
      if (reached[n])
        {
          reject (DECL_SOURCE_LOCATION (fn), 3010,
                  "a reachable path leaves a value-returning function without a result");
          break;
        }
  if (borrow_result && !observed_sources.empty ())
    returns_from[DECL_UID (fn)] = observed_sources;
}
} // namespace cx_check

void
cxc_verify_body (tree fn)
{
  using namespace cx_check;
  if (!errorcount && !sorrycount)
    record_scalar_query (fn);
  if (!project (DECL_SOURCE_LOCATION (fn)) || errorcount || sorrycount
      || (DECL_ARTIFICIAL (fn) && !LAMBDA_FUNCTION_P (fn)))
    return;
  if (lookup_attribute ("no_sanitize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("optimize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("naked", DECL_ATTRIBUTES (fn)))
    reject (DECL_SOURCE_LOCATION (fn), 1110, "function attributes must not disable safety checks");
  ++functions;
  sequence_members.erase (DECL_UID (fn));
  index_owner_safety.erase (DECL_UID (fn));
  graph g (fn);
  g.visit (DECL_SAVED_TREE (fn), DECL_SOURCE_LOCATION (fn));
  g.normal_return (DECL_SOURCE_LOCATION (fn));
  unmatched (g.checks);
  if (g.fuel)
    {
      g.analyze ();
      if (!errorcount && !sorrycount)
        {
          record_effect (fn);
          record_reborrow_contract (fn, g.complete_borrow_returns);
        }
      if (!g.output_parameters.empty () && !errorcount && !sorrycount)
        checked_outputs.insert (DECL_UID (fn));
    }
  sequence_members.erase (DECL_UID (fn));
  index_owner_safety.erase (DECL_UID (fn));
}
