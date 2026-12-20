/* CXC C++29 experimental match expressions and statements.
   SPDX-License-Identifier: GPL-3.0-or-later

   This file is included by GCC cp/parser.cc.  Keep a match contextual:
   decide only after finding balanced subjects and either a top-level
   ", case" or a handler-list.  Parse the resulting lexical scopes with the
   ordinary C++ parser.  No source is re-lexed or sent through cpp twice.  */

namespace cxc_match {

using tok = cp_token;
struct range
{
  tok *first, *last;

  bool empty () const { return first == last; }
  ptrdiff_t size () const { return last - first; }
  bool single (cpp_ttype t) const { return size () == 1 && first->type == t; }
  bool key (rid k) const { return !empty () && first->keyword == k; }
  bool starts (cpp_ttype t) const { return !empty () && first->type == t; }
  range inner () const { return {first + 1, last - 1}; }
};

static bool
named (const tok *t, const char *name)
{
  return t->type == CPP_NAME && t->u.value
    && TREE_CODE (t->u.value) == IDENTIFIER_NODE
    && !strcmp (IDENTIFIER_POINTER (t->u.value), name);
}

static int
depth_delta (const tok *t)
{
  switch (t->type)
    {
    case CPP_OPEN_PAREN: case CPP_OPEN_SQUARE: case CPP_OPEN_BRACE:
    case CPP_OPEN_SPLICE:
      return 1;
    case CPP_CLOSE_PAREN: case CPP_CLOSE_SQUARE: case CPP_CLOSE_BRACE:
    case CPP_CLOSE_SPLICE:
      return -1;
    default:
      return 0;
    }
}

/* Return LAST if there is no token at the top level.  */
static tok *
find_at (range r, cpp_ttype kind, rid k = RID_MAX)
{
  int depth = 0;
  for (auto p = r.first; p != r.last; ++p)
    {
      if (!depth && (k == RID_MAX ? p->type == kind : p->keyword == k))
        return p;
      depth += depth_delta (p);
      if (depth < 0)
        break;
    }
  return r.last;
}

/* The balanced group beginning at FIRST must be entirely inside R.  */
static tok *
close (range r)
{
  int depth = 0;
  for (auto p = r.first; p != r.last; ++p)
    {
      depth += depth_delta (p);
      if (!depth)
        return p;
      if (depth < 0)
        break;
    }
  return r.last;
}

static bool
enclosed (range r, cpp_ttype open, cpp_ttype end)
{
  return r.size () >= 2 && r.starts (open) && r.last[-1].type == end
    && close (r) == r.last - 1;
}

struct selection
{
  range subjects, handlers, trailing;
  tok *next;
  bool constant, test;
};

static bool
recognize (cp_parser *parser, selection *sel)
{
  cp_lexer *lex = parser->lexer;
  tok *first = cp_lexer_peek_token (lex);
  if (!flag_cxc_patterns || cxx_dialect < cxx29 || !named (first, "match"))
    return false;

  tok *last = lex->last_token;
  tok *p = first + 1;
  sel->constant = p < last && p->keyword == RID_CONSTEXPR;
  if (sel->constant)
    ++p;
  if (p >= last || p->type != CPP_OPEN_PAREN)
    return false;
  tok *end = close ({p, last});
  if (end == last || end->type != CPP_CLOSE_PAREN)
    return false;
  p++;
  tok *test = find_at ({p, end}, CPP_KEYWORD, RID_CASE);
  sel->test = test != end;
  if (sel->test)
    {
      if (test == p || test[-1].type != CPP_COMMA)
        return false;
      sel->subjects = {p, test - 1};
      sel->handlers = {test, end};
      sel->trailing = {end, end};
      sel->next = end + 1;
      return true;
    }

  sel->subjects = {p, end};
  p = ++end;
  if (p != last && p->type == CPP_DEREF)
    end = find_at ({p + 1, last}, CPP_OPEN_BRACE);
  if (end == last || end->type != CPP_OPEN_BRACE)
    return false;
  sel->trailing = {p, end};
  tok *brace = close ({end, last});
  if (brace == last || brace->type != CPP_CLOSE_BRACE)
    return false;
  sel->handlers = {end + 1, brace};
  /* Preserve ordinary function declarators and braced initialization.  */
  if (find_at (sel->handlers, CPP_KEYWORD, RID_CASE) == brace)
    return false;
  sel->next = brace + 1;
  return true;
}


struct condition
{
  rid kind;
  range init, test, increment, yes, no;
  tok *next;
  bool constant;
};

static tok *
statement_end (range r, unsigned level = 0)
{
  if (r.empty () || level > 128)
    return nullptr;
  if (r.starts (CPP_OPEN_BRACE))
    {
      auto end = close (r);
      return end == r.last ? nullptr : end + 1;
    }
  bool is_if = r.key (RID_IF);
  if (is_if || r.key (RID_FOR) || r.key (RID_WHILE) || r.key (RID_SWITCH))
    {
      auto p = r.first + 1;
      if (p != r.last && p->keyword == RID_CONSTEXPR) ++p;
      if (p == r.last || p->type != CPP_OPEN_PAREN) return nullptr;
      auto end = close ({p, r.last});
      if (end == r.last) return nullptr;
      auto next = statement_end ({end + 1, r.last}, level + 1);
      if (is_if && next && next != r.last && next->keyword == RID_ELSE)
        next = statement_end ({next + 1, r.last}, level + 1);
      return next;
    }
  if (named (r.first, "match") && r.size () > 1 && r.first[1].type == CPP_OPEN_PAREN)
    {
      auto end = close ({r.first + 1, r.last});
      if (end < r.last - 1 && end[1].type == CPP_OPEN_BRACE)
        return statement_end ({end + 1, r.last}, level + 1);
    }
  auto end = find_at (r, CPP_SEMICOLON);
  return end == r.last ? nullptr : end + 1;
}

static bool
recognize_condition (cp_parser *parser, condition *c)
{
  if (!flag_cxc_patterns || cxx_dialect < cxx29)
    return false;
  auto tk = cp_lexer_peek_token (parser->lexer);
  rid kind = tk->keyword;
  if (kind != RID_IF && kind != RID_WHILE && kind != RID_FOR)
    return false;
  tok *last = parser->lexer->last_token;
  tok *p = tk + 1;
  c->kind = kind;
  c->constant = p < last && p->keyword == RID_CONSTEXPR;
  if (c->constant)
    ++p;
  if (p >= last || p->type != CPP_OPEN_PAREN)
    return false;
  tok *end = close ({p, last});
  if (end == last || end->type != CPP_CLOSE_PAREN)
    return false;
  range clause {p + 1, end};
  if (find_at (clause, CPP_KEYWORD, RID_CASE) == end)
    return false;
  c->init = c->increment = {end, end};
  tok *semi = find_at (clause, CPP_SEMICOLON);
  if (semi != end)
    {
      c->init = {clause.first, semi + 1};
      clause.first = semi + 1;
    }
  if (kind == RID_FOR)
    {
      tok *tail = find_at (clause, CPP_SEMICOLON);
      if (tail == end || semi == end)
        return false;
      c->increment = {tail + 1, end};
      clause.last = tail;
    }
  c->test = clause;
  tok *next = statement_end ({end + 1, last});
  if (!next)
    return false;
  c->yes = {end + 1, next};
  c->no = {next, next};
  if (kind == RID_IF && next < last && next->keyword == RID_ELSE)
    {
      auto after = statement_end ({next + 1, last});
      if (!after)
        return false;
      c->no = {next + 1, after};
      next = after;
    }
  c->next = next;
  return true;
}

struct expansion
{
  cp_parser *parser;
  cp_lexer *buffer;
  location_t loc;
  unsigned serial;
  unsigned temporary = 0;
  bool constant = false;
  bool expression = false;
  bool explicit_void = false;
  bool failed = false;
  bool exhaustive = false;
  bool covers_true = false, covers_false = false;
  bool covers_value = false, covers_empty = false, covers_error = false;
  auto_vec<tree, 4> subjects;

  explicit expansion (cp_parser *p) : parser (p)
  {
    static unsigned sequence;
    serial = ++sequence;
    buffer = ggc_cleared_alloc<cp_lexer> ();
    buffer->saved_tokens.create (CP_SAVED_TOKEN_STACK);
    loc = cp_lexer_peek_token (p->lexer)->location;
  }

  ~expansion ()
  {
    if (buffer)
      {
        vec_free (buffer->buffer);
        buffer->saved_tokens.release ();
        ggc_free (buffer);
      }
  }

  void reject (const char *msg)
  {
    if (!failed)
      error_at (loc, "%s", msg);
    failed = true;
  }

  tree fresh ()
  {
    char name[80];
    snprintf (name, sizeof name, "__cxc_match_%u_%u", serial, ++temporary);
    return get_identifier (name);
  }

  void add (cpp_ttype t, tree v = NULL_TREE, rid k = RID_MAX)
  {
    tok x = {};
    x.type = t;
    x.keyword = k;
    x.u.value = v;
    x.location = loc;
    vec_safe_push (buffer->buffer, x);
  }

  void word (rid k) { add (CPP_KEYWORD, ridpointers[k], k); }
  void ref (tree id) { add (CPP_NAME, id); }
  void id (const char *name) { ref (get_identifier (name)); }
  void emit (range r)
  {
    for (tok *p = r.first; p < r.last; ++p)
      if (!p->purged_p)
        vec_safe_push (buffer->buffer, *p);
  }

  void open_if ()
  {
    word (RID_IF);
    if (constant)
      word (RID_CONSTEXPR);
    add (CPP_OPEN_PAREN);
  }
  void then_open ()
  {
    add (CPP_CLOSE_PAREN);
    add (CPP_OPEN_BRACE);
  }
  void close_blocks (unsigned n) { while (n--) add (CPP_CLOSE_BRACE); }
  void unused (tree name)
  {
    add (CPP_OPEN_PAREN); word (RID_VOID); add (CPP_CLOSE_PAREN);
    ref (name); add (CPP_SEMICOLON);
  }
  void unreachable ()
  {
    // Fail closed if a generated fallthrough is ever reached under Strict.
    // The source-level __builtin_unreachable remains forbidden in this mode.
    id (flag_cxc_safety ? "__builtin_trap" : "__builtin_unreachable");
    add (CPP_OPEN_PAREN);
    add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
  }
  void bool_result (bool value)
  {
    word (RID_RETURN); word (value ? RID_TRUE : RID_FALSE);
    add (CPP_SEMICOLON);
  }
  void store_subject (range r)
  {
    if (r.empty ())
      { reject ("empty match subject"); return; }
    loc = r.first->location;
    auto equal = find_at (r, CPP_EQ);
    if (equal - r.first >= 2 && equal != r.last
        && equal[-1].type == CPP_NAME && equal[-2].type != CPP_DOT
        && equal[-2].type != CPP_DEREF)
      {
        tree name = equal[-1].u.value;
        emit (r); add (CPP_SEMICOLON);
        unused (name);
        subjects.safe_push (name);
        return;
      }
    tree name = fresh ();
    if (constant)
      {
        word (RID_CONSTEXPR); word (RID_DECLTYPE); add (CPP_OPEN_PAREN);
        word (RID_AUTO); add (CPP_CLOSE_PAREN);
      }
    else
      { word (RID_AUTO); add (CPP_AND_AND); }
    ref (name); add (CPP_EQ); add (CPP_OPEN_PAREN); emit (r);
    add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
    unused (name);
    subjects.safe_push (name);
  }

  void prepare (range r)
  {
    tok *semi = find_at (r, CPP_SEMICOLON);
    if (semi != r.last)
      {
        emit ({r.first, semi + 1});
        r.first = semi + 1;
      }
    for (;;)
      {
        tok *comma = find_at (r, CPP_COMMA);
        store_subject ({r.first, comma});
        if (comma == r.last || failed)
          return;
        r.first = comma + 1;
      }
  }

  void push (tok *next)
  {
    auto lex = parser->lexer;
    while (lex->next_token < next && lex->next_token < lex->last_token)
      cp_lexer_consume_token (lex);
    add (CPP_EOF);
    buffer->next = lex;
    buffer->next_token = buffer->buffer->address ();
    buffer->last_token = buffer->next_token + buffer->buffer->length () - 1;
    parser->lexer = buffer;
    cp_lexer_set_source_position_from_token (buffer->next_token);
    buffer = nullptr;
  }

  /* Avoid treating a single enumerator, class constant or function call
     as a declaration pattern.  A declarator must have a specifier.  */
  static bool is_declaration (range r)
  {
    if (r.empty ())
      return false;
    if (r.key (RID_AUTO) || r.key (RID_CONST) || r.key (RID_VOLATILE)
        || (r.first->type == CPP_KEYWORD
            && keyword_begins_type_specifier (r.first->keyword)))
      return find_at (r, CPP_OPEN_PAREN) == r.last;
    if (!r.starts (CPP_NAME) && !r.starts (CPP_SCOPE))
      return false;
    if (r.size () == 1 || (r.size () == 2 && (r.last[-1].type == CPP_AND || r.last[-1].type == CPP_AND_AND)))
      {
        tree decl = lookup_name (r.first->u.value);
        return decl && TREE_CODE (decl) == TYPE_DECL;
      }
    tok *last = r.last - 1;
    if (last->type == CPP_NAME && last[-1].type != CPP_SCOPE)
      return last[-1].type == CPP_NAME || last[-1].type == CPP_GREATER
        || last[-1].type == CPP_RSHIFT || last[-1].type == CPP_AND
        || last[-1].type == CPP_AND_AND || last[-1].keyword == RID_AUTO
        || last[-1].type == CPP_MULT || last[-1].keyword == RID_CONST;
    return false;
  }

  static bool named_binding (range r)
  {
    return r.size () > 1 && r.last[-1].type == CPP_NAME
      && r.last[-2].type != CPP_SCOPE;
  }

  static range base_type (range r)
  {
    if (named_binding (r))
      --r.last;
    while (!r.empty () && (r.key (RID_CONST) || r.key (RID_VOLATILE)))
      ++r.first;
    while (!r.empty ()
           && (r.last[-1].type == CPP_AND || r.last[-1].type == CPP_AND_AND
               || r.last[-1].keyword == RID_CONST || r.last[-1].keyword == RID_VOLATILE))
      --r.last;
    return r;
  }

  /* A bare callable is a predicate.  Use a dependent requires-expression
     for a name, so that an overloaded predicate and non-callable values
     need no explicit tag.  */
  void compare (tree input, range r)
  {
    if (r.empty ())
      { reject ("missing pattern operand"); return; }
    if (r.single (CPP_NAME) && named (r.first, "_"))
      { word (RID_TRUE); return; }
    if (r.starts (CPP_OPEN_SQUARE) && close (r) < r.last - 1)
      {
        add (CPP_OPEN_PAREN); emit (r); add (CPP_CLOSE_PAREN);
        add (CPP_OPEN_PAREN); ref (input); add (CPP_CLOSE_PAREN);
        return;
      }
    if (r.starts (CPP_NAME) || r.starts (CPP_SCOPE))
      {
        tree arg = fresh ();
        add (CPP_OPEN_SQUARE); add (CPP_AND); add (CPP_CLOSE_SQUARE);
        add (CPP_OPEN_PAREN); word (RID_AUTO); add (CPP_AND_AND); ref (arg);
        add (CPP_CLOSE_PAREN); add (CPP_OPEN_BRACE);
        word (RID_IF); word (RID_CONSTEXPR); add (CPP_OPEN_PAREN);
        word (RID_REQUIRES); add (CPP_OPEN_BRACE);
        add (CPP_OPEN_PAREN); emit (r); add (CPP_CLOSE_PAREN);
        add (CPP_OPEN_PAREN); ref (arg); add (CPP_CLOSE_PAREN);
        add (CPP_SEMICOLON); add (CPP_CLOSE_BRACE); add (CPP_CLOSE_PAREN);
        word (RID_RETURN);
        add (CPP_OPEN_PAREN); emit (r); add (CPP_CLOSE_PAREN);
        add (CPP_OPEN_PAREN); ref (arg); add (CPP_CLOSE_PAREN);
        add (CPP_SEMICOLON); word (RID_ELSE); word (RID_RETURN);
        ref (arg); add (CPP_EQ_EQ); add (CPP_OPEN_PAREN); emit (r);
        add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
        add (CPP_CLOSE_BRACE); add (CPP_OPEN_PAREN); ref (input);
        add (CPP_CLOSE_PAREN);
        return;
      }
    ref (input); add (CPP_EQ_EQ); add (CPP_OPEN_PAREN);
    emit (r); add (CPP_CLOSE_PAREN);
  }

  /* Match a closed alternative through the standard provider's ADL
     projection.  Only evaluate the selected accessor, exactly once.  */
  unsigned project (tree input, range r, unsigned level)
  {
    if (r.empty ())
      {
        open_if (); add (CPP_NOT); ref (input); then_open ();
        return 1;
      }
    tok *colon = find_at (r, CPP_COLON);
    range selector {r.first, colon};
    range pat = colon == r.last ? r : range {colon + 1, r.last};
    bool label = selector.starts (CPP_DOT) && selector.size () >= 2;
    if (label && colon == r.last)
      pat = {r.last,r.last};
    if (label && (named (selector.first + 1, "error")
                  || named (selector.first + 1, "empty")))
      {
        open_if (); add (CPP_NOT); ref (input); then_open ();
        if (pat.empty ())
          return 1;
        tree obj = fresh ();
        word (RID_AUTO); add (CPP_AND_AND); ref (obj); add (CPP_EQ);
        ref (input); add (CPP_DOT); id ("error");
        add (CPP_OPEN_PAREN); add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
        unused (obj);
        return 1 + pattern (obj, pat, level + 1);
      }
    bool index = label && named (selector.first + 1, "index")
      && selector.size () >= 5 && selector.first[2].type == CPP_LESS
      && selector.last[-1].type == CPP_GREATER;
    if (label && !index && !named (selector.first + 1, "value"))
      { reject ("unknown named alternative"); return 0; }
    range type {r.last, r.last};
    if (colon != r.last && !label)
      type = selector;
    else if (!label && is_declaration (pat))
      {
        auto t = base_type (pat);
        if (find_at (t, CPP_KEYWORD, RID_AUTO) == t.last)
          type = t;
      }
    tree ptr = fresh (), obj = fresh ();
    if (index || !type.empty ())
      {
        if (constant)
          word (RID_CONSTEXPR);
        word (RID_AUTO); add (CPP_MULT); ref (ptr); add (CPP_EQ);
        /* A generic lambda makes ADL depend on the subject.  This leaves
           raw pointers independent of any standard header.  */
        tree arg = fresh ();
        add (CPP_OPEN_SQUARE); add (CPP_CLOSE_SQUARE);
        add (CPP_OPEN_PAREN); word (RID_AUTO); add (CPP_AND_AND); ref (arg);
        add (CPP_CLOSE_PAREN); add (CPP_OPEN_BRACE);
        word (RID_IF); word (RID_CONSTEXPR); add (CPP_OPEN_PAREN);
        id ("__is_pointer"); add (CPP_OPEN_PAREN);
        id ("__remove_cvref"); add (CPP_OPEN_PAREN);
        word (RID_DECLTYPE); add (CPP_OPEN_PAREN); ref (arg);
        add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
        add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
        word (RID_RETURN); ref (arg); add (CPP_SEMICOLON);
        word (RID_ELSE); word (RID_RETURN);
        id ("__cxc_project"); add (CPP_LESS);
        if (index)
          emit ({selector.first + 3, selector.last - 1});
        else
          emit (type);
        add (CPP_GREATER); add (CPP_OPEN_PAREN); ref (arg);
        add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
        add (CPP_CLOSE_BRACE);
        add (CPP_OPEN_PAREN); ref (input); add (CPP_CLOSE_PAREN);
        add (CPP_SEMICOLON);
      }
    else
      ptr = input;
    open_if (); ref (ptr); then_open ();
    if (pat.empty ())
      return 1;
    if (constant)
      { word (RID_CONSTEXPR); word (RID_AUTO); add (CPP_AND); }
    else
      { word (RID_AUTO); add (CPP_AND_AND); }
    ref (obj); add (CPP_EQ); add (CPP_MULT); ref (ptr);
    add (CPP_SEMICOLON); unused (obj);
    return 1 + pattern (obj, pat, level + 1);
  }

  unsigned decompose (tree input, range r, unsigned level)
  {
    auto_vec<range, 4> elements;
    while (!r.empty ())
      {
        tok *comma = find_at (r, CPP_COMMA);
        if (comma == r.first)
          { reject ("empty element of decomposition pattern"); return 0; }
        elements.safe_push ({r.first, comma});
        if (comma == r.last)
          break;
        r.first = comma + 1;
      }
    if (level == 0 && subjects.length () > 1)
      {
        if (elements.length () != subjects.length ())
          { reject ("match subject count differs from pattern arity"); return 0; }
        unsigned blocks = 0;
        for (unsigned i = 0; i < elements.length (); ++i)
          blocks += pattern (subjects[i], elements[i], level + 1);
        return blocks;
      }
    auto_vec<tree, 4> names;
    if (constant)
      { word (RID_CONSTEXPR); word (RID_AUTO); add (CPP_AND); }
    else
      { word (RID_AUTO); add (CPP_AND_AND); }
    add (CPP_OPEN_SQUARE);
    bool pack = false;
    for (auto el : elements)
      {
        if (names.length ())
          add (CPP_COMMA);
        tree var = fresh ();
        if (find_at (el, CPP_ELLIPSIS) != el.last)
          {
            if (pack)
              { reject ("multiple packs in one decomposition pattern"); return 0; }
            pack = true;
            add (CPP_ELLIPSIS);
            if (el.last[-1].type == CPP_NAME)
              var = el.last[-1].u.value;
          }
        names.safe_push (var);
        ref (var);
      }
    add (CPP_CLOSE_SQUARE); add (CPP_EQ); ref (input); add (CPP_SEMICOLON);
    unsigned blocks = 0;
    for (unsigned i = 0; i < names.length (); ++i)
      if (find_at (elements[i], CPP_ELLIPSIS) == elements[i].last)
        {
          unused (names[i]);
          blocks += pattern (names[i], elements[i], level + 1);
        }
    return blocks;
  }

  unsigned pattern (tree input, range r, unsigned level = 0)
  {
    if (r.empty () || level > 128)
      { reject (r.empty () ? "expected a match pattern" : "pattern nesting too deep"); return 0; }
    loc = r.first->location;
    if (r.single (CPP_NAME) && named (r.first, "_"))
      return 0;
    if (enclosed (r, CPP_OPEN_PAREN, CPP_CLOSE_PAREN))
      return pattern (input, r.inner (), level + 1);
    if (enclosed (r, CPP_OPEN_SQUARE, CPP_CLOSE_SQUARE))
      return decompose (input, r.inner (), level);
    if (!level && subjects.length () > 1)
      { reject ("multiple match subjects require a decomposition pattern"); return 0; }
    if (enclosed (r, CPP_OPEN_BRACE, CPP_CLOSE_BRACE))
      return project (input, r.inner (), level);

    tok *sep = find_at (r, CPP_OR_OR);
    if (sep != r.last)
      {
        open_if ();
        for (;;)
          {
            range part {r.first, sep};
            if (is_declaration (part))
              { reject ("declaration in an or-pattern is not supported"); return 0; }
            compare (input, part);
            if (sep == r.last)
              break;
            add (CPP_OR_OR); r.first = sep + 1;
            sep = find_at (r, CPP_OR_OR);
          }
        then_open ();
        return 1;
      }
    if (is_declaration (r))
      {
        bool structured = r.last[-1].type == CPP_CLOSE_SQUARE;
        bool binding = named_binding (r) || structured;
        bool placeholder = find_at (r, CPP_KEYWORD, RID_AUTO) != r.last;
        range type = base_type (r);
        unsigned blocks = 0;
        if (!placeholder && !structured && !type.empty ())
          {
            tree decl = type.single (CPP_NAME) ? lookup_name (type.first->u.value) : NULL_TREE;
            if (decl && TREE_CODE (decl) == TYPE_DECL
                && CLASS_TYPE_P (TREE_TYPE (decl)) && !constant)
              {
                /* Pointer-form dynamic_cast performs the adjustment for
                   public base, derived and cross-casts.  */
                tree p = fresh (), val = fresh ();
                range target {r.first, type.last};
                word (RID_AUTO); add (CPP_MULT); ref (p); add (CPP_EQ);
                word (RID_DYNCAST); add (CPP_LESS); emit (target);
                add (CPP_MULT); add (CPP_GREATER);
                add (CPP_OPEN_PAREN); word (RID_ADDRESSOF);
                add (CPP_OPEN_PAREN); ref (input); add (CPP_CLOSE_PAREN);
                add (CPP_CLOSE_PAREN); add (CPP_SEMICOLON);
                open_if (); ref (p); then_open (); ++blocks;
                word (RID_AUTO); add (CPP_AND); ref (val); add (CPP_EQ);
                add (CPP_MULT); ref (p); add (CPP_SEMICOLON);
                unused (val);
                input = val;
              }
            else
              {
                word (RID_STATIC_ASSERT); add (CPP_OPEN_PAREN);
                id ("__is_same"); add (CPP_OPEN_PAREN);
                emit (type); add (CPP_COMMA);
                id ("__remove_cvref"); add (CPP_OPEN_PAREN);
                word (RID_DECLTYPE); add (CPP_OPEN_PAREN); ref (input);
                add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
                add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
                add (CPP_SEMICOLON);
              }
            if (!binding)
              {
                /* A type-only pattern checks initialization but neither
                   creates an object nor calls its copy constructor.  */
                word (RID_STATIC_ASSERT); add (CPP_OPEN_PAREN);
                id ("__is_constructible"); add (CPP_OPEN_PAREN);
                emit (r); add (CPP_COMMA); word (RID_DECLTYPE);
                add (CPP_OPEN_PAREN); add (CPP_OPEN_PAREN); ref (input);
                add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
                add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
                add (CPP_SEMICOLON);
                return blocks;
              }
          }
        if (!binding && placeholder)
          return blocks;
        if (constant && !r.key (RID_CONSTEXPR))
          word (RID_CONSTEXPR);
        emit (r);
        add (CPP_EQ); ref (input); add (CPP_SEMICOLON);
        if (!structured)
          unused (r.last[-1].u.value);
        return blocks;
      }
    open_if ();
    compare (input, r);
    then_open ();
    return 1;
  }

  void cover (range r, unsigned checks)
  {
    if (r.empty ()) return;
    if (checks == 0)
      exhaustive = true;
    if (r.key (RID_TRUE))
      covers_true = true;
    if (r.key (RID_FALSE))
      covers_false = true;
    if (enclosed (r, CPP_OPEN_BRACE, CPP_CLOSE_BRACE))
      {
        r = r.inner ();
        if (r.empty ())
          covers_empty = true;
        else if (r.starts (CPP_DOT) && r.size () >= 2)
          {
            if (named (r.first + 1, "value") && checks == 1)
              covers_value = true;
            if (named (r.first + 1, "error") && checks == 1)
              covers_error = true;
            if (named (r.first + 1, "empty") && checks == 1)
              covers_empty = true;
          }
        else if (checks == 1)
          covers_value = true;
      }
  }

  void handler (range body)
  {
    if (body.empty ())
      { reject ("expected match handler"); return; }
    loc = body.first->location;
    if (!expression)
      { emit (body); return; }
    if (body.last[-1].type != CPP_SEMICOLON)
      { reject ("expected a semicolon after match expression handler"); return; }
    if (body.starts (CPP_NOT) && body.size () >= 3 && body.first[1].keyword == RID_RETURN)
      {
        emit ({body.first + 2, body.last});
        unreachable ();
      }
    else if (body.key (RID_THROW))
      emit (body);
    else if (body.key (RID_STATIC_ASSERT) || explicit_void || body.single (CPP_SEMICOLON))
      {
        emit (body); word (RID_RETURN); add (CPP_SEMICOLON);
      }
    else
      {
        word (RID_RETURN);
        emit (body);
      }
  }

  void build_condition (condition c)
  {
    constant = c.constant;
    bool loop = c.kind == RID_WHILE || c.kind == RID_FOR;
    bool for_loop = c.kind == RID_FOR;
    add (CPP_OPEN_BRACE);
    emit (c.init);
    tree ran = NULL_TREE;
    if (loop || (!c.no.empty () && !constant))
      {
        ran = fresh ();
        word (RID_BOOL); ref (ran); add (CPP_EQ);
        word (loop ? RID_TRUE : RID_FALSE); add (CPP_SEMICOLON);
      }
    if (loop)
      {
        word (RID_WHILE); add (CPP_OPEN_PAREN); ref (ran); then_open ();
        ref (ran); add (CPP_EQ); word (RID_FALSE); add (CPP_SEMICOLON);
      }
    add (CPP_OPEN_BRACE);
    unsigned blocks = 0;
    range r = c.test;
    while (!r.empty ())
      {
        bool pattern_case = r.key (RID_CASE);
        tok *eq = nullptr;
        if (pattern_case)
          {
            eq = find_at (r, CPP_EQ);
            if (eq == r.last || eq == r.first + 1)
              { reject ("expected case pattern = subject"); return; }
          }
        range operand {eq ? eq + 1 : r.first, r.last};
        auto next = find_at (operand, CPP_AND_AND);
        operand.last = next;
        if (operand.empty ())
          { reject ("missing condition operand"); return; }
        loc = operand.first->location;
        if (pattern_case)
          {
            range pat {r.first + 1, eq};
            if (is_declaration (pat) && named_binding (pat)
                && operand.single (CPP_NAME)
                && operand.first->u.value == pat.last[-1].u.value)
              { reject ("self-initialization in pattern condition"); return; }
            subjects.truncate (0);
            store_subject (operand);
            if (failed)
              return;
            blocks += pattern (subjects[0], pat);
            if (failed)
              return;
          }
        else
          {
            open_if (); emit (operand); then_open (); ++blocks;
          }
        if (next == r.last)
          break;
        r.first = next + 1;
        if (r.empty ())
          { reject ("missing condition after &&"); return; }
      }
    if (for_loop)
      {
        /* A continue must run the iteration expression before any of
           this iteration's pattern bindings are destroyed.  A break
           must leave the outer loop without evaluating that expression.  */
        tree once = fresh ();
        word (RID_FOR); add (CPP_OPEN_PAREN);
        word (RID_BOOL); ref (once); add (CPP_EQ); word (RID_TRUE);
        add (CPP_SEMICOLON); ref (once); add (CPP_SEMICOLON);
        if (!c.increment.empty ())
          {
            add (CPP_OPEN_PAREN); word (RID_VOID); add (CPP_CLOSE_PAREN);
            add (CPP_OPEN_PAREN); emit (c.increment); add (CPP_CLOSE_PAREN); add (CPP_COMMA);
          }
        ref (ran); add (CPP_EQ); word (RID_TRUE); add (CPP_COMMA);
        ref (once); add (CPP_EQ); word (RID_FALSE);
        then_open ();
      }
    else if (ran)
      {
        ref (ran); add (CPP_EQ); word (RID_TRUE); add (CPP_SEMICOLON);
      }
    if (constant && !blocks)
      { open_if (); word (RID_TRUE); then_open (); ++blocks; }
    emit (c.yes);
    if (for_loop)
      add (CPP_CLOSE_BRACE);
    if (constant && !c.no.empty ())
      {
        if (blocks != 1)
          { reject ("chained constexpr pattern conditions require a single test"); return; }
        add (CPP_CLOSE_BRACE); word (RID_ELSE); add (CPP_OPEN_BRACE);
        emit (c.no);
      }
    close_blocks (blocks + 1);
    if (loop)
      add (CPP_CLOSE_BRACE);
    else if (!c.no.empty () && !constant)
      {
        open_if (); add (CPP_NOT); ref (ran); then_open ();
        emit (c.no); add (CPP_CLOSE_BRACE);
      }
    add (CPP_CLOSE_BRACE);
  }

  void build (selection sel, bool as_statement)
  {
    expression = !as_statement || sel.test;
    constant = sel.constant;
    if (expression)
      {
        add (CPP_OPEN_PAREN);
        add (CPP_OPEN_SQUARE);
        if (current_function_decl)
          add (CPP_AND);
        add (CPP_CLOSE_SQUARE); add (CPP_OPEN_PAREN); add (CPP_CLOSE_PAREN);
        emit (sel.trailing);
        explicit_void = sel.trailing.size () == 2
          && sel.trailing.first[1].keyword == RID_VOID;
      }
    add (CPP_OPEN_BRACE);
    prepare (sel.subjects);
    if (failed)
      return;

    tree done = NULL_TREE;
    if (!expression && !constant)
      {
        done = fresh ();
        word (RID_BOOL); ref (done); add (CPP_EQ); word (RID_FALSE); add (CPP_SEMICOLON);
      }

    range cases = sel.handlers;
    tok *start = find_at (cases, CPP_KEYWORD, RID_CASE);
    if (start != cases.first)
      {
        if (!cases.key (RID_USING) && !cases.key (RID_STATIC_ASSERT)
            && !cases.key (RID_NAMESPACE))
          { reject ("invalid match preamble"); return; }
        emit ({cases.first, start});
      }
    unsigned pending = 0;
    while (start != cases.last)
      {
        loc = start->location;
        range tail {start + 1, cases.last};
        auto next = find_at (tail, CPP_KEYWORD, RID_CASE);
        tail.last = next;
        tok *arrow = next;
        if (!sel.test)
          {
            range part = tail;
            while (!part.empty ())
              {
                auto eq = find_at (part, CPP_EQ);
                if (eq == next)
                  break;
                if (eq + 1 < next && eq[1].type == CPP_GREATER)
                  { arrow = eq; break; }
                part.first = eq + 1;
              }
            if (arrow == next)
              { reject ("expected => after case pattern"); return; }
          }

        tok *guard = find_at ({tail.first, arrow}, CPP_KEYWORD, RID_IF);
        range pat {tail.first, guard};
        if (done)
          {
            open_if (); add (CPP_NOT); ref (done); then_open ();
          }
        else
          add (CPP_OPEN_BRACE);
        unsigned checks = pattern (subjects[0], pat);
        if (failed) return;
        if (guard == arrow)
          cover (pat, checks);
        else
          {
            range cond {guard + 1, arrow};
            if (!enclosed (cond, CPP_OPEN_PAREN, CPP_CLOSE_PAREN))
              { reject ("expected a parenthesized match guard"); return; }
            open_if (); emit (cond.inner ()); then_open (); ++checks;
          }
        if (sel.test)
          bool_result (true);
        else
          {
            if (done)
              {
                ref (done); add (CPP_EQ); word (RID_TRUE); add (CPP_SEMICOLON);
              }
            handler ({arrow + 2, next});
          }
        if (failed)
          return;
        /* Matching a constexpr condition must discard subsequent handlers,
           including their requirements on dependent types.  */
        if (constant && !sel.test && next != cases.last && checks == 1)
          {
            add (CPP_CLOSE_BRACE); word (RID_ELSE); add (CPP_OPEN_BRACE);
            pending += 2;
          }
        else
          close_blocks (checks + 1);
        start = next;
      }
    if (sel.test)
      bool_result (false);
    else
      {
        if (!exhaustive && !(covers_false && covers_true)
            && !(covers_value && (covers_empty || covers_error)))
          { reject ("non-exhaustive match selection; add a case _ handler"); return; }
        if (done)
          {
            word (RID_IF); add (CPP_OPEN_PAREN); add (CPP_NOT);
            ref (done); add (CPP_CLOSE_PAREN); unreachable ();
          }
        else if (expression)
          unreachable ();
      }
    close_blocks (pending + 1);
    if (expression)
      {
        add (CPP_OPEN_PAREN); add (CPP_CLOSE_PAREN); add (CPP_CLOSE_PAREN);
      }
  }
};

static void
discard (cp_parser *parser, tok *end)
{
  cp_lexer *lex = parser->lexer;
  while (lex->next_token < end && lex->next_token < lex->last_token)
    cp_lexer_consume_token (lex);
}

static cp_expr
parse_expr (cp_parser *parser, selection sel)
{
  expansion e (parser);
  e.build (sel, false);
  if (e.failed)
    {
      discard (parser, sel.next);
      return error_mark_node;
    }
  e.push (sel.next);
  auto result = cp_parser_expression (parser);
  cp_parser_pop_lexer (parser);
  return result;
}

static bool
parse_statement (cp_parser *parser)
{
  selection sel;
  condition cond;
  bool control = recognize_condition (parser, &cond);
  if (!control && (!recognize (parser, &sel) || sel.test || !sel.trailing.empty ()))
    return false;
  expansion e (parser);
  if (control)
    e.build_condition (cond);
  else
    e.build (sel, true);
  tok *end = control ? cond.next : sel.next;
  if (e.failed)
    discard (parser, end);
  else
    {
      e.push (end);
      cp_parser_statement (parser, NULL_TREE, false, nullptr, nullptr, nullptr);
      cp_parser_pop_lexer (parser);
    }
  return true;
}

} // namespace cxc_match
