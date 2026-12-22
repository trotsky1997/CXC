/* SPDX-License-Identifier: GPL-3.0-or-later
   Checked integer intervals for portable mode. A parse-time obligation
   must be matched to a typed operation before genericization. Operations
   that disappeared, cannot be evaluated, or have an unsafe predecessor
   are rejected. No conclusion uses a sanitizer-generated comparison. */

namespace cx_check {

// Only count reachable sites that held on every fixed-point visit. These
// are portable arithmetic and bounds obligations, not whole-program claims.
struct proof_site { const char *property; location_t loc; };
static vector<proof_site> examples;
static unsigned long long bound_checks, division_checks, shift_checks, arithmetic_checks;
static constexpr unsigned site_limit = 32;

static void
proved (unsigned code, location_t loc)
{
  if (!report || !flag_cxc_portable)
    return;
  const char *property;
  switch (code)
    {
    case 3003: ++bound_checks; property = "bounds"; break;
    case 3005: ++division_checks; property = "division"; break;
    case 3007: ++shift_checks; property = "shift"; break;
    case 3008: ++arithmetic_checks; property = "arithmetic"; break;
    default: return;
    }
  if (examples.size () < site_limit)
    examples.push_back ({property, loc});
}

static void
proof_summary ()
{
  if (!flag_cxc_portable)
    return;
  fprintf (report, ",\"portableChecks\":{\"bounds\":%llu,\"division\":%llu,"
           "\"shift\":%llu,\"arithmetic\":%llu,\"examples\":[",
           bound_checks, division_checks, shift_checks, arithmetic_checks);
  bool comma = false;
  for (auto site : examples)
    {
      fprintf (report, "%s{\"operation\":\"%s\",\"use\":", comma ? "," : "", site.property);
      position (site.loc);
      fputc ('}', report);
      comma = true;
    }
  fputs ("]}", report);
}

struct obligation {
  location_t loc;
  unsigned code;
  const char *message;
  unsigned requested = 1;
  unsigned recorded = 0;
};

using proof_key = pair<location_t, unsigned>;
using obligations = map<proof_key, obligation>;
static map<unsigned, obligations> pending_proofs;

static location_t
anchor (location_t loc)
{
  // Preserve the actual macro token. Several operators can share one
  // invocation site and still have different operands.
  return loc > BUILTINS_LOCATION ? get_pure_location (line_table, loc) : loc;
}

static location_t
index_anchor (tree expr)
{
  for (unsigned depth = 0; expr && depth < 12; ++depth)
    {
      if (EXPR_P (expr) && EXPR_HAS_LOCATION (expr))
        return anchor (EXPR_LOCATION (expr));
      switch (TREE_CODE (expr))
        {
        case SAVE_EXPR: case NON_LVALUE_EXPR: case CONVERT_EXPR:
        case NOP_EXPR: case VIEW_CONVERT_EXPR: case PAREN_EXPR:
          expr = TREE_OPERAND (expr, 0);
          break;
        default:
          return UNKNOWN_LOCATION;
        }
    }
  return UNKNOWN_LOCATION;
}

static void
prove_later (location_t loc, tree_code operation, unsigned code,
             const char *message, tree subscript = NULL_TREE)
{
  tree f = current_function_decl;
  location_t key = subscript ? index_anchor (subscript) : anchor (loc);
  if (!f || key <= BUILTINS_LOCATION || !project (DECL_SOURCE_LOCATION (f))
      || (DECL_ARTIFICIAL (f) && !LAMBDA_FUNCTION_P (f)))
    {
      reject (loc, code, message);
      return;
    }
  auto &checks = pending_proofs[DECL_UID (f)];
  auto inserted = checks.emplace (proof_key{key, (unsigned)operation},
                                  obligation{loc, code, message});
  if (!inserted.second)
    ++inserted.first->second.requested;
}

static void
unmatched (const obligations &checks)
{
  for (const auto &entry : checks)
    {
      const auto &item = entry.second;
      if (item.recorded < item.requested)
        reject (item.loc, item.code, item.message);
    }
}

static void
finish_proofs ()
{
  for (const auto &entry : pending_proofs)
    unmatched (entry.second);
  pending_proofs.clear ();
}

// The target can be LLP64 or LP64. Keep the host proof type wider than
// all analyzed target integers. Products are checked even at that width.
__extension__ typedef __int128 bound;
struct interval {
  bound low = 0;
  bound high = 0;
  bool nonzero = false;
  bool not_minus_one = false;

  bool includes (bound n) const
  {
    return low <= n && n <= high && !(n == 0 && nonzero)
           && !(n == -1 && not_minus_one);
  }
  bool inside (interval t) const
  {
    return low >= t.low && high <= t.high;
  }
};
using facts = map<tree, interval>;

static bool
integer_width (tree type)
{
  return type && type != error_mark_node && INTEGRAL_TYPE_P (type)
         && TYPE_PRECISION (type) > 0 && TYPE_PRECISION (type) <= 64;
}

static interval
limits (tree type)
{
  unsigned width = TYPE_PRECISION (type);
  bound top = bound (1) << (width - !TYPE_UNSIGNED (type));
  return {TYPE_UNSIGNED (type) ? 0 : -top, top - 1};
}

static bool
literal (tree x, bound &out)
{
  if (!x || TREE_CODE (x) != INTEGER_CST || TREE_OVERFLOW (x))
    return false;
  if (tree_fits_shwi_p (x))
    out = tree_to_shwi (x);
  else if (tree_fits_uhwi_p (x))
    out = tree_to_uhwi (x);
  else
    return false;
  return true;
}

static bool
tracked_integer (tree x)
{
  return x && (VAR_P (x) || TREE_CODE (x) == PARM_DECL)
         && integer_width (TREE_TYPE (x))
         && !TREE_STATIC (x) && !DECL_EXTERNAL (x) && !TREE_THIS_VOLATILE (x)
         && !TYPE_VOLATILE (TREE_TYPE (x)) && !TREE_ADDRESSABLE (x)
         && !DECL_ARTIFICIAL (x);
}

// Only peel value-preserving promotions. In particular do not use a
// successful test on an unsigned narrowing cast to constrain its source.
static tree
guard_var (tree x)
{
  for (unsigned i = 0; x && i < 16; ++i)
    {
      if (tracked_integer (x))
        return x;
      switch (TREE_CODE (x))
        {
        case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
        case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
          {
            tree child = TREE_OPERAND (x, 0);
            if (!integer_width (TREE_TYPE (x)) || !integer_width (TREE_TYPE (child))
                || !limits (TREE_TYPE (child)).inside (limits (TREE_TYPE (x))))
              return NULL_TREE;
            x = child;
            break;
          }
        default:
          return NULL_TREE;
        }
    }
  return NULL_TREE;
}

static bool
compute (tree_code op, interval a, interval b, interval &result)
{
  switch (op)
    {
    case PLUS_EXPR: result = {a.low + b.low, a.high + b.high}; break;
    case MINUS_EXPR: result = {a.low - b.high, a.high - b.low}; break;
    case NEGATE_EXPR: result = {-a.high, -a.low}; break;
    case MULT_EXPR:
      {
        bound products[4];
        if (__builtin_mul_overflow (a.low, b.low, &products[0])
            || __builtin_mul_overflow (a.low, b.high, &products[1])
            || __builtin_mul_overflow (a.high, b.low, &products[2])
            || __builtin_mul_overflow (a.high, b.high, &products[3]))
          return false;
        result = {*std::min_element (products, products + 4),
                  *std::max_element (products, products + 4)};
        break;
      }
    default: return false;
    }
  return true;
}

struct evaluator {
  const facts &known;
  unsigned budget = 128;

  bool evaluate (tree x, interval &result, unsigned depth = 0)
  {
    if (!x || !budget || depth > 32 || !integer_width (TREE_TYPE (x)))
      return false;
    --budget;
    auto domain = limits (TREE_TYPE (x));
    bound n;
    if (literal (x, n))
      {
        result = {n, n};
        return result.inside (domain);
      }
    if (VAR_P (x) || TREE_CODE (x) == PARM_DECL)
      {
        auto found = known.find (x);
        result = found != known.end () && tracked_integer (x) ? found->second : domain;
        return true;
      }
    interval a, b;
    switch (TREE_CODE (x))
      {
      case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
      case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
        if (!evaluate (TREE_OPERAND (x, 0), a, depth + 1))
          return false;
        result = a.inside (domain) ? a : domain;
        return true;
      case PLUS_EXPR: case MULT_EXPR: case MINUS_EXPR: case NEGATE_EXPR:
        if (!evaluate (TREE_OPERAND (x, 0), a, depth + 1)
            || (TREE_CODE (x) != NEGATE_EXPR
                && !evaluate (TREE_OPERAND (x, 1), b, depth + 1))
            || !compute (TREE_CODE (x), a, b, result))
          return false;
        // A well-defined unsigned wrap need not retain any narrow bounds.
        if (!result.inside (domain))
          {
            if (!TYPE_UNSIGNED (TREE_TYPE (x)))
              return false;
            result = domain;
          }
        return true;
      default: return false;
      }
  }
};

// A source-level constant expression need not have been folded into a
// single INTEGER_CST here. For example, INT_MIN can be spelled -MAX-1.
static bool
constant_bound (tree x, bound &out)
{
  if (literal (x, out))
    return true;
  if (!x || !integer_width (TREE_TYPE (x)) || TREE_SIDE_EFFECTS (x))
    return false;
  const facts empty;
  interval value;
  if (!evaluator{empty}.evaluate (x, value) || value.low != value.high)
    return false;
  out = value.low;
  return true;
}

struct assumption {
  tree variable;
  tree_code comparison;
  bound value;
};

static bool
test_fact (tree x, assumption &yes, assumption &no)
{
  if (!x || !EXPR_P (x) || !EXPR_HAS_LOCATION (x))
    return false;
  tree_code code = TREE_CODE (x), reverse, negated;
  switch (code)
    {
    case LT_EXPR: case GT_EXPR: case LE_EXPR: case GE_EXPR:
    case EQ_EXPR: case NE_EXPR: break;
    default: return false;
    }
  tree left = TREE_OPERAND (x, 0), right = TREE_OPERAND (x, 1);
  bound n;
  tree variable = guard_var (left);
  if (!variable)
    {
      variable = guard_var (right);
      if (!variable || !constant_bound (left, n))
        return false;
      reverse = code == LT_EXPR ? GT_EXPR : code == LE_EXPR ? GE_EXPR :
                code == GT_EXPR ? LT_EXPR : code == GE_EXPR ? LE_EXPR : code;
      code = reverse;
    }
  else if (!constant_bound (right, n))
    return false;
  negated = code == LT_EXPR ? GE_EXPR : code == LE_EXPR ? GT_EXPR :
            code == GT_EXPR ? LE_EXPR : code == GE_EXPR ? LT_EXPR :
            code == EQ_EXPR ? NE_EXPR : EQ_EXPR;
  yes = {variable, code, n};
  no = {variable, negated, n};
  return true;
}

static void
constrain (facts &known, assumption item)
{
  tree key = item.variable;
  interval value = known.count (key) ? known.at (key) : limits (TREE_TYPE (key));
  auto n = item.value;
  switch (item.comparison)
    {
    case LT_EXPR: value.high = MIN (value.high, n - 1); break;
    case LE_EXPR: value.high = MIN (value.high, n); break;
    case GT_EXPR: value.low = MAX (value.low, n + 1); break;
    case GE_EXPR: value.low = MAX (value.low, n); break;
    case EQ_EXPR:
      if (!value.includes (n))
        return;
      value = {n, n};
      break;
    case NE_EXPR:
      if (n == value.low)
        ++value.low;
      if (n == value.high)
        --value.high;
      value.nonzero |= n == 0;
      value.not_minus_one |= n == -1;
      break;
    default: return;
    }
  if (value.low <= value.high)
    known[key] = value;
}

static bool
join_facts (facts &to, const facts &from, bool back_edge)
{
  bool changed = false;
  for (auto it = to.begin (); it != to.end ();)
    {
      auto other = from.find (it->first);
      if (other == from.end ())
        {
          it = to.erase (it);
          changed = true;
          continue;
        }
      auto &value = it->second;
      interval next = other->second;
      interval domain = limits (TREE_TYPE (it->first));
      // Widen only on a loop edge. Forward branch joins keep the hull.
      if (next.low < value.low)
        {
          value.low = back_edge ? domain.low : next.low;
          changed = true;
        }
      if (next.high > value.high)
        {
          value.high = back_edge ? domain.high : next.high;
          changed = true;
        }
      if (value.nonzero && next.includes (0))
        value.nonzero = false, changed = true;
      if (value.not_minus_one && next.includes (-1))
        value.not_minus_one = false, changed = true;
      ++it;
    }
  return changed;
}
} // namespace cx_check

namespace cx_check {


// Member receiver keys retain their complete direct-field expression.
// Invalidating the containing declaration must also drop every such fact.
static tree
extent_owner (tree object)
{
  for (unsigned depth = 0; object && depth < 16; ++depth)
    switch (TREE_CODE (object))
      {
      case VAR_DECL: case PARM_DECL:
        return object;
      case COMPONENT_REF: case INDIRECT_REF: case ADDR_EXPR:
      case SAVE_EXPR: case NON_LVALUE_EXPR: case NOP_EXPR:
      case VIEW_CONVERT_EXPR: case CONVERT_EXPR: case PAREN_EXPR:
        object = TREE_OPERAND (object, 0);
        break;
      default:
        return NULL_TREE;
      }
  return NULL_TREE;
}

// A capture is no larger than every receiver in upper_bounds. A direct
// size() (or min of the same receiver) is also equal to its sole bound.
struct size_capture {
  set<tree> upper_bounds;
  bool exact = false;

  bool mentions (tree variable) const
  {
    for (tree receiver : upper_bounds)
      if (extent_owner (receiver) == variable)
        return true;
    return false;
  }

  bool operator== (const size_capture &other) const
  {
    return exact == other.exact && upper_bounds == other.upper_bounds;
  }
};

// Dynamic bounds belong to exact declarations. A captured size is usable
// only while both its integer and its receiver retain their values. Calls
// with unknown effects drop the entire set, including snapshot relations.
struct extents {
  map<tree, bound> minimum;
  map<pair<tree, tree>, bound> below;
  map<tree, size_capture> snapshots;

  void forget (tree variable)
  {
    // A shared minimum depends on every participating receiver. Drop its
    // related facts together when either input or the captured copy changes.
    set<tree> affected{variable};
    for (auto it = snapshots.begin (); it != snapshots.end ();)
      if (it->first == variable || it->second.mentions (variable))
        {
          affected.insert (it->first);
          affected.insert (it->second.upper_bounds.begin (), it->second.upper_bounds.end ());
          it = snapshots.erase (it);
        }
      else
        ++it;
    for (auto it = minimum.begin (); it != minimum.end ();)
      if (affected.count (it->first) || extent_owner (it->first) == variable)
        it = minimum.erase (it);
      else
        ++it;
    for (auto it = below.begin (); it != below.end ();)
      if (affected.count (it->first.first) || affected.count (it->first.second)
          || extent_owner (it->first.first) == variable
          || extent_owner (it->first.second) == variable
          // Any write/lifetime event revokes projected index witnesses.
          // This conservatively covers writes through a different alias.
          || TREE_CODE (it->first.second) == COMPONENT_REF)
        it = below.erase (it);
      else
        ++it;
  }

  bool join (const extents &other)
  {
    bool changed = false;
    auto intersect = [&changed] (auto &values, const auto &incoming) {
      for (auto it = values.begin (); it != values.end ();)
        {
          auto known = incoming.find (it->first);
          if (known == incoming.end ())
            {
              it = values.erase (it);
              changed = true;
              continue;
            }
          if (it->second > known->second)
            {
              it->second = known->second;
              changed = true;
            }
          ++it;
        }
    };
    intersect (minimum, other.minimum);
    intersect (below, other.below);
    for (auto it = snapshots.begin (); it != snapshots.end ();)
      {
        auto incoming = other.snapshots.find (it->first);
        if (incoming == other.snapshots.end () || !(it->second == incoming->second))
          {
            it = snapshots.erase (it);
            changed = true;
          }
        else
          ++it;
      }
    return changed;
  }
};

struct extent_fact {
  tree object = NULL_TREE;
  tree index = NULL_TREE;
  bound floor = 0;
  bool snapshot = false;
  bool remaining = false;

  void apply (extents &current) const
  {
    set<tree> receivers{object};
    const size_capture *capture = nullptr;
    if (snapshot)
      {
        auto captured = current.snapshots.find (object);
        if (captured == current.snapshots.end ())
          return;
        capture = &captured->second;
        receivers.insert (capture->upper_bounds.begin (), capture->upper_bounds.end ());
      }
    if (remaining && index)
      {
        // index < one upper bound of min(a,b) does NOT prove index < min.
        // Only a live relation to the capture itself proves subtraction
        // nonwrapping, unless this capture equals its sole receiver size.
        bool nonwrapping = current.below.count ({object, index});
        if (!nonwrapping && capture && capture->exact)
          nonwrapping = current.below.count ({*capture->upper_bounds.begin (), index});
        if (!nonwrapping)
          return;
      }
    for (tree receiver : receivers)
      {
        if (index)
          {
            auto &margin = current.below[{receiver, index}];
            margin = MAX (margin, floor);
          }
        if (floor > 0)
          {
            auto &old = current.minimum[receiver];
            old = MAX (old, floor);
          }
      }
  }
};

// Defined with the exact typed member-path helpers after graph declarations.
static tree extent_index (tree expr);

// Only value-preserving conversions and an unsigned index plus a
// nonnegative constant are accepted. The bound relation was established
// in a domain that contains the sequence's size domain. A margin larger
// than the offset therefore also proves this addition cannot wrap.
static bool
offset_index (tree expr, tree &index, bound &offset)
{
  if ((index = extent_index (expr)))
    {
      offset = 0;
      return true;
    }
  for (unsigned depth = 0; expr && depth < 16; ++depth)
    {
      if (TREE_CODE (expr) == PLUS_EXPR)
        {
          tree left = TREE_OPERAND (expr, 0), right = TREE_OPERAND (expr, 1);
          if (!(index = extent_index (left)))
            std::swap (left, right), index = extent_index (left);
          return index && constant_bound (right, offset) && offset >= 0
                 && integer_width (TREE_TYPE (expr))
                 && TYPE_UNSIGNED (TREE_TYPE (expr))
                 && limits (TREE_TYPE (index)).low >= 0
                 && limits (TREE_TYPE (index)).inside (limits (TREE_TYPE (expr)));
        }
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
            break;
          }
        default: return false;
        }
    }
  return false;
}

struct element_check {
  tree object;
  tree index;
  bound fixed;

  bool valid (const extents &sizes, const facts &known) const
  {
    bound minimum = fixed;
    if (minimum < 0)
      {
        if (!object)
          return false;
        tree variable;
        bound offset;
        if (index && offset_index (index, variable, offset))
          {
            auto relation = sizes.below.find ({object, variable});
            if (relation != sizes.below.end () && relation->second > offset)
              return true;
          }
        auto found = sizes.minimum.find (object);
        minimum = found == sizes.minimum.end () ? 0 : found->second;
      }
    if (!index)
      return minimum > 0;
    interval value;
    return evaluator{known}.evaluate (index, value)
           && value.low >= 0 && value.high < minimum;
  }
};

struct numeric_check {
  tree expr;
  const obligation *rule;

  bool valid (const facts &known) const
  {
    evaluator eval{known};
    tree_code op = TREE_CODE (expr);
    tree left = TREE_OPERAND (expr, 0);
    interval a, b, result;
    if (op == ARRAY_REF)
      {
        tree array = TREE_TYPE (left);
        if (!array || TREE_CODE (array) != ARRAY_TYPE || !TYPE_DOMAIN (array))
          return false;
        bound last;
        return literal (TYPE_MAX_VALUE (TYPE_DOMAIN (array)), last)
               && eval.evaluate (TREE_OPERAND (expr, 1), a)
               && a.low >= 0 && a.high <= last;
      }
    tree type = TREE_TYPE (expr);
    if (!integer_width (type) || !eval.evaluate (left, a))
      return false;
    interval domain = limits (type);
    if (op == PREINCREMENT_EXPR || op == POSTINCREMENT_EXPR)
      return a.high < domain.high;
    if (op == PREDECREMENT_EXPR || op == POSTDECREMENT_EXPR)
      return a.low > domain.low;
    if (op != NEGATE_EXPR && !eval.evaluate (TREE_OPERAND (expr, 1), b))
      return false;
    if (op == TRUNC_DIV_EXPR || op == TRUNC_MOD_EXPR)
      return !b.includes (0) && (TYPE_UNSIGNED (type) || !b.includes (-1)
                                  || !a.includes (domain.low));
    if (op == LSHIFT_EXPR || op == RSHIFT_EXPR)
      return b.low >= 0 && b.high < TYPE_PRECISION (type);
    return compute (op, a, b, result) && result.inside (domain);
  }
};

static void
assign_fact (facts &known, tree v, tree expr)
{
  if (!v || !tracked_integer (v))
    return;
  interval next;
  evaluator eval{known};
  if (expr && eval.evaluate (expr, next) && next.inside (limits (TREE_TYPE (v))))
    known[v] = next;
  else
    known.erase (v);
}

static void
step_fact (facts &known, tree v, tree expr)
{
  if (!v || !tracked_integer (v))
    return;
  interval old, result;
  evaluator eval{known};
  if (expr && guard_var (TREE_OPERAND (expr, 0)) == v && eval.evaluate (v, old))
    {
      bool up = TREE_CODE (expr) == PREINCREMENT_EXPR || TREE_CODE (expr) == POSTINCREMENT_EXPR;
      if (compute (up ? PLUS_EXPR : MINUS_EXPR, old, {1, 1}, result)
          && result.inside (limits (TREE_TYPE (v))))
        {
          known[v] = result;
          return;
        }
    }
  known.erase (v);
}

} // namespace cx_check
