// SPDX-License-Identifier: GPL-3.0-or-later
// A witness exists only around a C++ diagnostic with known typed operands.
// Sinks can be disabled or duplicated and never own any of these trees.
#ifndef CXC_DIAGNOSTIC_API_INC
#define CXC_DIAGNOSTIC_API_INC

namespace cxc_facts {

void init ();
void finish ();
void remember (tree, const vec<tree, va_gc> *, location_t);
void adl (tree, tree, tree, const vec<tree, va_heap, vl_embed> *);

enum class issue { deleted, conversion, constraint, failed_atom, invalid_requirement };

struct witness
{
  issue reason;
  tree entity, actual, expected, expression, args;
  witness *previous;
  bool observed;
  static witness *active;

  witness (issue why, tree fn, tree from = NULL_TREE, tree to = NULL_TREE,
           tree expr = NULL_TREE, tree arguments = NULL_TREE)
    : reason (why), entity (fn), actual (from), expected (to), expression (expr),
      args (arguments), previous (nullptr), observed (false)
  {
    if (cxc_diagnostic_facts)
      {
        previous = active;
        active = this;
      }
  }

  ~witness ()
  {
    if (cxc_diagnostic_facts)
      active = previous;
  }

  witness (const witness &) = delete;
  witness &operator= (const witness &) = delete;
};

} // namespace cxc_facts

#endif
