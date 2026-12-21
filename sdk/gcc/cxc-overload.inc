// SPDX-License-Identifier: GPL-3.0-or-later
// Included by cp/call.cc after z_candidate. Only read the candidates
// produced for this call, while their conversion arena is still alive.
#include "json.h"

namespace cxc_facts {
bool capture_decision (location_t);
void describe_candidate (json::object &, tree);
void describe_conversion (json::object &, tree, tree, location_t);
void decision (json::object &, location_t);
}

namespace cxc_overload {

static const char *
rank_name (conversion_rank r)
{
  switch (r)
    {
    case cr_identity: return "identity";
    case cr_exact: return "exact";
    case cr_promotion: return "promotion";
    case cr_std: return "standard";
    case cr_pbool: return "pointer-to-bool";
    case cr_user: return "user-defined";
    case cr_ellipsis: return "ellipsis";
    case cr_bad: return "invalid";
    }
  return "unknown";
}

static const char *
why (rejection_reason_code code)
{
  switch (code)
    {
    case rr_none: return "unknown";
    case rr_arity: return "arity";
    case rr_explicit_conversion: return "explicit-conversion";
    case rr_template_conversion: return "template-conversion";
    case rr_arg_conversion: return "conversion";
    case rr_bad_arg_conversion: return "nonstandard-conversion";
    case rr_template_unification: return "template-unification";
    case rr_invalid_copy: return "invalid-copy";
    case rr_inherited_ctor: return "inherited-constructor";
    case rr_constraint_failure: return "constraints";
    case rr_ignored: return "ignored";
    }
  return "unknown";
}

static void
rejection (json::object &item, const rejection_reason &r)
{
  item.set_string ("reason", why (r.code));
  if (r.code == rr_arity)
    {
      item.set_integer ("expectedArguments", r.u.arity.expected);
      item.set_integer ("actualArguments", r.u.arity.actual);
      item.set_bool ("minimum", r.u.arity.least_p);
    }
  else if (r.code == rr_arg_conversion || r.code == rr_bad_arg_conversion)
    {
      const conversion_info &info = r.code == rr_arg_conversion
                                    ? r.u.conversion : r.u.bad_conversion;
      if (info.n_arg < 0)
        item.set_bool ("object", true);
      else
        item.set_integer ("argument", info.n_arg);
      cxc_facts::describe_conversion (item, info.from, info.to_type, info.loc);
    }
}

static json::object *
candidate (const z_candidate *c, const z_candidate *winner)
{
  auto item = new json::object;
  item->set_bool ("selected", c == winner);
  item->set_string ("viability", c->viable == 1 ? "viable"
                    : c->viable == -1 ? "extension" : "rejected");
  cxc_facts::describe_candidate (*item, c->fn);
  if (c->reason)
    rejection (*item, *c->reason);
  // A failed or abandoned candidate can have partially initialized
  // conversion slots. Never traverse those, or retry deduction.
  if (c->viable == 1 && c->convs)
    {
      auto ranks = new json::array;
      for (size_t i = 0; i < c->num_convs; ++i)
        {
          const conversion *seq = c->convs[i];
          auto rank = new json::object;
          rank->set_integer ("slot", i);
          if (seq)
            {
              rank->set_string ("rank", rank_name (CONVERSION_RANK (seq)));
              if (seq->this_p)
                rank->set_bool ("object", true);
            }
          else
            rank->set_string ("rank", "absent");
          ranks->append (rank);
        }
      item->set ("conversions", ranks);
    }
  return item;
}

static void
observe (const z_candidate *all, const z_candidate *winner, bool viable,
         bool method, tsubst_flags_t complain)
{
  location_t loc = input_location;
  if (!all || !(complain & tf_error) || (complain & tf_any_viable)
      || !cxc_facts::capture_decision (loc))
    return;
  const int saved = errno;
  json::object item;
  item.set_string ("kind", "resolution");
  item.set_string ("callKind", method ? "member" : "function");
  item.set_string ("outcome", winner ? "selected" : viable ? "ambiguous"
                   : "no-viable-candidate");
  // Viable candidates that lost the comparison remain viable. Their
  // conversion ranks alone need not determine the language tie-break.
  auto entries = new json::array;
  // tourney moves the winning node ahead of the old head. The original
  // head alone would silently lose the winner when it began in the middle.
  for (auto c = winner ? winner : all; c; c = c->next)
    entries->append (candidate (c, winner));
  item.set ("candidates", entries);
  cxc_facts::decision (item, loc);
  errno = saved;
}

} // namespace cxc_overload
