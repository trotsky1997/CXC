-- SPDX-License-Identifier: Apache-2.0
import Strict.LocalInitialization

open Strict

private def start : World := [{}, {}]
private def onlyOne : Cmd := .fork (.step 0 (.store 1)) (.step 1 (.store 1))
private def both : Cmd := .fork
  (.seq (.step 0 (.store 1)) (.step 1 (.store 2)))
  (.seq (.step 1 (.store 2)) (.step 0 (.store 1)))
private def readBoth : Cmd := .seq (.step 0 .read) (.step 1 .read)

-- The two branches have mutually exclusive initialized roots. Joining
-- per-root "may be initialized" flags would incorrectly permit a use.
#guard !validate (.seq onlyOne (.step 0 .read)) .strict start
#guard !validate (.seq onlyOne (.step 1 .read)) .strict start
#guard !validate (.seq onlyOne readBoth) .strict start
#guard validate (.seq both readBoth) .strict start
#guard validate (.seq both readBoth) .verified start

-- Whole-object store can repair its own spent root, but not its sibling.
#guard validate (.seq (.step 0 (.store 1)) (.step 0 .read)) .strict [{phase := .spent}, {}]
#guard !validate (.seq (.step 1 (.store 1)) (.step 0 .read)) .strict [{phase := .spent}, {}]
#guard !validate (.seq (.step 0 (.store 1)) (.step 0 .read)) .strict [{phase := .retired}, {}]
#guard !validate (.seq onlyOne (.grant .pointer_deref (.step 0 .read))) .strict start
