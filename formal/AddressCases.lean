-- SPDX-License-Identifier: Apache-2.0
import Strict.Address
import Lean.Data.Json

/-!
Generate well-formed C++ probes. A dependent template argument observes
both constant-expression eligibility and the value of a valid comparison.
The two negative sources deliberately call a non-constexpr function or
execute a throw. For these sources the base evaluator must also decline.
-/
open Lean (Json toJson)
open Strict.Address

private structure Probe where
  name : String
  declaration : String
  operand : Operand
  eligible : Bool

private def probes : List Probe := [
  ⟨"data", "static constexpr auto addr() { return &datum; }", .strong 0, true⟩,
  ⟨"function", "static constexpr auto addr() { return &work; }", .strong 1, true⟩,
  ⟨"member", "static constexpr auto addr() { return &Row::code; }", .strong 2, true⟩,
  ⟨"runtime", "static const int* addr();", .unknown 3, false⟩,
  ⟨"throw", "static constexpr const int* addr(bool bad=true) { if (bad) throw 1; return &datum; }",
    .failed, false⟩]

private def encoded : Option Bool → String
  | none => "-1"
  | some true => "1"
  | some false => "0"

private def row (p : Probe) (eq reversed : Bool) : IO Unit := do
  let site : Site := ⟨true,true,true,true⟩
  let (x, y) := if reversed then (Operand.null, p.operand) else (p.operand, .null)
  let folded := fold site eq x y
  let expected := if p.eligible then some (!eq) else none
  let label := "address-" ++ p.name ++ (if eq then "-eq" else "-ne") ++
    (if reversed then "-null-first" else "-null-last")
  unless folded == expected do
    throw (IO.userError ("incorrect comparison rule for " ++ label))
  let op := if eq then " == " else " != "
  let test := if reversed then "nullptr" ++ op ++ "T::addr()" else "T::addr()" ++ op ++ "nullptr"
  let source := "extern const int datum;\nint work() { return 0; }\n" ++
    "struct Row { int code() const { return 0; } };\n" ++
    "template<bool B> struct Result {};\nstruct Input { " ++ p.declaration ++ " };\n" ++
    "template<typename T> consteval int probe() {\n" ++
    "  if constexpr (requires { typename Result<(" ++ test ++ ")>; })\n" ++
    "    return " ++ test ++ " ? 1 : 0;\n  else return -1;\n}\n" ++
    "static_assert(probe<Input>() == " ++ encoded folded ++ ");\n"
  let data := Json.mkObj [
    ("name", toJson label), ("model", toJson "Strict.Address"),
    ("left", toJson (reprStr x)), ("right", toJson (reprStr y)), ("equal", toJson eq),
    ("folded", toJson folded), ("accept", toJson true), ("mode", toJson "strict"),
    ("portable", toJson false), ("code", toJson ""), ("grants", toJson ([] : List String)),
    ("source", toJson source)]
  IO.println data.compress

def main : IO Unit := do
  for p in probes do
    for eq in [false, true] do
      for reversed in [false, true] do
        row p eq reversed
