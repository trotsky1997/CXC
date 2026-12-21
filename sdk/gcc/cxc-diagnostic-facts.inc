// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled into cp/error.cc. This observes accepted diagnostics once,
// independently of text, SARIF, and the template backtrace display limit.
#include "cxc-diagnostic-api.inc"
#include "json.h"
#include "cpplib.h"
#include "diagnostics/metadata.h"
#include "cxc-diagnostic-sink.inc"

namespace cxc_facts {

witness *witness::active;
static FILE *output;
static unsigned ordinal;
static bool failed;
static FILE *decisions;
static unsigned decision_id;
static bool decision_failed;

static json::value *
point (location_t loc)
{
  if (loc <= BUILTINS_LOCATION)
    return new json::literal (json::JSON_NULL);
  location_t site = expansion_point_location (loc);
  expanded_location x = expand_location (site);
  if (!x.file || x.line <= 0)
    return new json::literal (json::JSON_NULL);
  auto result = new json::object;
  result->set_string ("file", x.file);
  result->set_integer ("line", x.line);
  result->set_integer ("column", x.column);
  result->set_string ("columnUnit", "byte");
  result->set_bool ("system", in_system_header_at (site));
  return result;
}

static bool
typed (tree t)
{
  return t && t != error_mark_node && TYPE_P (t);
}

// Use a separate printer so collecting facts cannot change the state of
// the diagnostic printers. Do not instantiate templates to collect data.
static void
spell (json::object &out, const char *field, tree t)
{
  if (!t || t == error_mark_node)
    return;
  cxx_pretty_printer pp;
  pp_translate_identifiers (&pp) = false;
  constexpr int flags = TFF_SCOPE | TFF_NO_TEMPLATE_BINDINGS;
  if (TYPE_P (t))
    dump_type (&pp, t, flags | TFF_CHASE_TYPEDEF);
  else if (DECL_P (t))
    dump_decl (&pp, t, flags | TFF_RETURN_TYPE);
  else if (TREE_CODE (t) == ATOMIC_CONSTR)
    pp_cxx_constraint (&pp, t);
  else
    dump_expr (&pp, t, flags);
  const char *text = pp_formatted_text (&pp);
  if (text && *text)
    out.set_string (field, text);
}

// Only report a copy constructor already present in the completed class.
// Its deletion is a property of the parameter type. It does not establish
// which operation failed inside a generic function.
static void
deleted_copy (json::object &out, tree type)
{
  type = TYPE_MAIN_VARIANT (type);
  if (!CLASS_TYPE_P (type) || !COMPLETE_TYPE_P (type))
    return;
  for (tree fn = TYPE_FIELDS (type); fn; fn = DECL_CHAIN (fn))
    if (TREE_CODE (fn) == FUNCTION_DECL && DECL_DELETED_FN (fn)
        && DECL_COPY_CONSTRUCTOR_P (fn))
      {
        auto item = new json::object;
        item->set_string ("kind", "deleted-copy");
        item->set ("declaration", point (DECL_SOURCE_LOCATION (fn)));
        spell (*item, "owner", type);
        spell (*item, "signature", fn);
        out.set ("deletedCopy", item);
        return;
      }
}

static void
parameters (json::object &out, tree fn)
{
  auto names = new json::array;
  auto details = new json::array;
  for (tree p = FUNCTION_FIRST_USER_PARMTYPE (fn);
       p && p != void_list_node && TREE_CODE (p) == TREE_LIST; p = TREE_CHAIN (p))
    {
      tree type = TREE_VALUE (p);
      if (!typed (type))
        break;
      cxx_pretty_printer pp;
      pp_translate_identifiers (&pp) = false;
      dump_type (&pp, type, TFF_SCOPE | TFF_CHASE_TYPEDEF | TFF_NO_TEMPLATE_BINDINGS);
      names->append (new json::string (pp_formatted_text (&pp)));
      auto detail = new json::object;
      const char *binding = "value";
      if (TYPE_REF_P (type) && typed (TREE_TYPE (type)))
        {
          tree target = TREE_TYPE (type);
          bool read_only = CP_TYPE_CONST_P (target);
          binding = TYPE_REF_IS_RVALUE (type) ? (read_only ? "const&&" : "&&")
                                               : (read_only ? "const&" : "&");
          spell (*detail, "referredType", target);
          if (read_only && !TYPE_REF_IS_RVALUE (type))
            deleted_copy (*detail, target);
        }
      detail->set_string ("binding", binding);
      details->append (detail);
    }
  out.set ("parameters", names);
  out.set ("parameterFacts", details);
}

static tree
subject (tree t)
{
  if (t && TREE_CODE (t) == TEMPLATE_DECL)
    return DECL_TEMPLATE_RESULT (t);
  return t;
}

static void
describe (json::object &out, tree t)
{
  t = subject (t);
  if (!t || t == error_mark_node)
    return;
  if (TYPE_P (t))
    {
      spell (out, "type", t);
      t = TYPE_NAME (t);
    }
  if (!t || !DECL_P (t))
    return;
  out.set ("declaration", point (DECL_SOURCE_LOCATION (t)));
  tree name = DECL_NAME (t);
  if (TREE_CODE (t) == FUNCTION_DECL && DECL_CONSTRUCTOR_P (t)
      && typed (DECL_CONTEXT (t)) && TYPE_NAME (DECL_CONTEXT (t))
      && TREE_CODE (TYPE_NAME (DECL_CONTEXT (t))) == TYPE_DECL)
    name = DECL_NAME (TYPE_NAME (DECL_CONTEXT (t)));
  if (name && TREE_CODE (name) == IDENTIFIER_NODE)
    out.set_string ("name", IDENTIFIER_POINTER (name));
  if (TREE_CODE (t) != FUNCTION_DECL || !typed (TREE_TYPE (t))
      || !FUNC_OR_METHOD_TYPE_P (TREE_TYPE (t)))
    return;
  tree owner = DECL_CONTEXT (t);
  if (typed (owner))
    spell (out, "owner", owner);
  spell (out, "signature", t);
  parameters (out, t);
}

static void
arguments (json::object &out, tree args)
{
  if (!args || TREE_CODE (args) != TREE_VEC)
    return;
  auto types = new json::array;
  for (int i = 0; i < TREE_VEC_LENGTH (args); ++i)
    {
      tree value = TREE_VEC_ELT (args, i);
      if (!typed (value))
        continue;
      auto item = new json::object;
      item->set_integer ("index", i);
      spell (*item, "type", value);
      types->append (item);
    }
  if (types->size ())
    out.set ("templateTypes", types);
  else
    delete types;
}

// A tinst_level has a request location but no source expressions. Preserve
// the original arguments of a resolved call before marking its callee used.
// Store only copied names and location IDs, never pointers into the GC heap.
struct argument
{
  location_t use, declaration;
  std::string name;
  bool read_only;
};

using key = std::pair<unsigned, location_t>;
using calls = std::map<key, std::vector<argument>>;
static calls *sites;

static location_t
site_location (location_t loc)
{
  if (loc <= BUILTINS_LOCATION)
    return UNKNOWN_LOCATION;
  return get_pure_location (line_table, expansion_point_location (loc));
}

void
remember (tree fn, const vec<tree, va_gc> *args, location_t loc)
{
  if (!sites || !fn || !vec_safe_length (args) || TREE_CODE (fn) != FUNCTION_DECL
      || !DECL_LANG_SPECIFIC (fn) || !DECL_TEMPLATE_INFO (fn))
    return;
  location_t site = site_location (loc);
  if (site == UNKNOWN_LOCATION || in_system_header_at (site))
    return;
  auto entry = sites->emplace (key (DECL_UID (fn), site), std::vector<argument> ());
  auto &saved = entry.first->second;
  if (!entry.second)
    {
      // An ambiguous match cannot support a claim about a source variable.
      saved.clear ();
      return;
    }
  for (tree expr : *args)
    {
      argument a = {UNKNOWN_LOCATION, UNKNOWN_LOCATION, {}, false};
      if (expr && expr != error_mark_node)
        {
          a.use = EXPR_LOCATION (expr);
          STRIP_ANY_LOCATION_WRAPPER (expr);
          if ((VAR_P (expr) || TREE_CODE (expr) == PARM_DECL)
              && !DECL_ARTIFICIAL (expr) && DECL_NAME (expr)
              && TREE_CODE (DECL_NAME (expr)) == IDENTIFIER_NODE)
            {
              a.name = IDENTIFIER_POINTER (DECL_NAME (expr));
              a.declaration = DECL_SOURCE_LOCATION (expr);
              tree type = TREE_TYPE (expr);
              if (typed (type) && TYPE_REF_P (type))
                type = TREE_TYPE (type);
              a.read_only = typed (type) && CP_TYPE_CONST_P (type);
            }
        }
      saved.push_back (std::move (a));
    }
}

static void
call_arguments (json::object &out, tree fn, location_t loc)
{
  if (!sites || !fn || TREE_CODE (fn) != FUNCTION_DECL)
    return;
  auto found = sites->find (key (DECL_UID (fn), site_location (loc)));
  if (found == sites->end () || found->second.empty ())
    return;
  auto values = new json::array;
  for (const argument &a : found->second)
    {
      auto item = new json::object;
      item->set ("location", point (a.use));
      if (!a.name.empty ())
        {
          item->set_string ("name", a.name.c_str ());
          item->set ("declaration", point (a.declaration));
          item->set_bool ("const", a.read_only);
        }
      values->append (item);
    }
  out.set ("arguments", values);
}

static json::array *
frames ()
{
  auto result = new json::array;
  for (const tinst_level *s = current_instantiation (); s; s = s->next)
    {
      auto item = new json::object;
      item->set ("location", point (s->locus));
      tree entity = s->tldcl, args = s->targs;
      // A split substitution list must remain split. get_node would
      // allocate a TREE_LIST and mutate the current instantiation.
      if (entity && TREE_CODE (entity) == TREE_LIST && !args)
        {
          args = TREE_VALUE (entity);
          entity = TREE_PURPOSE (entity);
        }
      item->set_bool ("substitution", s->list_p ());
      describe (*item, entity);
      if (!s->list_p ())
        call_arguments (*item, entity, s->locus);
      arguments (*item, args);
      result->append (item);
    }
  return result;
}

static void
concepts (json::object &out, tree constraint)
{
  if (!constraint || TREE_CODE (constraint) != ATOMIC_CONSTR)
    return;
  auto items = new json::array;
  for (tree c = CONSTR_CONTEXT (constraint); c && TREE_CODE (c) == TREE_LIST;
       c = TREE_CHAIN (c))
    {
      tree expr = TREE_VALUE (c);
      if (!expr || TREE_CODE (expr) != TEMPLATE_ID_EXPR)
        continue;
      tree tmpl = TREE_OPERAND (expr, 0);
      if (!tmpl || !DECL_P (tmpl) || !DECL_NAME (tmpl)
          || TREE_CODE (DECL_NAME (tmpl)) != IDENTIFIER_NODE)
        continue;
      auto item = new json::object;
      item->set_string ("name", IDENTIFIER_POINTER (DECL_NAME (tmpl)));
      item->set ("declaration", point (DECL_SOURCE_LOCATION (tmpl)));
      spell (*item, "expression", expr);
      items->append (item);
    }
  if (items->size ())
    out.set ("concepts", items);
  else
    delete items;
}

static json::array *
facts (location_t loc, diagnostics::kind level)
{
  auto result = new json::array;
  witness *w = witness::active;
  if (!w || w->observed)
    return result;
  bool note = w->reason == issue::constraint || w->reason == issue::failed_atom
              || w->reason == issue::invalid_requirement;
  if (note != (level == diagnostics::kind::note))
    return result;
  w->observed = true;
  auto item = new json::object;
  item->set ("location", point (loc));
  describe (*item, w->entity);
  arguments (*item, w->args);
  if (w->reason == issue::deleted)
    {
      tree fn = w->entity;
      bool copy = DECL_FUNCTION_MEMBER_P (fn)
                  && (DECL_CONSTRUCTOR_P (fn) || DECL_ASSIGNMENT_OPERATOR_P (fn))
                  && copy_fn_p (fn);
      item->set_string ("kind", copy ? "deleted-copy" : "deleted-function");
      item->set_bool ("constructor", DECL_CONSTRUCTOR_P (fn));
      item->set_bool ("assignment", DECL_ASSIGNMENT_OPERATOR_P (fn));
    }
  else if (w->reason == issue::conversion)
    {
      item->set_string ("kind", "conversion");
      if (typed (w->actual))
        spell (*item, "actualType", w->actual);
      if (typed (w->expected))
        spell (*item, "expectedType", w->expected);
    }
  else
    {
      item->set_string ("kind", "constraint");
      if (w->reason == issue::failed_atom)
        item->set_bool ("evaluatedTo", false);
      if (w->reason == issue::invalid_requirement)
        item->set_bool ("invalidRequirement", true);
      spell (*item, "expression", w->expression);
      concepts (*item, w->expression);
    }
  result->append (item);
  return result;
}

static const char *
severity (diagnostics::kind level)
{
  using diagnostics::kind;
  switch (level)
    {
    case kind::fatal: return "fatal";
    case kind::error:
    case kind::sorry:
    case kind::werror: return "error";
    case kind::warning:
    case kind::anachronism: return "warning";
    case kind::note: return "note";
    default: return nullptr;
    }
}

// GCC's JSON string printer leaves some C0 bytes, including the terminal
// ESC, unquoted. Escape them here without touching the live text sink.
// A host file name containing an invalid UTF-8 byte must not invalidate
// every other field of the JSON record. Substitute U+FFFD for such bytes.
static bool
write_event (FILE *stream, const json::object &item)
{
  pretty_printer pp;
  item.print (&pp, false);
  const char *start = pp_formatted_text (&pp);
  const char *end = start + strlen (start);
  for (const char *p = start; p < end; ++p)
    {
      unsigned char c = *p;
      if (c >= 0x20 && c < 0x80)
        continue;
      if (c >= 0xc2 && c <= 0xf4)
        {
          int n = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
          if (end - p >= n && cpp_valid_utf8_p (p, n))
            {
              p += n - 1;
              continue;
            }
        }
      fwrite (start, 1, p - start, stream);
      if (c < 0x20)
        fprintf (stream, "\\u%04x", (unsigned) c);
      else
        fputs ("\\ufffd", stream);
      start = p + 1;
    }
  fwrite (start, 1, end - start, stream);
  return fputc ('\n', stream) == EOF || fflush (stream) || ferror (stream);
}

static void
observe (const diagnostics::context &dc, const diagnostics::diagnostic_info &d,
         diagnostics::kind original, unsigned group_index,
         const diagnostics::cxc_event &event)
{
  const char *level = severity (d.m_kind);
  if (!level || &dc != global_dc || failed)
    return;
  int saved = errno;
  location_t loc = diagnostic_location (&d);
  json::object item;
  item.set_string ("schema", "cxc.diagnostic-facts.v1");
  item.set_string ("kind", "diagnostic");
  item.set_integer ("ordinal", ++ordinal);
  item.set_integer ("groupIndex", group_index);
  item.set_string ("severity", level);
  item.set ("location", point (loc));
  if (event.message)
    {
      item.set_string ("message", event.message);
      item.set_string ("messageSource", event.sarif ? "sarif" : "text");
    }
  if (loc > BUILTINS_LOCATION)
    {
      source_range range = get_range_from_loc (line_table, loc);
      item.set ("start", point (range.m_start));
      item.set ("end", point (range.m_finish));
      item.set_bool ("endInclusive", true);
    }
#ifndef ENABLE_NLS
  if (d.m_message.m_format_spec)
    item.set_string ("formatId", d.m_message.m_format_spec);
#endif
  if (d.m_metadata && d.m_metadata->get_cwe () > 0)
    item.set_integer ("cwe", d.m_metadata->get_cwe ());
  if (d.m_option_id.m_idx > 0)
    {
      item.set_integer ("optionId", d.m_option_id.m_idx);
      auto name = dc.get_option_name (d.m_option_id, original, d.m_kind);
      if (name.get ())
        item.set_string ("option", name.get ());
    }
  item.set ("instantiations", frames ());
  item.set ("facts", facts (loc, d.m_kind));
  failed = write_event (output, item);
  errno = saved;
}

// The lookup and the ranking records are different compiler events. Do
// not join them by spelling alone (a line can contain multiple calls).
static bool recording_decision;

bool
capture_decision (location_t loc)
{
  if (!decisions || decision_failed || recording_decision
      || loc <= BUILTINS_LOCATION || processing_template_decl
      || in_system_header_at (expansion_point_location (loc)))
    return false;
  recording_decision = true;
  return true;
}

void
describe_candidate (json::object &item, tree decl)
{
  if (!decl || decl == error_mark_node || !DECL_P (decl))
    return;
  tree fn = subject (decl);
  if (!fn || !DECL_P (fn))
    return;
  item.set ("declaration", point (DECL_SOURCE_LOCATION (fn)));
  tree id = DECL_NAME (fn);
  if (TREE_CODE (fn) == FUNCTION_DECL && DECL_CONSTRUCTOR_P (fn)
      && typed (DECL_CONTEXT (fn)) && TYPE_NAME (DECL_CONTEXT (fn))
      && TREE_CODE (TYPE_NAME (DECL_CONTEXT (fn))) == TYPE_DECL)
    id = DECL_NAME (TYPE_NAME (DECL_CONTEXT (fn)));
  if (id && TREE_CODE (id) == IDENTIFIER_NODE)
    item.set_string ("name", IDENTIFIER_POINTER (id));
  if (TREE_CODE (fn) != FUNCTION_DECL || !typed (TREE_TYPE (fn)))
    return;
  spell (item, "signature", fn);
  item.set_bool ("template", TREE_CODE (decl) == TEMPLATE_DECL
                 || (DECL_LANG_SPECIFIC (fn) && DECL_TEMPLATE_INFO (fn)));
  item.set_bool ("deleted", DECL_DELETED_FN (fn));
}

void
describe_conversion (json::object &item, tree from, tree to, location_t loc)
{
  if (from && !TYPE_P (from) && EXPR_P (from))
    from = TREE_TYPE (from);
  if (typed (from))
    spell (item, "actualType", from);
  if (typed (to))
    spell (item, "expectedType", to);
  item.set ("argumentLocation", point (loc));
}

void
decision (json::object &item, location_t loc)
{
  item.set_string ("schema", "cxc.overload.v1");
  item.set_integer ("event", ++decision_id);
  item.set ("location", point (loc));
  item.set ("instantiations", frames ());
  if (current_function_decl && TREE_CODE (current_function_decl) == FUNCTION_DECL)
    spell (item, "inFunction", current_function_decl);
  decision_failed = write_event (decisions, item);
  recording_decision = false;
}

static json::array *
lookup_results (tree fns)
{
  auto result = new json::array;
  if (fns && OVL_P (fns))
    for (lkp_iterator it (fns); it; ++it)
      {
        auto candidate = new json::object;
        describe_candidate (*candidate, *it);
        result->append (candidate);
      }
  return result;
}

void
adl (tree name, tree ordinary, tree found,
     const vec<tree, va_heap, vl_embed> *scopes)
{
  location_t loc = input_location;
  if (!name || TREE_CODE (name) != IDENTIFIER_NODE || !capture_decision (loc))
    return;
  const int saved = errno;
  json::object item;
  item.set_string ("kind", "lookup");
  item.set_string ("name", IDENTIFIER_POINTER (name));
  item.set ("ordinary", lookup_results (ordinary));
  item.set ("combined", lookup_results (found));
  // A searched namespace matters even when it contributed no candidate.
  // Never force module loading to re-query it for a negative result.
  auto searched = new json::array;
  for (unsigned n = scopes ? scopes->length () : 0; n--;)
    {
      tree scope = (*scopes)[n];
      if (TREE_CODE (scope) != NAMESPACE_DECL && !RECORD_OR_UNION_TYPE_P (scope))
        continue;
      auto entry = new json::object;
      if (TREE_CODE (scope) == NAMESPACE_DECL)
        {
          entry->set_string ("kind", "namespace");
          if (scope == global_namespace)
            entry->set_string ("name", "::");
          else
            spell (*entry, "name", scope);
        }
      else
        {
          entry->set_string ("kind", "class");
          spell (*entry, "name", scope);
          scope = TYPE_NAME (scope);
        }
      if (scope && DECL_P (scope))
        entry->set ("declaration", point (DECL_SOURCE_LOCATION (scope)));
      searched->append (entry);
    }
  item.set ("searched", searched);
  decision (item, loc);
  errno = saved;
}

void
init ()
{
  if (cxc_overload_report)
    {
      if (cxc_diagnostic_facts
          && !filename_cmp (cxc_overload_report, cxc_diagnostic_facts))
        fatal_error (UNKNOWN_LOCATION, "CXC reports need distinct output paths");
      decisions = fopen (cxc_overload_report, "wb");
      if (!decisions)
        fatal_error (UNKNOWN_LOCATION, "cannot open CXC overload report %qs: %m",
                     cxc_overload_report);
      decision_id = 0;
      decision_failed = false;
    }
  if (!cxc_diagnostic_facts)
    return;
  output = fopen (cxc_diagnostic_facts, "wb");
  if (!output)
    fatal_error (UNKNOWN_LOCATION, "cannot open CXC diagnostic facts %qs: %m",
                 cxc_diagnostic_facts);
  sites = new calls;
  ordinal = 0;
  failed = false;
  diagnostics::cxc_event::report = observe;
}

void
finish ()
{
  // Even a translation unit with no named calls must be distinguishable
  // from a missing, truncated or unsupported report.
  if (decisions && !decision_failed)
    {
      json::object end;
      end.set_string ("schema", "cxc.overload.v1");
      end.set_string ("kind", "end");
      end.set_integer ("events", decision_id);
      decision_failed = write_event (decisions, end);
    }
  if (decisions && (fclose (decisions) || decision_failed))
    fatal_error (UNKNOWN_LOCATION, "cannot write CXC overload report %qs",
                 cxc_overload_report);
  decisions = nullptr;
  if (!cxc_diagnostic_facts)
    return;
  diagnostics::cxc_event::report = nullptr;
  delete sites;
  sites = nullptr;
  if (output && (fclose (output) || failed))
    fatal_error (UNKNOWN_LOCATION, "cannot write CXC diagnostic facts %qs",
                 cxc_diagnostic_facts);
  output = nullptr;
}

} // namespace cxc_facts
