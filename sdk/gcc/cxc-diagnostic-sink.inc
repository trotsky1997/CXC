// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by GCC's diagnostic dispatcher, output sinks and C++ front end.
#ifndef CXC_DIAGNOSTIC_SINK_INC
#define CXC_DIAGNOSTIC_SINK_INC

namespace diagnostics {

struct cxc_event
{
  using reporter = void (*) (const context &, const diagnostic_info &, kind,
                             unsigned, const cxc_event &);
  static reporter report;
  static cxc_event *active;
  const diagnostic_info *source;
  char *message;
  bool sarif;

  static size_t size (const pretty_printer *pp)
  {
    return obstack_object_size (pp_buffer (pp)->m_obstack);
  }

  // Copy the bytes that the existing sink has just rendered, before it
  // adds option information or a source excerpt. pp_formatted_text would
  // append a terminator to the live printer. Never call it here.
  void capture (const diagnostic_info &d, const pretty_printer *pp,
                size_t start, bool structured)
  {
    if (source != &d || (message && (!structured || sarif)))
      return;
    size_t end = size (pp);
    if (end <= start)
      return;
    const char *data = (const char *) obstack_base (pp_buffer (pp)->m_obstack);
    const char *prefix = pp_get_prefix (pp);
    if (prefix)
      {
        size_t n = strlen (prefix);
        if (n <= end - start && !memcmp (data + start, prefix, n))
          start += n;
      }
    if (end <= start)
      return;
    int saved = errno;
    free (message);
    message = XNEWVEC (char, end - start + 1);
    memcpy (message, data + start, end - start);
    message[end - start] = 0;
    sarif = structured;
    errno = saved;
  }
};

} // namespace diagnostics

#endif
