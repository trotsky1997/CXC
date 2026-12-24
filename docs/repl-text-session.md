# Owning text and scalar aliases in the persistent REPL

The normal cxc-repl session stores text alongside its typed scalar variables
and scalar functions. SubmitResult again exposes an owning optional text
result and a message, and Session exposes texts(), history() and types().
The existing structured function statements and execution budgets remain
the scalar function execution path.

## Session use

    using Count = int;
    std::string title = "Hello";
    auto greeting = title + ", world";
    greeting += "!";
    Count bytes = greeting.size();
    auto first = greeting[0];
    greeting;
    :vars
    :types
    :history greeting

Both string and std::string declare owning text. A declaration without an
initializer creates empty text. Auto infers text or an existing supported
scalar type from its initializer. Plain assignment and text += are
supported; an invalid initializer or assignment leaves the stored value
unchanged.

Text literals use the existing ReplText escape handling and can be
adjacent. Concatenation returns owned storage and uses the existing one
MiB text limit. Size and indexing are byte-based: size() returns an I64
scalar, and indexing returns the byte as an I32 scalar. Negative and
out-of-range indices return a bounds error. This does not provide Unicode
code-point indexing.

Scalar results from text postfix operations participate in the ordinary
scalar expression parser, including compound assignments, function
arguments and numeric expressions. Their evaluation is deferred through
the existing Lookup interface, so &&, || and ?: do not evaluate the
text index in an unselected operand. Function calls used in indices use
the same session call/depth budget. An index itself currently accepts the
scalar expression subset.

## Scalar aliases and functions

    using Count = int;
    using Total = Count;
    Total sum(Count n) {
        Total total = 0;
        for (Count i = 0; i < n; i++) {
            total += i;
        }
        return total;
    }
    sum(4);
    :types

A persistent using declaration resolves one supported scalar type or an
already declared scalar alias. Function return types, parameters and local
declarations, including for initializers, resolve these aliases when the
function is declared. Stored functions keep the resolved scalar types.
The :types command lists aliases and their canonical LowIR scalar kinds;
its JSON form uses kind "types" and a types array.

Alias names share the session's declaration namespace. They cannot
collide with a variable, text, function or another alias. Parameters and
locals do not shadow a type alias in this subset. Function-local using
declarations, aliases to text, text function parameters/returns and local
text declarations are not implemented by this scalar function executor.
These capabilities do not claim full C++ name lookup or string semantics.

## History and console

Each submitted cell appends its owned source and either a displayed result
or an error category to the existing bounded ReplHistory. Declaration
messages are retained as displayed results. Prefix search uses the
original submitted source. A history entry too large for the history's
byte budget is not retained; that does not undo an already completed cell.

Session reset clears scalar variables, texts, functions, aliases and
retained history. Results already returned to a caller own their text
independently of the session. The normal interactive, --eval and --script
console modes use this same Session. JSON replies expose text as a string
result, and :vars includes the current scalar values and owned texts.

## Source entries

Production changes use the existing interpreter/repl source closure:
repl.hpp, repl_lexer.cpp, repl_session.cpp, repl_functions.cpp,
repl_function_statements.cpp and repl_main.cpp. No production translation
unit is added.

Unit source extends repl_session_unit.cpp, repl_lexer_unit.cpp and the
existing integration/function units. The new repl_console_unit.cpp
includes the actual console entry with only its process main disabled,
and routes local string streams through its argument, segmentation,
commands and JSON output paths. It does not launch another executable.

## Completion declaration metadata

`:complete prefix` uses the normal `ReplCompletionSnapshot`, backed by an
owning `ReplTypeCompletionSnapshot` of the session's declarations. Scalar
variables and aliases include the resolved LowIR `type`; functions include
`resultType` and ordered `parameters` with each declared name and scalar type.
These fields extend the existing JSON completion candidates while preserving
their text, kind and replacement range. Plain text completion displays the
same type or function signature. Text variables and keywords retain their
existing completion entries without scalar metadata.

Both snapshot APIs copy declaration metadata and remain usable after reset.
Completion neither submits source nor invokes stored function bodies. A
variable contributes its own name once, rather than duplicating every alias
of the same type. Matching uses the REPL's ASCII identifier spelling and
rejects an identifier tail that belongs to a numeric word. The new
`repl_type_completion_unit.cpp` and console unit source cover these paths;
the source closure includes `interpreter/repl_type_completion`.

No compiler, REPL, unit test or script was executed for this implementation.
