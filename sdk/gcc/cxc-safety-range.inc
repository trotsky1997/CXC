/* SPDX-License-Identifier: GPL-3.0-or-later
   Non-owning standard range types. Included inside namespace cx_check.
   An adaptor over an owning_view or an iota_view can be returned by
   value. An adaptor over a ref_view must keep the original loan. */

static bool
in_ranges (tree decl)
{
  if (!decl || !DECL_P (decl))
    return false;
  for (tree ns = decl_namespace_context (decl);
       ns && TREE_CODE (ns) == NAMESPACE_DECL && ns != global_namespace;
       ns = CP_DECL_CONTEXT (ns))
    if (!strcmp (name_of (ns), "ranges"))
      {
        tree parent = CP_DECL_CONTEXT (ns);
        while (parent && TREE_CODE (parent) == NAMESPACE_DECL
               && DECL_NAMESPACE_INLINE_P (parent))
          parent = CP_DECL_CONTEXT (parent);
        if (DECL_NAMESPACE_STD_P (parent))
          return true;
      }
  return false;
}

static bool
class_in_std (tree type)
{
  if (!type || !CLASS_TYPE_P (type))
    return false;
  type = TYPE_MAIN_VARIANT (type);
  return TYPE_NAME (type) && TREE_CODE (TYPE_NAME (type)) == TYPE_DECL
         && decl_in_std_namespace_p (TYPE_NAME (type));
}

static tree
specialization_args (tree type)
{
  if (!type || !CLASS_TYPE_P (type) || !CLASSTYPE_TEMPLATE_INFO (type))
    return NULL_TREE;
  tree args = CLASSTYPE_TI_ARGS (type);
  if (!args || TREE_CODE (args) != TREE_VEC || !TREE_VEC_LENGTH (args))
    return NULL_TREE;
  return INNERMOST_TEMPLATE_ARGS (args);
}

// A polymorphic allocator is a copied handle, not an owning allocation
// resource. Recognize its real SDK namespace/type, not a project lookalike.
static bool
in_sdk_pmr (tree decl)
{
  if (!decl || !DECL_P (decl)
      || !in_system_header_at (DECL_SOURCE_LOCATION (decl)))
    return false;
  tree ns = decl_namespace_context (decl);
  while (ns && TREE_CODE (ns) == NAMESPACE_DECL
         && DECL_NAMESPACE_INLINE_P (ns))
    ns = CP_DECL_CONTEXT (ns);
  if (!ns || TREE_CODE (ns) != NAMESPACE_DECL
      || strcmp (name_of (ns), "pmr"))
    return false;
  tree parent = CP_DECL_CONTEXT (ns);
  while (parent && TREE_CODE (parent) == NAMESPACE_DECL
         && DECL_NAMESPACE_INLINE_P (parent))
    parent = CP_DECL_CONTEXT (parent);
  return parent && DECL_NAMESPACE_STD_P (parent);
}

static bool
pmr_allocator (tree type)
{
  type = type && TYPE_P (type) ? non_reference (type) : NULL_TREE;
  return type && CLASS_TYPE_P (type)
         && !strcmp (type_name (type), "polymorphic_allocator")
         && in_sdk_pmr (TYPE_NAME (TYPE_MAIN_VARIANT (type)));
}

static bool
pmr_vector (tree type)
{
  type = type && TYPE_P (type) ? non_reference (type) : NULL_TREE;
  if (!class_in_std (type) || strcmp (type_name (type), "vector")
      || !in_system_header_at (DECL_SOURCE_LOCATION (TYPE_NAME (TYPE_MAIN_VARIANT (type)))))
    return false;
  tree args = specialization_args (type);
  return args && TREE_VEC_LENGTH (args) == 2
         && pmr_allocator (TREE_VEC_ELT (args, 1));
}

// Owning storage may contain a resource-bound vector; taking its data
// view keeps the owner itself alive, not only its allocation resource.
// Follow direct project fields conservatively, in a bounded walk.
static bool
pmr_storage (tree type, unsigned depth = 0)
{
  type = type && TYPE_P (type) ? non_reference (type) : NULL_TREE;
  if (!type || !CLASS_TYPE_P (type) || depth > 16)
    return false;
  if (pmr_vector (type))
    return true;
  tree name = TYPE_NAME (TYPE_MAIN_VARIANT (type));
  if (!name || !DECL_P (name) || in_system_header_at (DECL_SOURCE_LOCATION (name)))
    return false;
  for (tree field = TYPE_FIELDS (type); field; field = DECL_CHAIN (field))
    if (TREE_CODE (field) == FIELD_DECL && !DECL_ARTIFICIAL (field)
        && !TYPE_REF_P (TREE_TYPE (field))
        && pmr_storage (TREE_TYPE (field), depth + 1))
      return true;
  return false;
}

static bool
range_class (tree t)
{
  return t && TYPE_P (t) && CLASS_TYPE_P (t) && in_ranges (TYPE_NAME (TYPE_MAIN_VARIANT (t)));
}

static bool
iota_iterator (tree type)
{
  tree outer = TYPE_CONTEXT (type);
  return range_class (outer) && !strcmp (type_name (outer), "iota_view");
}

// Some iterators dereference through the parent adaptor itself. In
// particular a filter or transform iterator needs its predicate even
// when the range used to construct the view is still alive.
static bool
retains_parent (tree type, unsigned depth = 0)
{
  if (!type || depth > 32)
    return depth > 32;
  if (TREE_CODE (type) == TREE_VEC)
    {
      for (int i = 0; i < TREE_VEC_LENGTH (type); ++i)
        if (retains_parent (TREE_VEC_ELT (type, i), depth + 1))
          return true;
      return false;
    }
  if (TREE_CODE (type) == TYPE_ARGUMENT_PACK)
    return retains_parent (ARGUMENT_PACK_ARGS (type), depth + 1);
  if (!TYPE_P (type))
    return false;
  type = non_reference (type);
  if (!CLASS_TYPE_P (type))
    return false;
  const char *name = type_name (type);
  if (range_class (type))
    {
      if (one_of (name, {"_Iterator", "iterator", "_Sentinel", "sentinel"}))
        {
          tree outer = TYPE_CONTEXT (type);
          if (range_class (outer))
            return !one_of (type_name (outer), {"iota_view", "zip_view", "enumerate_view",
                                                "adjacent_view", "as_const_view", "as_rvalue_view"});
        }
      if (!strcmp (name, "subrange"))
        return retains_parent (specialization_args (type), depth + 1);
    }
  if (class_in_std (type)
      && one_of (name, {"counted_iterator", "reverse_iterator", "move_iterator",
                        "common_iterator", "move_sentinel"}))
    return retains_parent (specialization_args (type), depth + 1);
  return false;
}

static bool
range_instance (tree type)
{
  return type && range_class (non_reference (type))
         && !retains_parent (type);
}

// optional<T&> holds a reference independently of its own engagement.
// Rebinding the wrapper does not end the referred object's lifetime.
static tree
reference_optional (tree type)
{
  if (!class_in_std (type) || strcmp (type_name (type), "optional"))
    return NULL_TREE;
  tree args = specialization_args (type);
  tree item = args && TREE_VEC_LENGTH (args) == 1 ? TREE_VEC_ELT (args, 0) : NULL_TREE;
  return item && TYPE_P (item) && TYPE_REF_P (item) && !TYPE_REF_IS_RVALUE (item)
         ? TREE_TYPE (item) : NULL_TREE;
}

static bool
callable_view (tree type)
{
  return class_in_std (type) && !strcmp (type_name (type), "function_ref");
}

static bool
erased_callable (tree type)
{
  return type && class_in_std (type)
         && one_of (type_name (type), {"function", "move_only_function", "copyable_function"});
}

static bool
tuple_like_wrapper (tree type)
{
  return class_in_std (type)
         && one_of (type_name (type), {"pair", "tuple", "array", "optional",
                                       "expected", "unexpected", "variant", "_Binder"});
}

// Structs, captures and sum types can carry a loan even in a by-value
// parameter. Inspect the value representation of a project record, never
// the implementation fields of an owning library type. Use a bounded walk
// so nested tuples and repeated subobjects cannot expand exponentially.
struct borrow_query {
  bool captures_only;
  unsigned budget = 2048;
  // An asynchronous transfer also inspects the payloads of selected
  // owning SDK containers. Preserve ordinary borrow queries elsewhere.
  set<tree> *transferred = nullptr;
  bool inspect (tree type, unsigned depth, bool inside = false)
  {
    if (!type || type == error_mark_node)
      return false;
    if (!budget || depth > 48)
      return true;
    --budget;
    if (TREE_CODE (type) == TREE_VEC)
      {
        for (int i = 0; i < TREE_VEC_LENGTH (type); ++i)
          if (inspect (TREE_VEC_ELT (type, i), depth + 1, true))
            return true;
        return false;
      }
    if (TREE_CODE (type) == TYPE_ARGUMENT_PACK)
      return inspect (ARGUMENT_PACK_ARGS (type), depth + 1, true);
    if (!TYPE_P (type))
      return false;
    if (TYPE_REF_P (type))
      return !captures_only;
    if (TREE_CODE (type) == ARRAY_TYPE)
      return inside && inspect (TREE_TYPE (type), depth + 1, true);
    if (TYPE_PTR_P (type))
      return inside && !captures_only && !TYPE_PTRFN_P (type);
    type = TYPE_MAIN_VARIANT (type);
    if (!CLASS_TYPE_P (type))
      return false;
    const char *name = type_name (type);
    if (transferred && !transferred->insert (type).second)
      return false;
    if (LAMBDA_TYPE_P (type))
      {
        if (!captures_only && !transferred)
          return false;
        for (tree field = TYPE_FIELDS (type); field; field = DECL_CHAIN (field))
          if (TREE_CODE (field) == FIELD_DECL)
            {
              tree field_type = TREE_TYPE (field);
              if (transferred)
                {
                  if (inspect (field_type, depth + 1, true))
                    return true;
                  continue;
                }
              bool save = captures_only;
              captures_only = false;
              bool borrowed = inspect (field_type, depth + 1, true);
              captures_only = save;
              if (borrowed || inspect (field_type, depth + 1, true))
                return true;
            }
        return false;
      }
    if (pmr_allocator (type) || pmr_vector (type))
      return !captures_only;
    if (tuple_like_wrapper (type))
      return inspect (specialization_args (type), depth + 1);
    if (!strcmp (name, "__normal_iterator"))
      return !captures_only;
    if (transferred && class_in_std (type))
      {
        if (!strcmp (name, "initializer_list"))
          return true;
        // Owning a container does not extend the lifetime of storage
        // borrowed by an element, comparator or custom deleter.
        if (one_of (name, {"vector", "deque", "list", "forward_list", "set", "multiset",
                           "map", "multimap", "unordered_set", "unordered_multiset",
                           "unordered_map", "unordered_multimap", "queue", "priority_queue",
                           "stack", "unique_ptr", "shared_ptr", "weak_ptr"}))
          {
            tree args = specialization_args (type);
            return !args || inspect (args, depth + 1);
          }
      }
    if (class_in_std (type))
      return !captures_only
             && one_of (name, {"basic_string_view", "span", "reference_wrapper", "function_ref",
                               "reverse_iterator", "move_iterator", "counted_iterator",
                               "common_iterator", "move_sentinel", "_List_iterator",
                               "_List_const_iterator", "_Deque_iterator",
                               "_Rb_tree_iterator", "_Rb_tree_const_iterator",
                               "_Fwd_list_iterator", "_Fwd_list_const_iterator"});
    if (in_ranges (TYPE_NAME (type)))
      {
        if (one_of (name, {"ref_view", "subrange", "basic_istream_view"}))
          return !captures_only;
        if (!strcmp (name, "empty_view"))
          return false;
        if (one_of (name, {"owning_view", "iota_view", "single_view", "repeat_view"}))
          return transferred && inspect (specialization_args (type), depth + 1);
        if (one_of (name, {"_Iterator", "_Sentinel", "iterator", "sentinel"}))
          return !captures_only && !iota_iterator (type);
        // zip_view and cartesian_product_view store their bases in a pack.
        auto len = strlen (name);
        return len > 5 && !strcmp (name + len - 5, "_view")
               && inspect (specialization_args (type), depth + 1);
      }
    tree decl = TYPE_NAME (type);
    if (!decl || !DECL_P (decl) || in_system_header_at (DECL_SOURCE_LOCATION (decl)))
      return false;
    for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
      if (TREE_CODE (f) == FIELD_DECL && !DECL_ARTIFICIAL (f)
          && inspect (TREE_TYPE (f), depth + 1, true))
        return true;
    return false;
  }
};

static bool
payload_borrows (tree type)
{
  set<tree> seen;
  borrow_query payload{false};
  payload.transferred = &seen;
  return payload.inspect (type, 0, true);
}

static bool
borrowed_object (tree type)
{
  return borrow_query{false}.inspect (type, 0);
}

static bool
borrowed_element (tree type)
{
  return borrow_query{false}.inspect (type, 0, true);
}

static bool
captures_loan (tree type)
{
  return borrow_query{true}.inspect (type, 0);
}

// A pair or tuple may mix copied scalars with references. Do not associate
// the result with the storage of a scalar just because it was an lvalue.
static tree
tuple_elements (tree type)
{
  if (!tuple_like_wrapper (type) || !one_of (type_name (type), {"pair", "tuple"}))
    return NULL_TREE;
  tree args = specialization_args (type);
  if (args && TREE_VEC_LENGTH (args) == 1)
    {
      tree pack = TREE_VEC_ELT (args, 0);
      if (pack && TREE_CODE (pack) == TYPE_ARGUMENT_PACK)
        return ARGUMENT_PACK_ARGS (pack);
    }
  return args;
}

static bool
writable_loan (tree type)
{
  if (TYPE_REF_P (type))
    return !CP_TYPE_CONST_P (TREE_TYPE (type));
  if (!class_in_std (type)
      || !one_of (type_name (type), {"span", "reference_wrapper"}))
    return false;
  tree args = specialization_args (type);
  if (!args || !TREE_VEC_LENGTH (args))
    return false;
  tree element = TREE_VEC_ELT (args, 0);
  return element && TYPE_P (element) && !CP_TYPE_CONST_P (element);
}
