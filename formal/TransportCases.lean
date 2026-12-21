-- SPDX-License-Identifier: Apache-2.0
import Strict.Transport
import Lean.Data.Json

/-!
Compare the same erased-callback operations as a typed transfer and C++23.
Each case creates a closure before changing the original callback.
-/
open Lean (Json toJson)
open Strict.Transport

private structure Seed where
  name : String
  body : String
  program : Program
  borrowed : Bool

private def owned : Seed :=
  ⟨"owned", "a = []{};", .save 0 false .owned, false⟩

private def borrowed : Seed :=
  ⟨"reference", "a = [&]{ ++n; };", .save 0 false (.loan 0), true⟩

private def either : Seed :=
  ⟨"choice", "if (pick) " ++ borrowed.body ++ " else " ++ owned.body,
    .branch borrowed.program owned.program, true⟩

private inductive Target where
  | source | copy | audited | caller
  deriving BEq

private def targetName : Target → String
  | .source => "source"
  | .copy => "copy"
  | .audited => "audited"
  | .caller => "caller"

private def useSite : Target → String × Destination
  | .source => ("std::thread t(a); t.join();", .task false)
  | .copy => ("std::thread t(copy); t.join();", .task false)
  | .audited => ("[[cx::unsafe(\"concurrency\")]] { std::thread t(copy); t.join(); }", .task true)
  | .caller => ("return copy;", .caller)

private def row (initial replacement : Seed) (site : Target) : IO Unit := do
  let snapshot := Program.save 1 false (.bundle .owned (.copy 0))
  let program := Program.seq initial.program (.seq snapshot replacement.program)
  let slot := if site == .source then 0 else 1
  let bound := analyze program (fun _ => 0) slot
  let (use, target) := useSite site
  let accepted := allow bound target
  let recorded := if site == .source then replacement.borrowed else initial.borrowed
  let expected := !recorded || site == .audited
  let label := "transport-" ++ initial.name ++ "-" ++ replacement.name ++ "-" ++ targetName site
  unless accepted == expected do
    throw (IO.userError ("unexpected transfer decision for " ++ label))
  let source := "#include <thread>\n#include <functional>\n" ++
    "auto run(bool pick) {\n  int n=0; std::function<void()> a;\n  " ++
    initial.body ++ "\n  auto copy = [a]{a();};\n  " ++ replacement.body ++ "\n  " ++ use ++ "\n}\n"
  let code := if expected then "" else if site == .caller then "CX2006" else "CX1015"
  let grants : List String := if site == .audited then ["concurrency"] else []
  let data := Json.mkObj [
    ("name", toJson label), ("model", toJson "Strict.Transport"),
    ("term", toJson (reprStr program)), ("slot", toJson slot), ("bound", toJson bound),
    ("accept", toJson accepted), ("mode", toJson "strict"), ("portable", toJson false),
    ("code", toJson code), ("grants", toJson grants), ("source", toJson source)]
  IO.println data.compress

def main : IO Unit := do
  for initial in [owned, borrowed, either] do
    for replacement in [owned, borrowed] do
      for target in [Target.source, .copy, .audited, .caller] do
        row initial replacement target
