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
merge (state &to, const state &from)
{
  bool changed = false;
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
  auto intersect = [&] (live_set &current, const live_set &incoming) {
    for (auto it = current.begin (); it != current.end ();)
      if (!incoming.count (*it))
        {
          it = current.erase (it);
          changed = true;
        }
      else
        ++it;
  };
  intersect (to.present, from.present);
  intersect (to.empty, from.empty);
  return changed;
}

void
graph::transfer (const event &op, state &s, const live_set &live)
{
  action what = op.what;
  tree v = op.value;
  location_t loc = op.loc;
  if (what == action::nop || !v)
    return;
  const tree owner = root (v);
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
            if (a != v && loans.count (a) && root (a) == owner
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
      if (v != owner && s.invalid.count (owner))
        {
          const stamp &st = s.invalid.at (owner);
          if (st.code != 2010 || what == action::load)
            reject (loc, st.code, reason (st.code), DECL_SOURCE_LOCATION (owner), st.cause);
        }
    }
  if (what == action::require_error && !s.empty.count (v))
    require (loc, "unchecked_optional", 2005, "expected::error requires a dominating error check");
  if (what == action::require_value && !s.present.count (v))
    require (loc, "unchecked_optional", 2005, "the nullable value has no dominating presence check");

  if (what == action::lend && loans.count (v))
    {
      const loan &now = loans.at (v);
      for (tree a : live)
        if (a != v && loans.count (a) && root (a) == owner
            && (now.writable || loans.at (a).writable)
            && view_type (TREE_TYPE (a)) && !s.invalid.count (a))
          reject (loc, 2001, "conflicting live borrow", loans.at (a).loc);
    }
  if (what == action::mutate || what == action::assign || what == action::consume)
    for (tree a : live)
      if (a != v && loans.count (a) && view_type (TREE_TYPE (a)) && root (a) == owner
          && !s.invalid.count (a) && !(replace && v != owner))
        reject (loc, 2008, "mutation while a borrow is live", loans.at (a).loc);
  if (what == action::read && v == owner)
    for (tree a : live)
      if (a != v && loans.count (a) && loans.at (a).writable
          && root (a) == owner && !s.invalid.count (a))
        reject (loc, 2001, "access through the owner during an exclusive borrow",
                loans.at (a).loc);
  if (what == action::destroy || what == action::invalidate
      || what == action::consume || what == action::release)
    for (auto l : loans)
      if (l.first != v && (l.second.source == v || root (l.first) == v
                           || (what == action::release && root (l.first) == owner)))
        {
          unsigned why = what == action::invalidate ? 2003 : what == action::release ? 2009 : 2004;
          s.invalid[l.first] = {why, loc};
        }
  if (replace)
    {
      s.invalid.erase (v);
      s.initialized.erase (v);
      s.present.erase (v);
      s.empty.erase (v);
    }
  switch (what)
    {
    case action::start_uninit:
      s.initialized.erase (v);
      s.invalid[v] = {2007, loc};
      break;
    case action::consume: s.invalid[v] = {2002, loc}; break;
    case action::destroy: s.invalid[v] = {2004, loc}; break;
    case action::release:
      s.invalid[owner] = s.invalid[v] = {2009, loc};
      break;
    case action::abandon: s.invalid[v] = {2010, loc}; break;
    case action::prove_value: s.empty.erase (v); s.present.insert (v); break;
    case action::prove_empty: s.present.erase (v); s.empty.insert (v); break;
    case action::forget_value: s.present.erase (v); s.empty.erase (v); break;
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
        incoming.erase (op.value);
      else if (op.value && loans.count (op.value))
        incoming.insert (op.value);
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
      state out = entry[j];
      transfer (code[j].operation, out, after[j]);
      for (unsigned next : code[j].successors)
        {
          if (reached[next])
            {
              if (!merge (entry[next], out))
                continue;
            }
          else
            {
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
  if (!project (DECL_SOURCE_LOCATION (fn)) || errorcount || sorrycount
      || (DECL_ARTIFICIAL (fn) && !LAMBDA_FUNCTION_P (fn)))
    return;
  if (lookup_attribute ("no_sanitize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("optimize", DECL_ATTRIBUTES (fn))
      || lookup_attribute ("naked", DECL_ATTRIBUTES (fn)))
    reject (DECL_SOURCE_LOCATION (fn), 1110, "function attributes must not disable safety checks");
  ++functions;
  graph g (fn);
  g.visit (DECL_SAVED_TREE (fn), DECL_SOURCE_LOCATION (fn));
  if (g.fuel)
    g.analyze ();
}
