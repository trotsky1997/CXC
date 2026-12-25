-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Value-only arithmetic portion of IntegerPatterns::narrow_truncation.
An unflagged modular add/subtract/multiply depends only on the retained
low bits. This does not model flags, poison, wide operand selection,
side effects, shifts, lane legality or native machine instructions.
-/
namespace Strict.LowIRNarrow

inductive Arithmetic where
  | add
  | sub
  | mul

def evaluate {w : Nat} (op : Arithmetic) (x y : BitVec w) : BitVec w :=
  match op with
  | .add => x + y
  | .sub => x - y
  | .mul => x * y

theorem trunc_sub {wide narrow : Nat} (fit : narrow ≤ wide) (x y : BitVec wide) :
    (x - y).setWidth narrow = x.setWidth narrow - y.setWidth narrow := by
  apply BitVec.eq_sub_iff_add_eq.mpr
  calc
    (x - y).setWidth narrow + y.setWidth narrow =
        ((x - y) + y).setWidth narrow := (BitVec.setWidth_add (x-y) y fit).symm
    _ = x.setWidth narrow := by rw [BitVec.sub_add_cancel]

theorem trunc_commutes {wide narrow : Nat} (fit : narrow ≤ wide)
    (op : Arithmetic) (x y : BitVec wide) :
    (evaluate op x y).setWidth narrow =
      evaluate op (x.setWidth narrow) (y.setWidth narrow) := by
  cases op with
  | add => exact BitVec.setWidth_add x y fit
  | sub => exact trunc_sub fit x y
  | mul => exact BitVec.setWidth_mul x y fit

theorem substitute_low_operands {wide narrow : Nat} (fit : narrow ≤ wide)
    (op : Arithmetic) (x y : BitVec wide) (lowX lowY : BitVec narrow)
    (selectedX : x.setWidth narrow = lowX)
    (selectedY : y.setWidth narrow = lowY) :
    (evaluate op x y).setWidth narrow = evaluate op lowX lowY := by
  rw [trunc_commutes fit, selectedX, selectedY]

theorem zero_extended_operands {wide narrow : Nat} (fit : narrow ≤ wide)
    (op : Arithmetic) (x y : BitVec narrow) :
    (evaluate op (x.setWidth wide) (y.setWidth wide)).setWidth narrow =
      evaluate op x y := by
  rw [trunc_commutes fit, BitVec.setWidth_setWidth_of_le x fit,
    BitVec.setWidth_setWidth_of_le y fit, BitVec.setWidth_eq x, BitVec.setWidth_eq y]

end Strict.LowIRNarrow
