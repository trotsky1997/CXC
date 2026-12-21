/* SPDX-License-Identifier: GPL-3.0-or-later
   CXC safety checks.  This is included by cp/decl.cc in the hosted frontend.
   All decisions use parser locations, instantiated types and resolved calls.
   Do not recover region or type identities by matching source text.  */
namespace cx_check {
using std::map;
using std::set;
using std::string;
using std::vector;
using std::pair;

struct region {
  unsigned function_id;
  location_t attribute;
  location_t start;
  location_t end;
  string capability;
};
static vector<region> blocks;
static set<pair<unsigned, location_t> > diagnosed;
static vector<string> legacy_roots;
static map<string, bool> legacy_files;
static FILE *report;
static unsigned functions;
static unsigned findings;
static unsigned grants;

static location_t
point (location_t where)
{
  if (where <= BUILTINS_LOCATION)
    return where;
  location_t loc = linemap_resolve_location (line_table, where,
                                            LRK_MACRO_EXPANSION_POINT, nullptr);
  return get_pure_location (line_table, loc);
}

static string
path_string (const char *filename)
{
  string path = filename ? filename : "";
  for (char &c : path)
    {
      if (c == '\\')
        c = '/';
#ifdef _WIN32
      if (c >= 'A' && c <= 'Z')
        c += 'a' - 'A';
#endif
    }
  return path;
}

static bool
legacy (location_t where)
{
  if (legacy_roots.empty ())
    return false;
  if (where <= BUILTINS_LOCATION)
    return false;
  const char *name = LOCATION_FILE (point (where));
  if (!name || !*name || *name == '<')
    return false;
  auto old = legacy_files.find (name);
  if (old != legacy_files.end ())
    return old->second;
  char *real = lrealpath (name);
  string f = path_string (real ? real : name);
  free (real);
  bool result = false;
  for (const string &root : legacy_roots)
    if (f.size () > root.size () && f.compare (0, root.size (), root) == 0
        && f[root.size ()] == '/')
      {
        result = true;
        break;
      }
  legacy_files.emplace (name, result);
  return result;
}

static bool
project (location_t loc)
{
  loc = point (loc);
  return loc > BUILTINS_LOCATION && !in_system_header_at (loc)
         && !legacy (loc);
}

static bool
checking (location_t loc)
{
  if (!flag_cxc_safety || cp_unevaluated_operand || !project (loc))
    return false;
  if (current_function_decl)
    {
      location_t f = DECL_SOURCE_LOCATION (current_function_decl);
      if (f > BUILTINS_LOCATION && !project (f))
        return false;
    }
  return true;
}

static void
quoted (const char *s)
{
  fputc ('"', report);
  for (; s && *s; ++s)
    {
      unsigned char ch = *s;
      if (ch == '"' || ch == '\\')
        fputc ('\\', report);
      if (ch < 32)
        fprintf (report, "\\u%04x", ch);
      else
        fputc (ch, report);
    }
  fputc ('"', report);
}

static void
position (location_t loc)
{
  expanded_location x = expand_location (point (loc));
  fputs ("{\"file\":", report);
  quoted (x.file);
  fprintf (report, ",\"line\":%d,\"column\":%d}", x.line, x.column);
}

static void
record (const char *kind, const char *category, location_t loc, location_t last)
{
  ++grants;
  if (!report)
    return;
  fputs ("{\"kind\":", report);
  quoted (kind);
  fputs (",\"category\":", report);
  quoted (category);
  fputs (",\"start\":", report);
  position (loc);
  fputs (",\"end\":", report);
  position (last);
  fputs ("}\n", report);
}

static void
reject (location_t loc, unsigned code, const char *message,
        location_t origin = UNKNOWN_LOCATION, location_t cause = UNKNOWN_LOCATION)
{
  if (!diagnosed.insert ({code, point (loc)}).second)
    return;
  ++findings;
  char id[24];
  snprintf (id, sizeof id, "[CX%u]", code);
  error_at (loc, "%s %s", id, message);
  if (origin)
    inform (origin, "value or borrow originates here");
  if (cause)
    inform (cause, "state changed here");
  if (report)
    {
      fprintf (report, "{\"kind\":\"diagnostic\",\"code\":\"CX%u\","
               "\"severity\":\"error\",\"message\":", code);
      quoted (message);
      fputs (",\"use\":", report);
      position (loc);
      if (origin)
        {
          fputs (",\"origin\":", report);
          position (origin);
        }
      if (cause)
        {
          fputs (",\"invalidation\":", report);
          position (cause);
        }
      fputs ("}\n", report);
      fflush (report);
    }
}

static unsigned
owner_id (tree decl)
{
  if (!decl)
    return 0;
  if (DECL_LANG_SPECIFIC (decl) && DECL_TEMPLATE_INFO (decl)
      && DECL_TI_TEMPLATE (decl) && TREE_CODE (DECL_TI_TEMPLATE (decl)) == TEMPLATE_DECL)
    decl = DECL_TEMPLATE_RESULT (DECL_TI_TEMPLATE (decl));
  return DECL_UID (decl);
}

static bool
permitted (location_t loc, const char *category)
{
  if (flag_cxc_safety >= 2)
    return false;
  const unsigned owner = owner_id (current_function_decl);
  const location_t p = point (loc);
  for (auto i = blocks.rbegin (); i != blocks.rend (); ++i)
    if (i->function_id == owner && i->start <= p && (!i->end || p <= i->end)
        && (i->capability == "*" || i->capability == category))
      return true;
  return false;
}

static void
require (location_t loc, const char *category, unsigned code,
         const char *message)
{
  if (!permitted (loc, category))
    reject (loc, code, message);
}

static string
capability (tree args, location_t loc)
{
  if (!args)
    {
      if (!flag_cxc_unsafe_categories)
        return "*";
      reject (loc, 1102, "specify a capability in [[cx::unsafe]]");
      return "";
    }
  if (TREE_CODE (args) == TREE_LIST && !TREE_CHAIN (args))
    {
      tree a = TREE_VALUE (args);
      if (a && TREE_CODE (a) == STRING_CST && TYPE_MAIN_VARIANT (TREE_TYPE (TREE_TYPE (a))) == char_type_node)
        {
          string name (TREE_STRING_POINTER (a), TREE_STRING_LENGTH (a) - 1);
          static const char *const allowed[] = {
            "allocation", "deallocation", "pointer_deref", "pointer_arithmetic",
            "cast", "raw_memory", "union", "asm", "variadic", "unsafe_call",
            "ffi", "indirect_call", "unchecked_index", "concurrency", "global",
            "lifetime", "unchecked_optional"
          };
          for (const char *known : allowed)
            if (name == known)
              return name;
        }
    }
  reject (loc, 1101, "unknown unsafe capability, expected one category string");
  return "";
}

static tree
attribute (tree *node, tree name, tree args, int, bool *ignore)
{
  tree fn = *node;
  if (TREE_CODE (fn) != FUNCTION_DECL)
    {
      *ignore = true;
      if (flag_cxc_safety)
        reject (input_location, 1103, "place this attribute on a function declaration");
      return NULL_TREE;
    }
  location_t loc = DECL_SOURCE_LOCATION (fn);
  if (flag_cxc_safety && project (loc) && is_attribute_p ("unsafe", name))
    {
      string cat = capability (args, loc);
      record ("function", cat.c_str (), loc, loc);
      if (flag_cxc_safety >= 2)
        reject (loc, 1100, "verified code cannot declare unsafe functions");
    }
  return NULL_TREE;
}

static const attribute_spec specs[] = {
  {"unsafe", 0, 1, true, false, false, false, attribute, NULL},
  {"returns_borrowed_from", 1, -1, true, false, false, false, attribute, NULL}
};

} // namespace cx_check

#include "cxc-safety-integer.inc"

extern const scoped_attribute_specs cxc_attribute_table = {
  "cx", {cx_check::specs}
};

void
cxc_safety_init ()
{
  using namespace cx_check;
  if (!flag_cxc_safety)
    {
      error ("CXC safety reports require strict or verified mode");
      return;
    }
  if (cxc_safety_report)
    {
      report = fopen (cxc_safety_report, "wb");
      if (!report)
        fatal_error (UNKNOWN_LOCATION, "cannot open CXC safety report %qs: %m", cxc_safety_report);
      fprintf (report, "{\"kind\":\"policy\",\"version\":1,\"mode\":%d,\"portable\":%s}\n",
               flag_cxc_safety, flag_cxc_portable ? "true" : "false");
    }
  if (cxc_legacy_roots)
    {
      FILE *fp = fopen (cxc_legacy_roots, "rb");
      if (!fp)
        fatal_error (UNKNOWN_LOCATION, "cannot load CXC legacy dependencies %qs: %m", cxc_legacy_roots);
      char line[32768];
      while (fgets (line, sizeof line, fp))
        {
          const size_t len = strcspn (line, "\r\n");
          if (!len || !line[len])
            fatal_error (UNKNOWN_LOCATION, "invalid dependency path in CXC policy");
          line[len] = 0;
          char *real = lrealpath (line);
          if (!real || !IS_ABSOLUTE_PATH (real))
            fatal_error (UNKNOWN_LOCATION, "unresolved CXC legacy dependency path");
          legacy_roots.push_back (path_string (real));
          free (real);
        }
      if (ferror (fp))
        fatal_error (UNKNOWN_LOCATION, "cannot read CXC dependency policy");
      fclose (fp);
      if (flag_cxc_safety >= 2 && !legacy_roots.empty ())
        error ("%s verified code cannot include legacy dependencies", "[CX1104]");
    }
  /* Enable the same lowering in syntax, debug and optimized builds.  These
     trap checks run before the optimizer makes use of UB assumptions.  */
  const unsigned checks = SANITIZE_SI_OVERFLOW | SANITIZE_DIVIDE
    | SANITIZE_SHIFT_EXPONENT | SANITIZE_VLA | SANITIZE_BOUNDS
    | SANITIZE_FLOAT_CAST | SANITIZE_NULL | SANITIZE_ALIGNMENT
    | SANITIZE_RETURN | SANITIZE_BOOL | SANITIZE_ENUM;
  flag_sanitize |= checks;
  flag_sanitize_trap |= checks;
  flag_sanitize_recover &= ~checks;
  flag_delete_null_pointer_checks = 0;
}

void
cxc_safety_finish ()
{
  using namespace cx_check;
  if (!flag_cxc_safety)
    return;
  finish_proofs ();
  /* A source coordinate reported as a different file can change its trust
     domain or attach a grant to the wrong source.  Verify original inputs. */
  if (line_table->seen_line_directive)
    reject (input_location, 1110, "line directives are outside the strict source subset");
  for (unsigned i = 1; i < LINEMAPS_ORDINARY_USED (line_table); ++i)
    {
      auto now = LINEMAPS_ORDINARY_MAP_AT (line_table, i);
      auto prev = LINEMAPS_ORDINARY_MAP_AT (line_table, i-1);
      if ((now->reason == LC_RENAME || now->reason == LC_RENAME_VERBATIM)
          && !LINEMAP_SYSP (prev) && LINEMAP_SYSP (now)
          && now->included_from == prev->included_from)
        reject (prev->start_location, 1110, "project headers cannot grant themselves system trust");
    }
  if (report)
    {
      fprintf (report, "{\"kind\":\"summary\",\"functions\":%u,\"unsafe\":%u,\"errors\":%u",
               functions, grants, findings);
      proof_summary ();
      fputs ("}\n", report);
      if (ferror (report) || fclose (report))
        error ("could not complete CXC safety report");
      report = nullptr;
    }
}

unsigned
cxc_open_block (tree *attrs, location_t attr_loc, location_t start)
{
  using namespace cx_check;
  unsigned slot = 0;
  for (tree *it = attrs; *it;)
    {
      tree a = *it;
      if (!is_attribute_namespace_p ("cx", a)
          || !is_attribute_p ("unsafe", get_attribute_name (a)))
        {
          it = &TREE_CHAIN (a);
          continue;
        }
      *it = TREE_CHAIN (a);
      if (!flag_cxc_safety || !project (attr_loc))
        continue;
      if (slot)
        {
          reject (attr_loc, 1103, "duplicate unsafe attribute on a block");
          continue;
        }
      if (flag_cxc_safety >= 2)
        reject (attr_loc, 1100, "verified code cannot contain unsafe blocks");
      blocks.push_back ({owner_id (current_function_decl), point (attr_loc), point (start), 0,
                         capability (TREE_VALUE (a), attr_loc)});
      slot = blocks.size ();
    }
  return slot;
}

void
cxc_close_block (unsigned slot, location_t end)
{
  using namespace cx_check;
  region &r = blocks[slot - 1];
  r.end = point (end);
  record ("block", r.capability.c_str (), r.attribute, r.end);
}

#include "cxc-safety-ops.inc"
#include "cxc-safety-flow.inc"
