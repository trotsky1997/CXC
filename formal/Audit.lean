-- SPDX-License-Identifier: Apache-2.0
import Strict
import Lean

open Lean Elab Command

-- Check the transitive proof dependencies, including imported library lemmas.
run_cmd do
  let audited := #[
    ``Strict.LowIRTestedDivision.divide_nonnegative, ``Strict.LowIRTestedDivision.remainder_nonnegative,
    ``Strict.LowIRScaledCounter.step_sound, ``Strict.LowIRScaledCounter.recurrence_sound,
    ``Strict.LowIRScaledCounter.shared_step,
    ``Strict.LowIRUnsignedRange.subtraction_order, ``Strict.LowIRUnsignedRange.endpoints_sound,
    ``Strict.LowIRUnsignedRange.high_no_wrap, ``Strict.LowIRUnsignedRange.accepted_result,
    ``Strict.Numeric.check_iff, ``Strict.endpoints, ``Strict.allows_iff, ``Strict.preserves,
    ``Strict.live_loan_blocks_invalidation, ``Strict.consumed_unreadable,
    ``Strict.other_store_cannot_initialize, ``Strict.same_store_initializes,
    ``Strict.end_one_share_retains_other, ``Strict.end_last_share_allows_resize,
    ``Strict.raw_requires_grant, ``Strict.actual_index_safe, ``Strict.sound,
    ``Strict.OptionalRef.sound, ``Strict.OptionalRef.lifetime, ``Strict.OptionalRef.engaged,
    ``Strict.OptionalRef.exchange_snapshot, ``Strict.OptionalRef.stale_origin,
    ``Strict.OptionalRef.update_covers, ``Strict.OptionalRef.swap_groups_covers,
    ``Strict.OptionalRef.forgotten_sibling,
    ``Strict.OptionalRef.call_covers, ``Strict.OptionalRef.unknown_call_needs_both,
    ``Strict.OptionalRef.call_engaged, ``Strict.OptionalRef.onPresence_covers,
    ``Strict.OptionalRef.stale_presence, ``Strict.OptionalRef.two_calls_cover,
    ``Strict.LowIRMask.keep_mask, ``Strict.LowIRMask.clear_mask,
    ``Strict.LowIRAffine.advance_sound, ``Strict.LowIRAffine.collect_sound,
    ``Strict.LowIRAffine.summarize_sound, ``Strict.LowIRAffine.same_scale_difference,
    ``Strict.LowIRNarrow.trunc_sub, ``Strict.LowIRNarrow.trunc_commutes,
    ``Strict.LowIRNarrow.substitute_low_operands, ``Strict.LowIRNarrow.zero_extended_operands,
    ``Strict.Address.sound, ``Strict.Address.fallback, ``Strict.Address.failed_operand,
    ``Strict.Address.weak_counterexample, ``Strict.Address.weak_delegates,
    ``Strict.Transport.widen, ``Strict.Transport.combine, ``Strict.Transport.captures,
    ``Strict.Transport.sound, ``Strict.Transport.authorized, ``Strict.Transport.cleared_source,
    ``Strict.Transport.allow_max, ``Strict.Transport.choose_destination,
    ``Strict.Transport.bundle_destination, ``Strict.Transport.branch_destination,
    ``Strict.Storage.binding_lifetime, ``Strict.Storage.local_target,
    ``Strict.Storage.covers, ``Strict.Storage.safe_return, ``Strict.Storage.self_rebind,
    ``Strict.Storage.replace, ``Strict.Storage.split_escape, ``Strict.Storage.promotion_checks_input,
    ``Strict.Effects.revoke_valid, ``Strict.Effects.may_alias, ``Strict.Effects.sibling,
    ``Strict.Effects.join_valid, ``Strict.Effects.finish_valid, ``Strict.Effects.sound,
    ``Strict.Effects.authorized, ``Strict.Effects.cleanup_counterexample,
    ``Strict.Effects.frame_compose, ``Strict.Effects.revoke_compose,
    ``Strict.Effects.sequential_frame_valid,
    ``Strict.Range.allow_iff, ``Strict.Range.no_user_access, ``Strict.Range.walk_exists,
    ``Strict.Range.walk_count, ``Strict.Range.complete, ``Strict.Range.weak_counterexample,
    ``Strict.Movement.consumes_iff, ``Strict.Movement.selected_path,
    ``Strict.Movement.may_consume_rejects_read, ``Strict.Movement.copy_preserves,
    ``Strict.moved_owner_can_retire, ``Strict.moved_owner_cannot_protocol_close,
    ``Strict.moved_retirement_no_reopen,
    ``Strict.Movement.restore_unique, ``Strict.Movement.restore_both_candidates,
    ``Strict.Movement.restore_first_not_enough, ``Strict.wellFormed_iff, ``Strict.validated, ``Strict.validated_verified,
    ``Strict.ended_share_unreadable, ``Strict.ended_claim_unreadable,
    ``Strict.Safe.authorized, ``Strict.verified_closed, ``Strict.reject_bad_path,
    ``Strict.Protocol.exactly_once, ``Strict.Parallel.two_tasks,
    ``Strict.Examples.leak_is_additional_policy,
    ``Strict.Counterexamples.weak_join_accepts,
    ``Strict.Counterexamples.corrected_join_rejects,
    ``Strict.Counterexamples.weak_one_iteration_accepts,
    ``Strict.Counterexamples.corrected_loop_rejects,
    ``Strict.Counterexamples.weak_index_counterexample,
    ``Strict.Counterexamples.weak_grant_counterexample]
  for decl in audited do
    let deps ← collectAxioms decl
    for dep in deps do
      unless #[``propext, ``Quot.sound].contains dep do
        throwError "unexpected dependency {dep} in {decl}"
  IO.println s!"Audited {audited.size} theorems"
