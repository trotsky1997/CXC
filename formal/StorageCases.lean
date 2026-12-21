-- SPDX-License-Identifier: Apache-2.0
import Strict.Storage
import Lean.Data.Json

/-!
Render matched C++23 and storage terms from the same finite set of
inputs. The explicit expected outcomes do not call the analyzer.
-/
open Lean (Json toJson)
open Strict.Storage

private structure Input where
  name : String
  origin : Origin
  argument : String
  escapes : Bool

private def inputs : List Input :=
  [⟨"literal", .fixed, "Text(\"abc\")", true⟩,
   ⟨"caller", .caller, "other", true⟩,
   ⟨"local", .owned 0, "Text(s)", false⟩]

private def preamble : String :=
  "#include <string>\n#include <string_view>\nusing Text = std::string_view;\n" ++
  "struct Pair { Text first; Text second; };\n"

private def row (label : String) (term : Expr) (expected : Bool)
    (result body : String) : IO Unit := do
  let summary := analyze term [.caller]
  let accepted := permit summary
  unless accepted == expected do
    throw (IO.userError ("storage model disagrees with expectation for " ++ label))
  let source := preamble ++ result ++ " f(Text other, bool pick) {\n" ++
    "  std::string s = \"abc\";\n  " ++ body ++ "\n}\n"
  let data := Json.mkObj [
    ("name", toJson ("storage-" ++ label)), ("model", toJson "Strict.Storage"),
    ("term", toJson (reprStr term)), ("origins", toJson (reprStr summary.origins)),
    ("accept", toJson accepted), ("mode", toJson "strict"), ("portable", toJson false),
    ("code", toJson (if expected then "" else "CX2004")), ("grants", Json.arr #[]),
    ("source", toJson source)]
  IO.println data.compress

def main : IO Unit := do
  for a in inputs do
    let first := Expr.root a.origin
    let init := "Text v = " ++ a.argument ++ "; "
    let slice := "v = v.substr(1); return v;"
    row ("slice-" ++ a.name) (.letView first (.letView .current .current))
      a.escapes "Text" (init ++ slice)
    row ("closure-" ++ a.name) first a.escapes "Text"
      ("return [](Text x) { return x; }(" ++ a.argument ++ ");")
    for b in inputs do
      let second := Expr.root b.origin
      let suffix := a.name ++ "-" ++ b.name
      let update := "v = " ++ b.argument ++ "; "
      row ("overwrite-" ++ suffix) (.letView first (.letView second (.letView .current .current)))
        b.escapes "Text" (init ++ update ++ slice)
      row ("conditional-" ++ suffix)
        (.letView first (.letView (.choose second .current) (.letView .current .current)))
        (a.escapes && b.escapes) "Text" (init ++ "if (pick) " ++ update ++ slice)
      row ("fields-" ++ suffix) (.fields first second) (a.escapes && b.escapes) "Pair"
        ("Pair pair{" ++ a.argument ++ ", " ++ b.argument ++ "}; return pair;")
