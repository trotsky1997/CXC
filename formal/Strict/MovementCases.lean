-- SPDX-License-Identifier: Apache-2.0
import Strict.Movement
import Strict.Wire

/-!
Each shape identifies a resolved single-value operation and its possible
source objects. Generate both a query and an ISO C++23 compilation unit.
These are policy tests on defined programs, including moved-from empty().
-/
namespace Strict.MovementCases
open Movement

inductive Site where
  | construct | assign | push | insert | emplace | append | observe
  deriving DecidableEq

inductive Payload where
  | string | immutable | scalar | trivial | copyOnly
  deriving DecidableEq

inductive Operand where
  | owner | lvalue | cast | alias | chained | alternative | ternary | conditionalRef
  | parameter | returnedSecond | returnedChoice
  deriving DecidableEq

inductive Follow where
  | first | second | alias | restoreFirst | restoreAlias | restoreBoth
  deriving DecidableEq

structure Test where
  name : String
  site : Site
  data : Payload
  argument : Operand
  follow : Follow
  expected : String

private def roots : Operand → List Nat
  | .alternative | .ternary | .conditionalRef | .returnedChoice => [0, 1]
  | .returnedSecond => [1]
  | _ => [0]

private def facts (s : Test) : Argument :=
  let slot := if s.site = .insert ∨ s.site = .emplace then 2 else 1
  let selected :=
    if s.site = .observe then Formal.observer
    else if s.argument = .lvalue then .copy
    else if s.data = .immutable then
      if s.site = .emplace ∨ s.site = .append then .constRvalue else .copy
    else .mutableRvalue
  ⟨selected, s.data == .string || s.data == .immutable, slot, slot⟩

private def continuation : Follow → Cmd
  | .first | .alias => .step 0 .read
  | .second => .step 1 .read
  | .restoreAlias | .restoreFirst => .seq (.step 0 (.store 1)) (.step 0 .read)
  | .restoreBoth => .seq (.step 0 (.store 1)) (.seq (.step 1 (.store 1)) (.step 1 .read))

def Test.query (s : Test) : Query :=
  ⟨.strict, [.owned 1, .owned 1],
    .seq (select (classify (facts s)) (roots s.argument)) (continuation s.follow)⟩

private def declaration : Payload → String
  | .string => "std::string x = \"x\", y = \"y\"; std::vector<std::string> v;"
  | .immutable => "const std::string x = \"x\"; std::vector<std::string> v;"
  | .scalar => "int x = 4; std::vector<int> v;"
  | .trivial => "struct T { int n; }; T x{4}; std::vector<T> v;"
  | .copyOnly =>
    "struct T { std::string s; T() = default; T(const T&) = default; }; T x; std::vector<T> v;"

private def binding : Operand → String
  | .alias => "  auto& r = x;\n"
  | .chained => "  auto& t = x; auto& r = t;\n"
  | .conditionalRef => "  auto& r = choose ? x : y;\n"
  | _ => ""

private def operand : Operand → String
  | .owner | .parameter => "std::move(x)"
  | .returnedSecond => "std::move(pick(x, y))"
  | .returnedChoice => "std::move(pick(x, y, choose))"
  | .lvalue => "x"
  | .cast => "static_cast<std::string&&>(x)"
  | .alias | .chained | .conditionalRef => "std::move(r)"
  | .alternative => "std::move(choose ? x : y)"
  | .ternary => "choose ? std::move(x) : std::move(y)"

private def transfer (arg : String) : Site → String
  | .construct => "std::string out = " ++ arg ++ ";"
  | .assign => "std::string out; out = " ++ arg ++ ";"
  | .push => "v.push_back(" ++ arg ++ ");"
  | .insert => "v.insert(v.end(), " ++ arg ++ ");"
  | .emplace => "v.emplace(v.end(), " ++ arg ++ ");"
  | .append => "v.emplace_back(" ++ arg ++ ");"
  | .observe => "observe(" ++ arg ++ ");"

private def probe (s : Test) : String :=
  match s.data, s.follow with
  | .scalar, _ => "return x;"
  | .trivial, _ => "return x.n;"
  | .copyOnly, _ => "return x.s.empty();"
  | _, .first => "return x.empty();"
  | _, .second => "return y.empty();"
  | _, .alias => "return r.empty();"
  | _, .restoreFirst => "x = \"x\"; return x.empty();"
  | _, .restoreAlias => "r = \"x\"; return x.empty();"
  | _, .restoreBoth => "x = \"x\"; y = \"y\"; return y.empty();"

private def helper : Operand → String
  | .returnedSecond =>
    "[[cx::returns_borrowed_from(2)]] std::string& pick(std::string&, std::string& y){return y;}\n"
  | .returnedChoice =>
    "std::string& pick(std::string& x, std::string& y, bool c){return c ? x : y;}\n"
  | _ => ""

def Test.source (s : Test) : String :=
  let header := if s.argument = .parameter then "int fixture(std::string& x) {"
    else "int fixture(bool choose) {\n  " ++ declaration s.data
  "#include <string>\n#include <vector>\n#include <utility>\n" ++
  "void observe(std::string&&);\n" ++ helper s.argument ++ header ++
  "\n" ++ binding s.argument ++ "  " ++ transfer (operand s.argument) s.site ++
  "\n  " ++ probe s ++ "\n}\n"

def tests : List Test := [
  ⟨"alias-source", .construct, .string, .alias, .first, "CX2002"⟩,
  ⟨"alias-spent", .construct, .string, .alias, .alias, "CX2002"⟩,
  ⟨"alias-restore", .construct, .string, .alias, .restoreAlias, ""⟩,
  ⟨"alias-reset-owner", .construct, .string, .alias, .restoreFirst, ""⟩,
  ⟨"alias-chained", .construct, .string, .chained, .first, "CX2002"⟩,
  ⟨"alias-assignment", .assign, .string, .alias, .first, "CX2002"⟩,
  ⟨"alias-choice", .construct, .string, .conditionalRef, .second, "CX2002"⟩,
  ⟨"move-alternative", .construct, .string, .alternative, .first, "CX2002"⟩,
  ⟨"move-ternary", .construct, .string, .ternary, .second, "CX2002"⟩,
  ⟨"move-choice-restored", .construct, .string, .alternative, .restoreBoth, ""⟩,
  ⟨"move-parameter", .construct, .string, .parameter, .first, "CX2002"⟩,
  ⟨"move-parameter-restored", .construct, .string, .parameter, .restoreFirst, ""⟩,
  ⟨"move-contract-source", .construct, .string, .returnedSecond, .second, "CX2002"⟩,
  ⟨"move-contract-other", .construct, .string, .returnedSecond, .first, ""⟩,
  ⟨"move-inferred-choice", .construct, .string, .returnedChoice, .second, "CX2002"⟩,
  ⟨"move-unrelated", .construct, .string, .owner, .second, ""⟩,
  ⟨"observe-xvalue", .observe, .string, .owner, .first, ""⟩,
  ⟨"push-alias", .push, .string, .alias, .first, "CX2002"⟩,
  ⟨"push-const-copy", .push, .immutable, .owner, .first, ""⟩,
  ⟨"push-integer", .push, .scalar, .owner, .first, ""⟩,
  ⟨"push-trivial", .push, .trivial, .owner, .first, ""⟩,
  ⟨"push-copy-only", .push, .copyOnly, .owner, .first, ""⟩,
  ⟨"push-cast", .push, .string, .cast, .first, "CX2002"⟩,
  ⟨"insert-payload", .insert, .string, .owner, .first, "CX2002"⟩,
  ⟨"insert-copy", .insert, .string, .lvalue, .first, ""⟩,
  ⟨"emplace-payload", .emplace, .string, .owner, .first, "CX2002"⟩,
  ⟨"emplace-copy", .emplace, .immutable, .owner, .first, ""⟩,
  ⟨"append-copy", .append, .immutable, .owner, .first, ""⟩,
  ⟨"append-payload", .append, .string, .owner, .first, "CX2002"⟩
]

end Strict.MovementCases
