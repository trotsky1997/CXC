/* CXC. P2841R7 template template parameters. Included from GCC's C++ front end.
   SPDX-License-Identifier: GPL-3.0-or-later

   A parameter still uses TEMPLATE_TEMPLATE_PARM and a template declaration:
   scope, lowering, pack expansion, and canonical arguments use the ordinary
   representation. Bits 7 and 8 are available on TEMPLATE_DECL. A mention of
   a parameter is *not* a concept definition or a variable specialization.  */
enum class cxc_template_kind { type, variable, predicate };

static inline cxc_template_kind
cxc_template_category (const_tree t)
{
  if (t && TREE_CODE (t) == TEMPLATE_TEMPLATE_PARM)
    t = TYPE_STUB_DECL (t);
  if (t && DECL_TEMPLATE_TEMPLATE_PARM_P (t))
    {
      if (DECL_LANG_FLAG_7 (t))
        return cxc_template_kind::predicate;
      if (DECL_LANG_FLAG_8 (t))
        return cxc_template_kind::variable;
    }
  else if (t && TREE_CODE (t) == TEMPLATE_DECL && DECL_TEMPLATE_RESULT (t))
    {
      if (concept_definition_p (t))
        return cxc_template_kind::predicate;
      if (VAR_P (DECL_TEMPLATE_RESULT (t)))
        return cxc_template_kind::variable;
    }
  return cxc_template_kind::type;
}

static inline bool
cxc_value_ttp_p (const_tree t)
{
  return t && DECL_TEMPLATE_TEMPLATE_PARM_P (t)
    && (DECL_LANG_FLAG_7 (t) || DECL_LANG_FLAG_8 (t));
}

static inline bool
cxc_concept_ttp_p (const_tree t)
{
  return t && DECL_TEMPLATE_TEMPLATE_PARM_P (t) && DECL_LANG_FLAG_7 (t);
}

static inline tree
cxc_dependent_template_id (location_t loc, tree t, tree args)
{
  return build2_loc (loc, TEMPLATE_ID_EXPR,
                     cxc_concept_ttp_p (t) ? boolean_type_node : NULL_TREE,
                     t, args);
}

/* [temp.constr.normal] A logical fold over a concept pack expands
   pointwise. It must not also expand a different kind of pack.  */
static inline unsigned
cxc_constraint_pack_kinds (tree fold)
{
  if (cxx_dialect < cxx26 || !FOLD_EXPR_P (fold)
      || (FOLD_EXPR_OP (fold) != TRUTH_ANDIF_EXPR
          && FOLD_EXPR_OP (fold) != TRUTH_ORIF_EXPR))
    return 0;
  tree pack = FOLD_EXPR_PACK (fold);
  if (!pack || !PACK_EXPANSION_P (pack))
    return 0;
  unsigned kinds = 0;
  for (tree a = PACK_EXPANSION_PARAMETER_PACKS (pack); a; a = TREE_CHAIN (a))
    {
      tree p = TREE_VALUE (a);
      if (TREE_CODE (p) == TEMPLATE_TEMPLATE_PARM)
        p = TYPE_STUB_DECL (p);
      kinds |= cxc_concept_ttp_p (p) ? 1U : 2U;
    }
  return kinds;
}

static inline bool
cxc_concept_dependent_expr (tree t)
{
  if (!t || cxx_dialect < cxx26)
    return false;
  if (TREE_CODE (t) == TRUTH_ANDIF_EXPR || TREE_CODE (t) == TRUTH_ORIF_EXPR)
    return (cxc_concept_dependent_expr (TREE_OPERAND (t, 0))
            || cxc_concept_dependent_expr (TREE_OPERAND (t, 1)));
  if (FOLD_EXPR_P (t))
    return (cxc_constraint_pack_kinds (t) & 1)
      || (PACK_EXPANSION_P (FOLD_EXPR_PACK (t))
          && cxc_concept_dependent_expr (PACK_EXPANSION_PATTERN (FOLD_EXPR_PACK (t))));
  return TREE_CODE (t) == TEMPLATE_ID_EXPR
    && cxc_concept_ttp_p (TREE_OPERAND (t, 0));
}
