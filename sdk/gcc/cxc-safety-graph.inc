/* SPDX-License-Identifier: GPL-3.0-or-later
   Collect events on a typed control-flow graph while references, explicit
   moves and standard-library operations are still visible.  The same graph
   is available to -fsyntax-only. */
namespace cx_check {

enum class action {
  nop, start_uninit, read, assign, mutate, lend, consume, destroy, release,
  load, invalidate, require_value, require_error, prove_value, prove_empty,
  forget_value, abandon, part_read, part_write, escape, throw_alias, store,
  callback_save, callback_attach, callback_return, callback_send, exchange_refs, prove_math, refine,
  guard_size, element, unknown_sizes, require_payload, require_vacant, call_loans, attach, revoke, forget_indices
};
struct event {
  action what;
  tree value;
  location_t loc;
  HOST_WIDE_INT part = -1;
  tree expression = NULL_TREE;
  bool failed = false;
};
using live_set = set<tree>;
struct loan {
  live_set sources;
  location_t loc = UNKNOWN_LOCATION;
  bool writable = false;
  bool local_target = false;
};
struct loan_input {
  live_set sources;
  vector<tree> targets;
  bool writable;
  bool wrapper_alias = false;
};
// A call holds these lvalue references concurrently until it returns.
// Only explicit arguments participate. Retain their source sites for notes.
struct call_loan {
  tree value;
  tree field;
  location_t loc;
  bool writable;
};
struct step {
  event operation;
  vector<unsigned> successors;
  vector<unsigned> predecessors;
};
struct stamp {
  unsigned code;
  location_t cause;
};
// A presence witness identifies both the owner and the tested subobject.
// A path is interned inside one function and never becomes an ABI value.
constexpr HOST_WIDE_INT direct_slot = -1;
constexpr HOST_WIDE_INT unknown_slot = -2;
struct discriminants {
  map<pair<tree, HOST_WIDE_INT>, bool> known;

  bool holds (tree v, HOST_WIDE_INT slot, bool present) const
  {
    auto it = known.find ({v, slot});
    return it != known.end () && it->second == present;
  }

  void prove (tree v, HOST_WIDE_INT slot, bool value)
  {
    if (slot != unknown_slot)
      known[{v, slot}] = value;
  }

  void forget (tree v)
  {
    auto it = known.lower_bound ({v, direct_slot});
    while (it != known.end () && it->first.first == v)
      it = known.erase (it);
  }

  void change_parts (tree v, HOST_WIDE_INT slot, const set<HOST_WIDE_INT> &fields)
  {
    // Distinct non-reference fields of a record cannot alias. Unknown
    // indices or reference fields require dropping all projected facts.
    auto it = known.lower_bound ({v, 0});
    while (it != known.end () && it->first.first == v)
      if (slot != it->first.second && fields.count (slot) && fields.count (it->first.second))
        ++it;
      else
        it = known.erase (it);
  }

  void forget_indices ()
  {
    for (auto it = known.begin (); it != known.end ();)
      if (it->first.second > 0 && (it->first.second & 1))
        it = known.erase (it);
      else
        ++it;
  }

  bool join (const discriminants &incoming)
  {
    auto was = known.size ();
    for (auto it = known.begin (); it != known.end ();)
      if (!incoming.holds (it->first.first, it->first.second, it->second))
        it = known.erase (it);
      else
        ++it;
    return known.size () != was;
  }
};

struct state {
  // Flatten a binding at the point where it is evaluated. Later changes
  // to an intermediate view must leave copies of that view untouched.
  map<tree, loan> loans;
  map<tree, stamp> invalid;
  map<tree, int> callbacks;
  facts known;
  extents sizes;
  discriminants tags;
  map<tree, set<HOST_WIDE_INT> > initialized;
};

static bool
storage (tree v)
{
  return v && (TREE_CODE (v) == PARM_DECL || TREE_CODE (v) == VAR_DECL)
         && (!DECL_ARTIFICIAL (v)
             || (TREE_CODE (v) == PARM_DECL && DECL_NAME (v) == this_identifier))
         && value_type (v) && DECL_NAME (v);
}

static bool
local_storage (tree v)
{
  return storage (v) && TREE_CODE (v) == VAR_DECL && !TREE_STATIC (v)
         && !DECL_EXTERNAL (v) && DECL_FUNCTION_SCOPE_P (v);
}

#include "cxc-safety-range.inc"

static bool
view_type (tree t)
{
  return borrowed_object (t);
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
  type = TYPE_MAIN_VARIANT (non_reference (type));
  return CLASS_TYPE_P (type) && TYPE_NAME (type) && DECL_P (TYPE_NAME (type))
         && decl_in_std_namespace_p (TYPE_NAME (type));
}

// An exchange result is a distinct value. Use the typed call node as
// its identity so the old binding survives the following overwrite.
static tree
optional_exchange (tree call)
{
  tree fn = call_p (call) ? callee (call) : NULL_TREE;
  if (!fn || arg_count (call) != 2 || !decl_in_std_namespace_p (fn)
      || strcmp (name_of (fn), "exchange")
      || !in_system_header_at (DECL_SOURCE_LOCATION (fn))
      || !reference_optional (TREE_TYPE (TREE_TYPE (fn))))
    return NULL_TREE;
  // The selected exchange<T, U> fixes T. Its first argument may have
  // been lowered to a conditional pointer instead of a named slot.
  return strip (arg (call, 0));
}

static bool
source_alias (tree t)
{
  return storage (t) && (view_type (TREE_TYPE (t)) || TYPE_PTR_P (TREE_TYPE (t)));
}

// An optional bound to a local view or pointer borrows the storage of
// that view or pointer as well as the objects reached through it.
static bool
local_optional_target (tree item, tree v)
{
  if (!item || !source_alias (v) || TYPE_REF_P (TREE_TYPE (v))
      || (!local_storage (v) && TREE_CODE (v) != PARM_DECL))
    return false;
  tree type = value_type (v);
  if (same_type_ignoring_top_level_qualifiers_p (type, item))
    return true;
  if (!class_in_std (type) || strcmp (type_name (type), "optional"))
    return false;
  tree args = specialization_args (type);
  tree payload = args && TREE_VEC_LENGTH (args) == 1 ? TREE_VEC_ELT (args, 0) : NULL_TREE;
  return payload && TYPE_P (payload) && !TYPE_REF_P (payload)
         && same_type_ignoring_top_level_qualifiers_p (payload, item);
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
      // NRVO can append a write to an artificial cleanup flag after
      // initialization of the result slot. The returned object is on
      // the left of this compiler-generated comma, not the flag value.
      if (lhs && TREE_CODE (lhs) == INIT_EXPR
          && TREE_CODE (TREE_OPERAND (lhs, 0)) == RESULT_DECL)
        return lhs;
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

// Cpp2 is lowered to ISO C++. Recognize the actual class templates (including
// aliases), never a spelling in the input, a member name alone or a #line.
// A deferred storage object exists before the lifetime of its payload begins.
enum class wrapper { ordinary, deferred, output };

static wrapper
cpp2_wrapper (tree type)
{
  if (!type || type == error_mark_node)
    return wrapper::ordinary;
  type = TYPE_MAIN_VARIANT (non_reference (type));
  if (!CLASS_TYPE_P (type) || !CLASSTYPE_TEMPLATE_INFO (type))
    return wrapper::ordinary;
  const char *name = type_name (type);
  if (!one_of (name, {"out", "deferred_init"}))
    return wrapper::ordinary;
  tree impl = TYPE_CONTEXT (type);
  if (!impl || TREE_CODE (impl) != NAMESPACE_DECL || strcmp (name_of (impl), "impl"))
    return wrapper::ordinary;
  tree ns = CP_DECL_CONTEXT (impl);
  if (!ns || TREE_CODE (ns) != NAMESPACE_DECL || strcmp (name_of (ns), "cpp2")
      || CP_DECL_CONTEXT (ns) != global_namespace)
    return wrapper::ordinary;
  return !strcmp (name, "out") ? wrapper::output : wrapper::deferred;
}

// Only checked definitions provide a postcondition. An arbitrary declaration
// for a foreign function cannot establish initialization by its name alone.
static set<unsigned> checked_outputs;

// Resolve return contracts at the selected declaration. Attribute indexes
// count explicit parameters, whereas the typed call includes an implicit
// object for ordinary member functions.
static vector<unsigned>
call_sources (tree target)
{
  if (!target || DECL_CONSTRUCTOR_P (target))
    return {};
  auto indexes = contract (target);
  if (indexes.empty ())
    {
      auto found = returns_from.find (DECL_UID (target));
      if (found != returns_from.end ())
        indexes = found->second;
    }
  return indexes;
}

static bool
borrow_parameter (tree arg_type)
{
  return arg_type && (view_type (arg_type) || TYPE_PTR_P (arg_type));
}

static tree
parameter_type (tree f, unsigned index)
{
  tree parameters = TYPE_ARG_TYPES (TREE_TYPE (f));
  for (; parameters && index; --index)
    parameters = TREE_CHAIN (parameters);
  return parameters ? TREE_VALUE (parameters) : NULL_TREE;
}

// [meta.define.static] promotes the selected result to static storage.
// Only the SDK's immediate function templates have this contract. A
// project function with the same name or return type is an ordinary call.
static bool
static_promotion (tree fn)
{
  if (!fn || !DECL_IMMEDIATE_FUNCTION_P (fn) || !DECL_TEMPLATE_INFO (fn)
      || !DECL_TEMPLATE_INSTANTIATION (fn) || CP_DECL_CONTEXT (fn) != std_node
      || !in_system_header_at (DECL_SOURCE_LOCATION (fn)))
    return false;
  tree primary = DECL_TI_TEMPLATE (fn);
  if (!primary || TREE_CODE (primary) != TEMPLATE_DECL || !PRIMARY_TEMPLATE_P (primary)
      || CP_DECL_CONTEXT (primary) != std_node
      || !in_system_header_at (DECL_SOURCE_LOCATION (primary)))
    return false;
  tree param = parameter_type (fn, 0);
  tree result = TREE_TYPE (TREE_TYPE (fn));
  if (!param || !TYPE_REF_P (param) || !result || result == error_mark_node)
    return false;
  if (one_of (name_of (fn), {"define_static_string", "define_static_object"}))
    return TYPE_PTR_P (result) && CP_TYPE_CONST_P (TREE_TYPE (result));
  if (strcmp (name_of (fn), "define_static_array") || !class_in_std (result)
      || strcmp (type_name (result), "span") || !CLASSTYPE_TEMPLATE_INSTANTIATION (result))
    return false;
  tree args = specialization_args (result);
  tree item = args && TREE_VEC_LENGTH (args) == 2 ? TREE_VEC_ELT (args, 0) : NULL_TREE;
  return item && TYPE_P (item) && CP_TYPE_CONST_P (item);
}

// [mem.res.global] new_delete_resource has static storage duration.
// get_default_resource can be redirected to an arbitrary user resource.
static bool
pmr_resource_pointer (tree type)
{
  type = type && TYPE_P (type) ? non_reference (type) : NULL_TREE;
  tree item = type && TYPE_PTR_P (type) ? TREE_TYPE (type) : NULL_TREE;
  return item && CLASS_TYPE_P (item)
         && !strcmp (type_name (item), "memory_resource")
         && in_sdk_pmr (TYPE_NAME (TYPE_MAIN_VARIANT (item)));
}

static bool
pmr_static_resource (tree f, tree call)
{
  return f && !DECL_IOBJ_MEMBER_FUNCTION_P (f) && !arg_count (call)
         && in_sdk_pmr (f) && !strcmp (name_of (f), "new_delete_resource")
         && pmr_resource_pointer (TREE_TYPE (TREE_TYPE (f)));
}

// The selected SDK constructor determines which expected alternative is
// stored by value. An owning payload cannot retain the storage of its
// temporary argument. Unknown expected conversions still carry both loans.
static tree
expected_payload (tree ctor, tree product, unsigned &first)
{
  if (!ctor || !DECL_CONSTRUCTOR_P (ctor) || !class_in_std (product)
      || strcmp (type_name (product), "expected")
      || !in_system_header_at (DECL_SOURCE_LOCATION (ctor)))
    return NULL_TREE;
  tree elements = specialization_args (product);
  if (!elements || TREE_VEC_LENGTH (elements) != 2)
    return NULL_TREE;
  first = 1;
  tree input = parameter_type (ctor, 1);
  input = input ? non_reference (input) : NULL_TREE;
  if (class_in_std (input))
    {
      const char *name = type_name (input);
      if (!strcmp (name, "expected"))
        return NULL_TREE;
      if (!strcmp (name, "unexpected"))
        {
          tree args = specialization_args (input);
          return args && TREE_VEC_LENGTH (args) == 1
                 ? TREE_VEC_ELT (elements, 1) : NULL_TREE;
        }
      if (!strcmp (name, "unexpect_t"))
        {
          first = 2;
          return TREE_VEC_ELT (elements, 1);
        }
      if (!strcmp (name, "in_place_t"))
        first = 2;
    }
  return TREE_VEC_ELT (elements, 0);
}

struct provenance {
  live_set values;
  vector<tree> targets;

  // A callable with borrowed fields also has storage of its own.
  // Copying its fields' origins alone would lose that lifetime.
  tree target (tree v) const
  {
    return std::find (targets.begin (), targets.end (), v) == targets.end () ? NULL_TREE : v;
  }

  // This exact object is copied into a by-value destination. A reference
  // to the wrapper, or a nested unrelated conversion, keeps the old walk.
  tree expected_value_type = NULL_TREE;
  // A checked allocator copy/move retains its resource, not the handle's
  // temporary storage or the owning vector's element allocation.
  bool resource_snapshot = false;

  bool temporary = false;
  bool extended = false;
  bool needs_parent = false;
  bool exhausted = false;
  unsigned work = 0;

  void collect (tree x, unsigned depth = 0)
  {
    if (exhausted || !x)
      return;
    if (depth > 96 || ++work > 4096)
      {
        exhausted = true;
        return;
      }
    x = strip (x);
    if (!x)
      return;
    if (storage (x))
      {
        values.insert (x);
        if (pmr_storage (value_type (x)) && !resource_snapshot
            && !(expected_value_type && pmr_storage (expected_value_type)
                 && same_type_ignoring_top_level_qualifiers_p (
                     expected_value_type, value_type (x))))
          targets.push_back (x);
        return;
      }
    // A direct reference binding can extend a materialized local's
    // lifetime up to the reference's own scope, never past its return.
    if (VAR_P (x) && DECL_ARTIFICIAL (x) && DECL_FUNCTION_SCOPE_P (x)
        && !TREE_STATIC (x) && !DECL_EXTERNAL (x))
      {
        extended = true;
        return;
      }
    switch (TREE_CODE (x))
      {
      case COND_EXPR:
        collect (TREE_OPERAND (x, 1), depth + 1);
        collect (TREE_OPERAND (x, 2), depth + 1);
        break;
      case COMPOUND_EXPR: case INIT_EXPR: case MODIFY_EXPR:
        collect (result_expression (x), depth + 1);
        break;
      case TARGET_EXPR:
        {
          tree t = value_type (x);
          if (t && ((!view_type (t) && !TYPE_PTR_P (t))
                    || (needs_parent && range_instance (t))))
            temporary = true;
          collect (TARGET_EXPR_INITIAL (x), depth + 1);
          break;
        }
      case CONSTRUCTOR:
        {
          unsigned HOST_WIDE_INT index;
          tree field, element;
          FOR_EACH_CONSTRUCTOR_ELT (CONSTRUCTOR_ELTS (x), index, field, element)
            {
              tree type = TREE_TYPE (x);
              tree part = field && TREE_CODE (field) == FIELD_DECL ? TREE_TYPE (field)
                          : type && TREE_CODE (type) == ARRAY_TYPE ? TREE_TYPE (type)
                          : NULL_TREE;
              if (!part || borrowed_element (part))
                collect (element, depth + 1);
            }
          break;
        }
      case CALL_EXPR: case AGGR_INIT_EXPR:
        {
          tree f = callee (x);
          // Stop return provenance only. visit_call still analyzes the
          // input expressions and enforces their independent obligations.
          if (arg_count (x) == 1 && static_promotion (f))
            break;
          if (pmr_static_resource (f, x))
            break;
          // A resource obtained from an opaque factory has no established
          // lifetime; the current default can be replaced by user code.
          if (resource_snapshot && f && !DECL_CONSTRUCTOR_P (f)
              && pmr_resource_pointer (TREE_TYPE (TREE_TYPE (f)))
              && arg_count (x) == 0)
            {
              exhausted = true;
              break;
            }
          if (f && DECL_CONSTRUCTOR_P (f)
              && in_system_header_at (DECL_SOURCE_LOCATION (f))
              && (pmr_allocator (DECL_CONTEXT (f)) || pmr_vector (DECL_CONTEXT (f))))
            {
              tree product = DECL_CONTEXT (f);
              int source = -1;
              for (int i = 1; i < arg_count (x); ++i)
                {
                  tree param = parameter_type (f, i);
                  if (pmr_allocator (param)
                      || (pmr_allocator (product) && pmr_resource_pointer (param)))
                    source = i;
                }
              if (source < 0 && pmr_vector (product))
                {
                  // The ordinary vector move transfers its allocator;
                  // copying without an explicit allocator can select the
                  // current default resource instead.
                  tree param = parameter_type (f, 1);
                  if (arg_count (x) == 2 && param && TYPE_REF_P (param)
                      && TYPE_REF_IS_RVALUE (param) && pmr_vector (param))
                    source = 1;
                }
              if (source < 0)
                exhausted = true;
              else
                {
                  bool saved = resource_snapshot;
                  resource_snapshot = true;
                  collect (arg (x, source), depth + 1);
                  resource_snapshot = saved;
                }
              break;
            }
          if (f && DECL_IOBJ_MEMBER_FUNCTION_P (f) && arg_count (x) == 1
              && pmr_vector (DECL_CONTEXT (f))
              && pmr_allocator (TREE_TYPE (TREE_TYPE (f)))
              && !strcmp (name_of (f), "get_allocator")
              && in_system_header_at (DECL_SOURCE_LOCATION (f)))
            {
              bool saved = resource_snapshot;
              resource_snapshot = true;
              collect (arg (x, 0), depth + 1);
              resource_snapshot = saved;
              break;
            }

          // [func.wrap.ref.ctor] copies a function pointer or a lone
          // constant wrapper. Object binding borrows the last argument,
          // including the two-operand constant-wrapper constructors.
          if (f && DECL_CONSTRUCTOR_P (f) && callable_view (DECL_CONTEXT (f)))
            {
              int last = arg_count (x) - 1;
              tree param = last > 0 ? parameter_type (f, last) : NULL_TREE;
              if (!param || last > 2)
                exhausted = true;
              else if (last == 2 || TYPE_REF_P (param))
                {
                  tree input = strip (arg (x, last));
                  tree type = value_type (input);
                  if (input && TREE_CODE (input) == TARGET_EXPR && type
                      && !TYPE_PTR_P (type) && !callable_view (type))
                    temporary = true;
                  if (storage (input) && !TYPE_REF_P (TREE_TYPE (input))
                      && !TYPE_PTR_P (type) && !callable_view (type)
                      && (local_storage (input) || TREE_CODE (input) == PARM_DECL))
                    targets.push_back (input);
                  collect (arg (x, last), depth + 1);
                }
              break;
            }
          if (optional_exchange (x))
            {
              values.insert (x);
              break;
            }
          // The result of optional<T&>::emplace designates the new
          // referent. In particular the wrapper can be a temporary.
          if (f && DECL_IOBJ_MEMBER_FUNCTION_P (f) && arg_count (x) == 2
              && !strcmp (name_of (f), "emplace") && reference_optional (DECL_CONTEXT (f))
              && in_system_header_at (DECL_SOURCE_LOCATION (f)))
            {
              collect (arg (x, 1), depth + 1);
              break;
            }
          auto indexes = call_sources (f);
          tree product = f && DECL_CONSTRUCTOR_P (f) ? DECL_CONTEXT (f) :
                         f ? non_reference (TREE_TYPE (TREE_TYPE (f))) : NULL_TREE;
          unsigned first = 1;
          tree payload = expected_value_type && product
                         && same_type_ignoring_top_level_qualifiers_p (expected_value_type, product)
                         ? expected_payload (f, product, first) : NULL_TREE;
          if (payload)
            {
              // Inspect retained loans, including container payloads, rather
              // than the lifetime of a discarded unexpected/tag wrapper.
              // visit_call still checks every argument independently.
              if (payload_borrows (payload))
                for (unsigned i = first; i < unsigned (arg_count (x)); ++i)
                  collect (arg (x, i), depth + 1);
            }
          else if (!indexes.empty ())
            {
              for (unsigned i : indexes)
                {
                  // Zero is internal to inference and denotes the object.
                  unsigned index = i ? i - 1 + !!DECL_IOBJ_MEMBER_FUNCTION_P (f) : 0;
                  tree a = arg (x, index);
                  if (!a || !borrow_parameter (parameter_type (f, index)))
                    exhausted = true;
                  else
                    collect (a, depth + 1);
                }
            }
          else if (f && tuple_like_wrapper (product) && borrowed_object (product)
                   && (DECL_CONSTRUCTOR_P (f)
                       || (decl_in_std_namespace_p (f)
                           && one_of (name_of (f), {"tie", "make_pair", "make_tuple",
                                                    "forward_as_tuple", "make_optional",
                                                    "bind_front", "bind_back"}))))
            {
              int first = DECL_CONSTRUCTOR_P (f) ? 1 : 0;
              tree elements = tuple_elements (product);
              if (elements && TREE_VEC_LENGTH (elements) != arg_count (x) - first)
                elements = NULL_TREE;
              for (int i = first; i < arg_count (x); ++i)
                if (!elements || borrowed_element (TREE_VEC_ELT (elements, i - first)))
                  collect (arg (x, i), depth + 1);
            }
          else if (f && in_ranges (f) && !DECL_CONSTRUCTOR_P (f)
                   && !DECL_CONV_FN_P (f)
                   && (DECL_OVERLOADED_OPERATOR_IS (f, CALL_EXPR)
                       || DECL_OVERLOADED_OPERATOR_IS (f, BIT_IOR_EXPR))
                   && borrow_parameter (TREE_TYPE (TREE_TYPE (f))))
            {
              // Ranges customization points have an implicit, usually
              // stateless, receiver. Track the range inputs themselves.
              int first = DECL_IOBJ_MEMBER_FUNCTION_P (f) ? 1 : 0;
              tree result = non_reference (TREE_TYPE (TREE_TYPE (f)));
              const char *name = type_name (result);
              bool multi = one_of (name, {"zip_view", "zip_transform_view", "concat_view",
                                          "cartesian_product_view", "join_with_view"});
              if (!strcmp (name, "zip_transform_view") && first)
                ++first;
              for (int i = first; i < arg_count (x); ++i)
                {
                  collect (arg (x, i), depth + 1);
                  if (!multi)
                    break;
                }
            }
          else if (f && !DECL_CONSTRUCTOR_P (f)
                   && borrow_parameter (TREE_TYPE (TREE_TYPE (f)))
                   && (!decl_in_std_namespace_p (f)
                       || one_of (name_of (f), {"min", "max", "clamp"})))
            {
              // A captureless lambda has no implicit object storage
              // accessible to the body. Its explicit arguments (including
              // any explicit object parameter) still carry their lifetimes.
              tree closure = DECL_IOBJ_MEMBER_FUNCTION_P (f) && LAMBDA_FUNCTION_P (f)
                             ? CLASSTYPE_LAMBDA_EXPR (CP_DECL_CONTEXT (f)) : NULL_TREE;
              bool stateless = closure && TREE_CODE (closure) == LAMBDA_EXPR
                               && LAMBDA_EXPR_DEFAULT_CAPTURE_MODE (closure) == CPLD_NONE
                               && !LAMBDA_EXPR_CAPTURE_LIST (closure);
              tree params = TYPE_ARG_TYPES (TREE_TYPE (f));
              for (int i = 0; params && i < arg_count (x); ++i, params = TREE_CHAIN (params))
                if ((i || !stateless) && borrow_parameter (TREE_VALUE (params)))
                  collect (arg (x, i), depth + 1);
            }
          else
            collect (arg (x, f && DECL_CONSTRUCTOR_P (f) ? 1 : 0), depth + 1);
          break;
        }
      case COMPONENT_REF: case ARRAY_REF: case MEM_REF: case POINTER_PLUS_EXPR:
        collect (TREE_OPERAND (x, 0), depth + 1);
        break;
      default:
        break;
      }
  }
};

// Preserve a reference-capturing callable's obligations when a
// std::function constructor erases its type. The copy source is resolved
// at the assignment site, after the control-flow merge.
struct callback {
  tree source = NULL_TREE;
  bool borrowed = false;
  int level = 0;
};

// A lambda can copy an erased callback or another closure carrying it.
// Only by-value fields need this extra state. Reference fields are already
// subject to the direct capture rule.
static bool
callback_carrier (tree type)
{
  if (erased_callable (type))
    return true;
  if (!type || !CLASS_TYPE_P (type) || !LAMBDA_TYPE_P (type))
    return false;
  for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
    if (TREE_CODE (f) == FIELD_DECL)
      {
        tree part = TREE_TYPE (f);
        if (erased_callable (part) || (CLASS_TYPE_P (part) && LAMBDA_TYPE_P (part)))
          return true;
      }
  return false;
}

// Creating a closure in a nested branch does not shorten the life of
// an enclosing variable. For plain reference captures, use the actual
// declarations. Keep the lexical fallback for computed or mixed captures.
static bool
reference_captures (tree type, int level, vector<callback> &out, unsigned &budget)
{
  if (!LAMBDA_TYPE_P (type))
    return false;
  tree closure = CLASSTYPE_LAMBDA_EXPR (type);
  if (!closure || TREE_CODE (closure) != LAMBDA_EXPR)
    return false;
  tree first = LAMBDA_EXPR_CAPTURE_LIST (closure);
  for (tree c = first; c; c = TREE_CHAIN (c))
    {
      if (!budget)
        return false;
      --budget;
      tree field = TREE_PURPOSE (c);
      tree v = strip (TREE_VALUE (c));
      if (!field || TREE_CODE (field) != FIELD_DECL || !TYPE_REF_P (TREE_TYPE (field))
          || !storage (v) || TYPE_REF_P (TREE_TYPE (v))
          || (!local_storage (v) && TREE_CODE (v) != PARM_DECL)
          || !same_type_ignoring_top_level_qualifiers_p (value_type (v),
                                                         TREE_TYPE (TREE_TYPE (field))))
        return false;
    }
  for (tree c = first; c; c = TREE_CHAIN (c))
    {
      tree v = strip (TREE_VALUE (c));
      out.push_back ({v, true, TREE_CODE (v) == PARM_DECL ? 1 : level});
    }
  return first != NULL_TREE;
}

static void
callback_sources (tree x, int level, vector<callback> &out, unsigned &budget)
{
  while (x)
    {
      if (!budget)
        {
          out.push_back ({NULL_TREE, true, level});
          return;
        }
      --budget;
      x = strip (x);
      if (!x)
        break;
      tree type = value_type (x);
      if (type && CLASS_TYPE_P (type) && payload_borrows (type))
        {
          if (!reference_captures (type, level, out, budget))
            out.push_back ({subject (x), true, level});
          return;
        }
      if (TREE_CODE (x) == TARGET_EXPR)
        x = TARGET_EXPR_INITIAL (x);
      else if (TREE_CODE (x) == COMPOUND_EXPR)
        x = result_expression (x);
      else if (TREE_CODE (x) == COND_EXPR)
        {
          callback_sources (TREE_OPERAND (x, 1), level, out, budget);
          x = TREE_OPERAND (x, 2);
        }
      else if (TREE_CODE (x) == CONSTRUCTOR && callback_carrier (type))
        {
          unsigned HOST_WIDE_INT index;
          tree field, value;
          FOR_EACH_CONSTRUCTOR_ELT (CONSTRUCTOR_ELTS (x), index, field, value)
            if (field && TREE_CODE (field) == FIELD_DECL && callback_carrier (TREE_TYPE (field)))
              {
                callback_sources (value, level, out, budget);
                if (!budget)
                  {
                    out.push_back ({NULL_TREE, true, level});
                    break;
                  }
              }
          return;
        }
      else if (call_p (x) && callee (x) && DECL_CONSTRUCTOR_P (callee (x))
               && callback_carrier (DECL_CONTEXT (callee (x))))
        x = arg (x, 1);
      else if (call_p (x) && callee (x) && decl_in_std_namespace_p (callee (x))
               && one_of (name_of (callee (x)), {"move", "forward", "as_const"}))
        x = arg (x, 0);
      else
        {
          if (tree source = subject (x))
            out.push_back ({source, false, level});
          return;
        }
    }
}

static vector<callback>
callback_inputs (tree x, int level)
{
  vector<callback> inputs;
  unsigned budget = 128;
  callback_sources (x, level, inputs, budget);
  return inputs;
}

struct graph {
  tree fn;
  vector<step> code;
  vector<loan_input> bindings;
  vector<vector<call_loan> > call_arguments;
  vector<vector<callback> > erased;
  vector<unsigned> tail;
  vector<unsigned> cleanup_returns;
  map<tree, map<unsigned, live_set> > held_fields;
  map<tree, tree> optional_aliases;

  tree wrapper_slot (tree v) const
  {
    auto it = optional_aliases.find (v);
    return it == optional_aliases.end () ? v : it->second;
  }

  // A direct field has a separate engagement bit but shares the enclosing
  // aggregate's conservative set of sources. An indirect, reference or
  // computed field cannot identify a unique destination for an exchange.
  tree exchange_slot (tree x) const
  {
    tree v = wrapper_slot (x);
    if (!reference_optional (value_type (v)))
      return NULL_TREE;
    if (storage (v))
      return local_storage (v) && TYPE_REF_P (TREE_TYPE (v)) ? NULL_TREE : v;
    if (!v || TREE_CODE (v) != COMPONENT_REF || TREE_OPERAND (v, 2))
      return NULL_TREE;
    tree field = TREE_OPERAND (v, 1);
    tree root = strip (TREE_OPERAND (v, 0));
    return field && TREE_CODE (field) == FIELD_DECL && !TYPE_REF_P (TREE_TYPE (field))
           && local_storage (root) && !TYPE_REF_P (TREE_TYPE (root))
           && source_alias (root) && !class_in_std (value_type (root)) ? root : NULL_TREE;
  }

  map<vector<pair<unsigned, HOST_WIDE_INT> >, HOST_WIDE_INT> slots_tested;
  bool dynamic_tests = false;
  HOST_WIDE_INT tested_slot (tree x, tree &root);
  void tag (action op, tree root, location_t loc, HOST_WIDE_INT slot)
  {
    if (storage (root))
      {
        unsigned index = push (op, root, loc);
        code[index].operation.part = slot;
      }
  }
  set<HOST_WIDE_INT> independent_fields;
  unsigned active_cleanups = 0, expression_depth = 0;
  struct cleanup_edge {
    size_t thrown, broken, continued, returned;
    location_t loc;
    bool eh_only, can_throw;
    live_set writes;
  };
  vector<cleanup_edge> temporaries;
  cleanup_edge cleanup_at (tree call, location_t loc, bool eh_only);
  void finish_cleanup (const cleanup_edge &guard);
  void defer_temporary (tree value, location_t loc);
  vector<vector<unsigned> > breaks, continues, exceptions;
  struct dispatch { vector<unsigned> entry; bool has_default; };
  vector<dispatch> switches;
  map<tree, tree> slots;
  set<tree> exception_slots;
  map<tree, unsigned HOST_WIDE_INT> aggregates;
  vector<unsigned> declared_sources;
  vector<unsigned> observed_sources;
  vector<tree> output_parameters;
  set<tree> visited;
  set<tree> captured;
  map<tree, int> depth_of;
  int scope = 0;
  bool borrow_result;
  bool reachable = true;
  unsigned fuel = 200000;

  obligations checks;
  vector<numeric_check> arithmetic;
  vector<assumption> conditions;
  vector<extent_fact> size_facts;
  vector<element_check> accesses;
  void check_element (tree call, tree f, location_t loc);

  void assume_size (extent_fact fact, location_t loc)
  {
    if (fact.object)
      {
        unsigned at = push (action::guard_size, fact.object, loc);
        code[at].operation.part = size_facts.size ();
        size_facts.push_back (fact);
      }
  }

  void observe (tree t)
  {
    if (checks.empty () || !EXPR_P (t))
      return;
    tree_code op = TREE_CODE (t);
    location_t loc = op == ARRAY_REF ? index_anchor (TREE_OPERAND (t, 1))
                                     : anchor (EXPR_LOCATION (t));
    auto found = checks.find ({loc, (unsigned)op});
    if (found == checks.end ())
      return;
    ++found->second.recorded;
    unsigned site = push (action::prove_math, NULL_TREE, found->second.loc);
    code[site].operation.part = arithmetic.size ();
    arithmetic.push_back ({t, &found->second});
  }

  void assume (assumption fact, location_t loc)
  {
    unsigned site = push (action::refine, fact.variable, loc);
    code[site].operation.part = conditions.size ();
    conditions.push_back (fact);
  }

  graph (tree f) : fn (f)
  {
    auto pending = pending_proofs.find (DECL_UID (fn));
    if (pending != pending_proofs.end ())
      {
        checks.swap (pending->second);
        pending_proofs.erase (pending);
      }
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
          if (!borrow_result || i > argc
              || !borrow_parameter (parameter_type (fn, i - 1 + !!DECL_IOBJ_MEMBER_FUNCTION_P (fn))))
            reject (DECL_SOURCE_LOCATION (fn), 2011, "invalid borrowed return contract");
      }
    push (action::nop, NULL_TREE, DECL_SOURCE_LOCATION (fn));
    for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p))
      if (TREE_CODE (p) == PARM_DECL && !DECL_ARTIFICIAL (p)
          && !TYPE_REF_P (TREE_TYPE (p)) && cpp2_wrapper (TREE_TYPE (p)) == wrapper::output)
        output_parameters.push_back (p);
  }

  void normal_return (location_t loc)
  {
    // Exceptions do not publish an out postcondition.
    // An unnamed output has a contract too. emit() filters unnamed values,
    // so attach this check directly to each potentially reachable exit.
    for (tree p : output_parameters)
      push (action::require_payload, p, loc);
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

  void emit (action op, tree v, location_t loc, tree expression = NULL_TREE)
  {
    if (op == action::escape || op == action::throw_alias)
      v = wrapper_slot (v);
    if (storage (v) || ((op == action::escape || op == action::throw_alias)
                        && optional_exchange (v)))
      {
        unsigned site = push (op, v, loc);
        code[site].operation.expression = expression;
      }
  }

  void throwing ()
  {
    if (!exceptions.empty ())
      exceptions.back ().insert (exceptions.back ().end (), tail.begin (), tail.end ());
  }

  void handlers (tree block, location_t loc);

  void cleanup (tree stmt, location_t loc);

  void receiver_effect (tree target, tree object, location_t loc, live_set &writes);

  // An empty optional contains no loan. Preserve this as a binding so
  // a return of the wrapper cannot be mistaken for a borrow of its slot.
  void clear_reference (tree v, location_t loc)
  {
    unsigned site = push (action::lend, v, loc);
    code[site].operation.part = bindings.size ();
    bindings.push_back ({{}, {}, false});
    tag (action::prove_empty, v, loc, direct_slot);
  }

  void bind (tree v, tree x, location_t loc, bool attach = false, tree field = NULL_TREE)
  {
    if (!storage (v) || !x)
      return;
    tree type = TREE_TYPE (v);
    if (callback_carrier (value_type (v)))
      {
        unsigned site = push (attach ? action::callback_attach : action::callback_save, v, loc);
        code[site].operation.part = erased.size ();
        erased.push_back (callback_inputs (x, scope));
      }
    if (source_alias (v))
      {
        provenance info;
        if (!TYPE_REF_P (type) && !TYPE_PTR_P (type))
          info.expected_value_type = type;
        info.needs_parent = retains_parent (type);
        info.collect (x);
        if (info.exhausted)
          reject (loc, 2011, "unable to resolve the source of a borrow");
        if (info.temporary)
          reject (loc, 2004, "borrow would outlive a temporary owner");
        if (info.extended)
          info.values.insert (v);
        if (field)
          {
            auto &sources = held_fields[v][DECL_UID (field)];
            sources.insert (info.values.begin (), info.values.end ());
          }
        // An alias of the wrapper follows later rebindings, while a
        // copy of its value retains a snapshot of the current referent.
        bool wrapper_alias = false;
        if (!optional_aliases.empty ())
          {
            live_set normalized;
            for (tree source : info.values)
              normalized.insert (wrapper_slot (source));
            info.values.swap (normalized);
          }
        if (!attach && local_storage (v) && TYPE_REF_P (type)
            && reference_optional (value_type (v)) && storage (strip (x)))
          {
            tree source = wrapper_slot (strip (x));
            if (reference_optional (value_type (source)) && source != v)
              {
                optional_aliases[v] = source;
                wrapper_alias = true;
              }
          }
        if (tree item = reference_optional (value_type (v)))
          for (tree source : info.values)
            if (local_optional_target (item, source))
              info.targets.push_back (source);
        bool write = writable_loan (type);
        unsigned site = push (attach ? action::attach : action::lend, v, loc);
        code[site].operation.part = bindings.size ();
        bindings.push_back ({std::move (info.values), std::move (info.targets),
                             write, wrapper_alias});
        if (!attach && !wrapper_alias && reference_optional (value_type (v)))
          {
            // Copy a presence proof only for a whole optional of exactly
            // the same type. A nested optional can itself be the target.
            tree source = strip (x);
            if (source && TREE_CODE (source) == TARGET_EXPR)
              source = strip (TARGET_EXPR_INITIAL (source));
            tree ctor = call_p (source) ? callee (source) : NULL_TREE;
            if ((storage (source) || optional_exchange (source))
                && value_type (source)
                && same_type_ignoring_top_level_qualifiers_p (value_type (source), value_type (v)))
              code[site].operation.expression = wrapper_slot (source);
            else if (ctor && DECL_CONSTRUCTOR_P (ctor) && arg_count (source) == 2
                     && in_system_header_at (DECL_SOURCE_LOCATION (ctor))
                     && same_type_ignoring_top_level_qualifiers_p (DECL_CONTEXT (ctor),
                                                                  value_type (v)))
              {
                tree input = value_type (arg (source, 1));
                tree item = reference_optional (value_type (v));
                if (input && same_type_ignoring_top_level_qualifiers_p (input, item))
                  tag (action::prove_value, v, loc, direct_slot);
              }
          }
      }
    if (LAMBDA_TYPE_P (value_type (v)) && captures_reference (value_type (v)))
      captured.insert (v);
  }

  static bool captures_reference (tree type)
  {
    return captures_loan (type);
  }

  bool projection (tree x, location_t loc, bool write);
  bool array_slot (tree call, tree receiver, bool write, location_t loc);
  void check_destination (tree v, const live_set &roots, location_t loc);
  void returning (tree expr, location_t loc);
  void returned_source (tree source, location_t loc);
  void consume_argument (tree x, location_t loc);
  void visit_call (tree x, location_t loc);
  void visit (tree t, location_t loc);
  struct paths { vector<unsigned> yes, no; };
  paths predicate (tree test, location_t loc);
  void branch (tree test, tree yes, tree no, location_t loc);
  void loop (tree test, tree body, tree inc, bool after, location_t loc);
  void analyze ();
  void transfer (event &, state &, const live_set &);
};

} // namespace cx_check
