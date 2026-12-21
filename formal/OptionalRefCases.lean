-- SPDX-License-Identifier: Apache-2.0
import Strict.OptionalRef
import Lean.Data.Json

/-!
C++26 reference optionals. The selected source is either a caller's
integer or a local. Keep the return check separate from the engagement
check used for a dereference. The ISO pass never executes these examples.
-/
open Lean (Json toJson)
open Strict.OptionalRef

private structure Probe where
  name : String
  body : String
  program : Program
  slot : Slot
  accepted : Bool
  reads : Bool := false

private def probes (next : Owner) (external : Bool) : List Probe := [
  ⟨"emplace", "r.emplace(Y); return r;", .set 0 (some next), 0, external, false⟩,
  ⟨"alias", "R& a = r; a.emplace(Y); return r;", .set 0 (some next), 0, external, false⟩,
  ⟨"copy", "R copy = r; r.emplace(Y); return copy;",
    .seq (.copy 2 0) (.set 0 (some next)), 2, !external, false⟩,
  ⟨"reset", "r.reset(); return r;", .set 0 none, 0, true, false⟩,
  ⟨"swap", "r.swap(s); return r;", .swap 0 1, 0, external, false⟩,
  ⟨"reverse", "std::swap(s, r); return r;", .swap 1 0, 0, external, false⟩,
  ⟨"old", "auto old = std::exchange(r, Y); return old;",
    exchange 2 0 (some next), 2, !external, false⟩,
  ⟨"new", "std::exchange(r, Y); return r;", exchange 2 0 (some next), 0, external, false⟩,
  ⟨"null", "std::exchange(r, std::nullopt); return r;", exchange 2 0 none, 0, true, false⟩,
  ⟨"branch", "if (choose) r.emplace(Y); return r;",
    .choice (.set 0 (some next)) .skip, 0, false, false⟩,
  ⟨"both", "if (choose) r.emplace(Y); else r.reset(); return r;",
    .choice (.set 0 (some next)) (.set 0 none), 0, external, false⟩,
  ⟨"assign", "r = Y; return *r;", .set 0 (some next), 0, true, true⟩,
  ⟨"copy-present", "r.emplace(Y); R copy = r; return *copy;",
    .seq (.set 0 (some next)) (.copy 2 0), 2, true, true⟩,
  ⟨"saved-present", "r.emplace(Y); auto old = std::exchange(r, std::nullopt); return *old;",
    .seq (.set 0 (some next)) (exchange 2 0 none), 2, true, true⟩,
  ⟨"saved-empty", "r.reset(); auto old = std::exchange(r, Y); return *old;",
    .seq (.set 0 none) (exchange 2 0 (some next)), 2, false, true⟩,
  ⟨"read", "r.emplace(Y); return *r;", .set 0 (some next), 0, true, true⟩,
  ⟨"vacant", "r.reset(); return *r;", .set 0 none, 0, false, true⟩]

private def row (first next : Owner) (p : Probe) : IO Unit := do
  let initialState : Summary := fun i => if i == 0 then [some first.depth] else [some next.depth]
  let out := analyze p.program initialState p.slot
  let pass := if p.reads then mayRead out else mayStore 0 out
  let label := "optional-" ++ p.name ++ (if next.depth == 0 then "-caller" else "-local")
  unless pass == p.accepted do
    throw (IO.userError ("unexpected optional decision for " ++ label))
  let x := if first.depth == 0 then "input" else "local"
  let y := if next.depth == 0 then "input" else "local"
  let source := "#include <optional>\n#include <utility>\nusing R=std::optional<int&>;\n" ++
    (if p.reads then "int" else "R") ++ " run(int& input, bool choose) {\n" ++
    "  int local=7; R r(" ++ x ++ "); R s(" ++ y ++ ");\n  " ++
    p.body.replace "Y" y ++ "\n}\n"
  let code := if pass then "" else if p.reads then "CX2005" else "CX2004"
  let data := Json.mkObj [
    ("name", toJson label), ("model", toJson "Strict.OptionalRef"), ("edition", toJson 26),
    ("term", toJson (reprStr p.program)), ("slot", toJson p.slot), ("depths", toJson out),
    ("accept", toJson pass), ("mode", toJson "strict"), ("portable", toJson false),
    ("code", toJson code), ("grants", toJson ([] : List String)), ("source", toJson source)]
  IO.println data.compress

private def groupedFields : Layout where
  group i := if i < 2 then 0 else i
  whole i := decide (2 ≤ i)
  distinct i j full equal := by
    have bound : 2 ≤ i := of_decide_eq_true full
    change (if j < 2 then 0 else j) = (if i < 2 then 0 else i) at equal
    rw [if_neg (Nat.not_lt.mpr bound)] at equal
    by_cases small : j < 2
    · rw [if_pos small] at equal
      rw [← equal] at bound
      exact False.elim ((by decide : ¬ (2 : Nat) ≤ 0) bound)
    · rw [if_neg small] at equal
      exact equal

/-- Slots 0 and 1 are h.a and h.b. Slot 2 is a separate wrapper. -/
private def groupedRow (next : Owner) (sibling : Bool) : IO Unit := do
  let y := if next.depth == 0 then "input" else "local"
  let a := if sibling then next else outside
  let b := if sibling then outside else next
  let before : Summary := fun i =>
    if i == 0 then [some outside.depth, some a.depth] else [some b.depth]
  let slot := if sibling then 1 else 0
  let out := expand groupedFields (swapGroups groupedFields before 0 2) slot
  let pass := mayStore 0 out
  let name := "optional-field-" ++ (if sibling then "sibling" else "write") ++
    (if next.depth == 0 then "-caller" else "-local")
  unless pass == (next.depth == 0) do
    throw (IO.userError ("unexpected aggregate decision for " ++ name))
  let source := "#include <optional>\n#include <utility>\nusing R=std::optional<int&>;\n" ++
    "R run(int& input) {\n  int local=7; struct H { R a, b; };\n  H h{input, " ++
    (if sibling then y else "input") ++ "}; R r(" ++
    (if sibling then "input" else y) ++ ");\n  std::swap(h.a, r); return h." ++
    (if sibling then "b" else "a") ++ ";\n}\n"
  let data := Json.mkObj [
    ("name", toJson name), ("model", toJson "Strict.OptionalRef"), ("edition", toJson 26),
    ("term", toJson "swapGroups groupedFields before 0 2"), ("slot", toJson slot),
    ("depths", toJson out), ("accept", toJson pass), ("mode", toJson "strict"),
    ("portable", toJson false), ("code", toJson (if pass then "" else "CX2004")),
    ("grants", toJson ([] : List String)), ("source", toJson source)]
  IO.println data.compress

private def callRow (old next : Owner) (kind : Effect) (externalCall : Bool) : IO Unit := do
  let roots := afterCall kind [some old.depth] [some next.depth]
  let pass := mayStore 0 roots
  let expected := match kind with
    | .clear => true
    | .replace => next.depth == 0
    | .unknown => old.depth == 0 && next.depth == 0
  let name := "optional-call-" ++ (if externalCall then "opaque" else reprStr kind) ++
    "-" ++ toString old.depth ++ "-" ++ toString next.depth
  unless pass == expected do
    throw (IO.userError ("unexpected setter decision for " ++ name))
  let first := if old.depth == 0 then "a" else "local"
  let second := if next.depth == 0 then "b" else "local"
  let (helper, site) := match kind with
    | .clear => ("void put(R& out) { out.reset(); }", "put(r);")
    | .replace => ("void put(int& src, R& out) { out.emplace(src); }",
                   "put(" ++ second ++ ", r);")
    | .unknown => if externalCall then ("void put(R&, int&);", "put(r, " ++ second ++ ");")
      else ("void put(R& out, int& src, bool test) { if (test) out.emplace(src); }",
            "put(r, " ++ second ++ ", branch);")
  let source := "#include <optional>\nusing R=std::optional<int&>;\n" ++ helper ++
    "\nR run(int& a, int& b, bool branch) {\n  int local=7; R r(" ++ first ++ "); " ++
    site ++ " return r;\n}\n"
  let data := Json.mkObj [
    ("name", toJson name), ("model", toJson "Strict.OptionalRef"), ("edition", toJson 26),
    ("term", toJson ("afterCall " ++ reprStr kind)), ("depths", toJson roots),
    ("accept", toJson pass), ("mode", toJson "strict"), ("portable", toJson false),
    ("code", toJson (if pass then "" else "CX2004")), ("grants", toJson ([] : List String)),
    ("source", toJson source)]
  IO.println data.compress

private def presenceRow (kind : Effect) (externalCall checked : Bool) : IO Unit := do
  let old := [some outside.depth]
  let input := if kind == .replace then [some inside.depth] else []
  let result := afterCall kind old input
  let roots := if checked then onPresence result else result
  let pass := mayRead roots
  let name := "optional-presence-" ++ (if externalCall then "opaque" else reprStr kind) ++
    (if checked then "-checked" else "-unguarded")
  unless pass == (checked || kind == .replace) do
    throw (IO.userError ("unexpected presence decision for " ++ name))
  let (helper, site) := match kind with
    | .clear => ("void put(R& out) { out.reset(); }", "put(r);")
    | .replace => ("void put(R& out, int& src) { out.emplace(src); }", "put(r, local);")
    | .unknown => if externalCall then ("void put(R&);", "put(r);")
      else ("void put(R& out, bool test) { if (test) out.reset(); }", "put(r, branch);")
  let use := if checked then "if (r) return *r; return 0;" else "return *r;"
  let source := "#include <optional>\nusing R=std::optional<int&>;\n" ++ helper ++
    "\nint run(int& a, bool branch) {\n  int local=7; R r(a); " ++ site ++ " " ++ use ++ "\n}\n"
  let data := Json.mkObj [
    ("name", toJson name), ("model", toJson "Strict.OptionalRef"), ("edition", toJson 26),
    ("term", toJson ("mayRead " ++ (if checked then "onPresence " else "") ++
      "afterCall " ++ reprStr kind)), ("depths", toJson roots),
    ("accept", toJson pass), ("mode", toJson "strict"), ("portable", toJson false),
    ("code", toJson (if pass then "" else "CX2005")), ("grants", toJson ([] : List String)),
    ("source", toJson source)]
  IO.println data.compress

def main : IO Unit := do
  for (a, b) in [(inside, outside), (outside, inside)] do
    for p in probes b (b.depth == 0) do
      row a b p
    groupedRow b true
    groupedRow b false
  for (old, next) in [(inside, outside), (outside, inside), (outside, outside)] do
    for kind in [Effect.clear, .replace, .unknown] do
      callRow old next kind false
    callRow old next .unknown true
  for checked in [false, true] do
    for kind in [Effect.clear, .replace, .unknown] do
      presenceRow kind false checked
    presenceRow .unknown true checked
