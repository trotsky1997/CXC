-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator

/-!
A narrow printer for test programs, not a parser or a verified compiler.
Every test drives the checker and C++ printer from the *same* Cmd tree.
Unsupported translations fail instead of silently emitting an empty snippet.
-/
namespace Strict.Fixtures

inductive Kind where
  | blank | scalar | text | vector | pointer | array (size : Nat) | numbers
  deriving Repr, DecidableEq

structure Sample where
  name : String
  kind : Kind
  program : Cmd
  code : String
  mode : Mode

def Kind.input : Kind → World
  | .blank => [{}]
  | .array n => [.owned n]
  | _ => [.owned 1]

def Kind.portable : Kind → Bool
  | .numbers | .array _ => true
  | _ => false

def Kind.prelude : Kind → String
  | .text => "#include <string>\n#include <utility>\n"
  | .vector => "#include <vector>\n"
  | .pointer => "extern \"C\" int audit_read(const int*);\n"
  | .numbers =>
    "#include <climits>\nstatic_assert(CHAR_BIT == 8 && sizeof(int) == 4 && " ++
      "INT_MAX == 2147483647 && INT_MIN == (-2147483647 - 1));\n"
  | _ => ""

def Kind.decl : Kind → String
  | .blank => "int value;"
  | .scalar => "int value = 4;"
  | .text => "std::string value = \"v\";"
  | .vector => "std::vector<int> value{7};"
  | .pointer => "int object = 7; const int* value = &object;"
  | .array n => "int value[" ++ toString n ++ "]{};"
  | .numbers => ""

def i32 : Span := ⟨-2147483648, 2147483647⟩
def u8 : Span := ⟨0, 255⟩

private def literal (n : Int) : String :=
  if n = i32.lo then "(-2147483647 - 1)" else toString n

private def guardExpr (var : String) (r : Span) : String :=
  literal r.lo ++ " <= " ++ var ++ " && " ++ var ++ " <= " ++ literal r.hi

private def guardStmt (cond body : String) : String := "if (" ++ cond ++ ") { " ++ body ++ " }"

private def numeric (op : Numeric) : Except String String := do
  match op with
  | .add a b target =>
    unless target = i32 do throw "addition needs 32-bit int"
    return guardStmt (guardExpr "x" a ++ " && " ++ guardExpr "y" b) "result = x + y;"
  | .signedDivRem a b minVal =>
    unless minVal = i32.lo do throw "division needs 32-bit int"
    return guardStmt (guardExpr "x" a ++ " && " ++ guardExpr "y" b) "result = x / y;"
  | .shiftCount r width =>
    unless width = 32 do throw "shift needs 32-bit int"
    return guardStmt (guardExpr "y" r) "result = x >> y;"
  | .narrow a target =>
    unless target = u8 do throw "unsupported destination"
    unless a = i32 ∨ a.lo = a.hi do throw "unsupported narrowing source"
    let source := if a.lo = a.hi then literal a.lo else "x"
    return "unsigned char byte = " ++ source ++ "; result = byte;"

private def spelling : Cap → String
  | .pointer_deref => "pointer_deref"
  | .ffi => "ffi"

/-- Lexical grant sites, with inner blocks recorded before their parents. -/
def grants : Cmd → List String
  | .skip | .step _ _ => []
  | .seq a b | .fork a b => grants a ++ grants b
  | .loop _ b => grants b
  | .grant k b => grants b ++ [spelling k]

private def emitOp (kind : Kind) (op : Op) : Except String String := do
  let ref := fun i : Nat => "r" ++ toString i
  match kind, op with
  | .blank, .store 1 | .scalar, .store 1 => return "value = 9;"
  | .blank, .read | .scalar, .read => return "result = value;"
  | .scalar, .share i => return "const int& " ++ ref i ++ " = value;"
  | .vector, .share i => return "const int& " ++ ref i ++ " = value[0];"
  | .scalar, .claim i => return "int& " ++ ref i ++ " = value;"
  | .scalar, .edit i => return ref i ++ " = 12;"
  | .scalar, .via i | .vector, .via i => return "result = " ++ ref i ++ ";"
  | .scalar, .endClaim _ | .scalar, .endShare _ | .vector, .endShare _ =>
    return "// End of loan at the preceding last use."
  | .text, .consume => return "std::string moved = std::move(value);"
  | .text, .read => return "result = value.empty() ? 1 : 0;"
  | .text, .store 1 => return "value = \"w\";"
  | .vector, .resize 0 => return "value.clear();"
  | .pointer, .raw .pointer_deref => return "result = *value;"
  | .pointer, .raw .ffi => return "result = audit_read(value);"
  | .array _, .index lo hi =>
    if lo = hi then return "result = value[" ++ literal lo ++ "];"
    return guardStmt (guardExpr "x" ⟨lo, hi⟩) "result = value[x];"
  | .numbers, .numeric n => numeric n
  | _, _ => throw ("unsupported fixture operation " ++ reprStr op)

private def emit (kind : Kind) (pad : String) : Cmd → Except String String
  | .skip => return ""
  | .step 0 a => do return pad ++ (← emitOp kind a) ++ "\n"
  | .step _ _ => throw "test printer has one tracked root"
  | .seq a b => do return (← emit kind pad a) ++ (← emit kind pad b)
  | .fork a b => do
    return pad ++ "if (flag) {\n" ++ (← emit kind (pad ++ "  ") a) ++
      pad ++ "} else {\n" ++ (← emit kind (pad ++ "  ") b) ++ pad ++ "}\n"
  | .loop _ body => do
    return pad ++ "for (unsigned j = 0; j < count; ++j) {\n" ++
      (← emit kind (pad ++ "  ") body) ++ pad ++ "}\n"
  | .grant k body => do
    return pad ++ "[[cx::unsafe(\"" ++ spelling k ++ "\")]] {\n" ++
      (← emit kind (pad ++ "  ") body) ++ pad ++ "}\n"

def Sample.source (s : Sample) : Except String String := do
  return s.kind.prelude ++ "int fixture(bool flag, unsigned count, int x, int y) {\n" ++
    "  int result = 0;\n  " ++ s.kind.decl ++ "\n" ++
    (← emit s.kind "  " s.program) ++ "  return result;\n}\n"

def Sample.accepted (s : Sample) : Bool :=
  validate s.program s.mode s.kind.input

private def act : Op → Cmd := .step 0
private def actions (ops : List Op) : Cmd := (ops.map act).foldr .seq .skip
private def sample (name : String) (kind : Kind) (p : Cmd) (code := "") (m := Mode.strict) : Sample :=
  ⟨name, kind, p, code, m⟩

private def loop (body : Cmd) : Cmd := .loop [[.owned 1]] body

def basic : List Sample := [
  sample "initialized" .blank (actions [.store 1, .read]),
  sample "empty" .blank (act .read) "CX2007",
  sample "one-arm" .blank (.seq (.fork (act (.store 1)) .skip) (act .read)) "CX2007",
  sample "other-arm" .blank (.seq (.fork .skip (act (.store 1))) (act .read)) "CX2007",
  sample "both-arms" .blank (.seq (.fork (act (.store 1)) (act (.store 1))) (act .read)),
  sample "verified" .scalar (act .read) "" .verified,
  sample "shared-pair" .scalar (actions [.share 0, .share 1, .via 0, .via 1]),
  sample "shared-write" .scalar (actions [.share 0, .store 1, .via 0]) "CX2008",
  sample "shared-expired" .scalar (actions [.share 0, .via 0, .endShare 0, .store 1, .read]),
  sample "exclusive-overlap" .scalar (actions [.claim 0, .claim 1, .edit 0, .edit 1]) "CX2001",
  sample "exclusive-reuse" .scalar (actions [.claim 0, .edit 0, .endClaim 0, .claim 1, .edit 1]),
  sample "view-invalidated" .vector (actions [.share 0, .resize 0, .via 0]) "CX2003",
  sample "view-released" .vector (actions [.share 0, .via 0, .endShare 0, .resize 0]),
  sample "view-branch" .vector
    (.seq (act (.share 0)) (.seq (.fork (act (.resize 0)) .skip) (act (.via 0)))) "CX2003",
  sample "spent" .text (actions [.consume, .read]) "CX2002",
  sample "reinitialized" .text (actions [.consume, .store 1, .read]),
  sample "conditional-move" .text (.seq (.fork (act .consume) .skip) (act .read)) "CX2002",
  sample "restored-after-join" .text (.seq (.fork (act .consume) .skip) (actions [.store 1, .read])),
  sample "loop-move" .text (loop (act .consume)) "CX2002",
  sample "loop-restored" .text (loop (actions [.consume, .store 1])),
  sample "deref-ungranted" .pointer (act (.raw .pointer_deref)) "CX1003",
  sample "deref-granted" .pointer (.grant .pointer_deref (act (.raw .pointer_deref))),
  sample "ffi-granted" .pointer (.grant .ffi (act (.raw .ffi))),
  sample "ffi-wrong" .pointer (.grant .pointer_deref (act (.raw .ffi))) "CX1011",
  sample "deref-wrong" .pointer (.grant .ffi (act (.raw .pointer_deref))) "CX1003",
  sample "nested-grants" .pointer
    (.grant .pointer_deref (.grant .ffi (actions [.raw .pointer_deref, .raw .ffi]))),
  sample "inner-expired" .pointer
    (.grant .pointer_deref (.seq (.grant .ffi (act (.raw .ffi))) (act (.raw .ffi)))) "CX1011",
  sample "branch-grants" .pointer
    (.fork (.grant .pointer_deref (act (.raw .pointer_deref))) (act (.raw .pointer_deref))) "CX1003",
  sample "grant-expired" .pointer
    (.seq (.grant .pointer_deref (act (.raw .pointer_deref))) (act (.raw .pointer_deref))) "CX1003",
  sample "verified-grant" .pointer (.grant .pointer_deref (act (.raw .pointer_deref))) "CX1100" .verified,
  sample "verified-unused-grant" .scalar (.grant .ffi .skip) "CX1100" .verified,
  sample "grant-empty" .blank (.grant .pointer_deref (act .read)) "CX2007",
  sample "grant-index" (.array 4) (.grant .pointer_deref (act (.index 4 4))) "CX3001",
  sample "grant-consume" .text (.grant .pointer_deref (actions [.consume, .read])) "CX2002"
]

def bounds : List Sample := (List.range 4).flatMap fun k =>
  let n := k + 1
  (List.range (n + 2)).map fun (x : Nat) =>
    let i : Int := (x : Int) - 1
    sample ("array-" ++ toString n ++ "-at-" ++ toString i) (.array n) (act (.index i i))
      (if 0 ≤ i ∧ i < n then "" else "CX3001")

def numbers : List Sample := [
  sample "range-valid" (.array 5) (act (.index 0 4)),
  sample "range-upper" (.array 5) (act (.index 0 5)) "CX3003",
  sample "range-lower" (.array 5) (act (.index (-1) 4)) "CX3003",
  sample "sum-valid" .numbers (act (.numeric (.add ⟨-100, 100⟩ ⟨-50, 50⟩ i32))),
  sample "sum-upper" .numbers (act (.numeric (.add ⟨0, i32.hi⟩ ⟨0, 1⟩ i32))) "CX3008",
  sample "sum-lower" .numbers (act (.numeric (.add ⟨i32.lo, 0⟩ ⟨-1, 0⟩ i32))) "CX3008",
  sample "shift-valid" .numbers (act (.numeric (.shiftCount ⟨0, 31⟩ 32))),
  sample "shift-negative" .numbers (act (.numeric (.shiftCount ⟨-1, 31⟩ 32))) "CX3007",
  sample "shift-width" .numbers (act (.numeric (.shiftCount ⟨0, 32⟩ 32))) "CX3007",
  sample "div-positive" .numbers (act (.numeric (.signedDivRem i32 ⟨1, 99⟩ i32.lo))),
  sample "div-zero" .numbers (act (.numeric (.signedDivRem i32 ⟨0, 99⟩ i32.lo))) "CX3005",
  sample "div-min" .numbers (act (.numeric (.signedDivRem i32 ⟨-9, -1⟩ i32.lo))) "CX3005",
  sample "lossless-byte" .numbers (act (.numeric (.narrow ⟨255, 255⟩ u8))),
  sample "lossy-byte" .numbers (act (.numeric (.narrow i32 u8))) "-Werror=conversion"
]

def samples : List Sample := basic ++ bounds ++ numbers

end Strict.Fixtures
