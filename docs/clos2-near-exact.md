# Lords of Shadow 2: what is not exact, counted on this game

From one census run on the PC (`tools/cg13_census.ps1` with the porting prompt's keys): `out/pc_runs/census1`, 2026-12-24, 04:06 to
04:31, 1,496 s of game time at a full 30 frames a second. Scenes: the title and menus, the throne room of the first chapter (its
fights, the block, counter and feeding lessons, several deaths and reloads). A second run, `out/pc_runs/census2` (06:07 to 06:31, the
second code pass's program), counted the Revelations package: its title, its opening scene, the snowy courtyard, the bat swarm and 20
minutes of climbing on the tower. **Nothing of chapters 2 and later is counted yet.**
Switches: docs/off-by-default.md and the porting prompt's step 7. "Cleared" means the census allows it; "on" means built or set so.

## Checks that must be 0

| Check | Looked at | Differences |
|---|---|---|
| Delta layout guard | 32 looks, 4,096 marked groups, 471 changed | 0 unmarked; retired |
| r1 mirror | 12,483,701,372 calls | 0 |
| Stack forwards against the real load | 686,925,747 | 0 |
| Call reload forwards against the real load | 8,648,374 | 0 |
| Flush-mode checks proven redundant | 5,146,207,912 | 0 had to switch |
| Loads folded to read-only constants | 1,884,472,351 | 0 |
| Critical section owners from the PCR | 28,518,682 | 0 |

The Revelations run (`census2`): r1 mirror 1,282,804,479, stack forwards 535,212,824, call reload forwards 10,706,301, flush-mode
checks 4,288,958,070, folded constants 1,300,733,621, promoted indirect calls 277,826,986, critical section owners 29,289,051, delta
layout guard 4,096 marked groups with 543 changed: **0 differences in every one**.

The same checks in a second run (`prof1`, the profile run in the same room, about 30 minutes): r1 mirror 4.87 billion calls, stack
forwards 274.6 million, call reload forwards 3.4 million at the time they were read: 0 differences.

The check build (`app/out/pc_check`, run `check1`, 2026-12-24, 09:36 on: title, throne room, fights):

| Check | Looked at | Differences |
|---|---|---|
| Late forms: addresses of stack vectors | 334,008,010 | 0 |
| Late forms: lanes and words read from a vector | 17,811,381 | 0 |
| Merged vector loads | **0 ran** | see below |

**Merged vector loads never run in this port.** 16 copies contain some, 15 of them inside the bodies of 82681C00 and 82681CD8 (Direct3D's
writers of the float constants), and since the fourth code pass a hand-written native stands in front of those bodies (compared call by
call in the verify runs). The 16th, 82B97EF8, was never entered in any run. So nothing is proven here about the merged loads
themselves; Dragon Age II compared 147 million with the same tool, 0 differences.

**The elided stack stores (d).** With the marker word 0xDEADBEEF in every stack word whose store could be left out, 56 places read one
back (13 of the first 53 are the compiler's stack probe, 8295B454, which throws the value away; the others were not looked up). No fault and nothing odd
in the picture. **Verdict: BANJO_GEN_LR_MOVES_ELIDE, BANJO_GEN_NV_SAVES_ELIDE, BANJO_GEN_BACK_CHAIN_ELIDE and SASRT_HOT_LR_ELIDE
stay off**, as they are in the package.

## One flush mode (CG-13, `BLUR_FPCR_ONE_MODE`, on in the Switch build)

About 303,000 mode switches and 152,000 FPU regions a second. 103 of the first 105 windows met denormals: at most 3,330 regions and
13 cold paths a second. Only three places in the game's own code made them (counts of those 105 windows); everything else in the list
was the port's own check at the start:

| Site | Regions | What it does with the value |
|---|---|---|
| sub_8223A130 | 1,699,371 (96.7 %) | the product of two 4x4 matrices: sums of products, stored for vector code |
| sub_8227C080 | 43,784 | sine and cosine of angles into a rotation |
| sub_82535758 | 347 | a step of the physics |

In the Revelations run (143 windows, 141 with denormals, at most 2,361 regions a second; the sites are counted by the innermost
function, because the second code pass has these functions inside their callers):

| Site | Regions | What it does with the value |
|---|---|---|
| sub_8223A130 | 265,781 (89.8 %) | the matrix product again |
| sub_82753520 | 8,822 (3.0 %) | the sound mixer: samples that small are far below hearing |
| sub_8227C080 | 6,430 (2.2 %) | the sine and cosine rotation again |
| sub_82850660 | 1,550 (0.5 %) | adds up the weights of a grid (a blur's kernel): a weight that small adds nothing |
| six physics functions (82743BD8, 82536258, 82742460, 82776250, 82776410, 82741DC8) | 880 in 24 minutes | not read one by one |
| the port's own check at the start | 12,472 (4.2 %) | on purpose |

The throne room's three were read in the code. None divides by the flushed value, takes a root of it or compares it, and what they store goes
into vector multiplies, which flush denormals on the Xbox as well. **Verdict: keep the one flush mode.** Read from the code, not
proven by a comparison of two runs.

## The switches

| Switch | Census (the throne room's run; the Revelations run below) | Verdict |
|---|---|---|
| near-exact #1, signalling NaNs at float copy stores | 0 | cleared, not built |
| #2, NaNs into float-to-integer conversions | 0 | cleared, not built |
| #5, integer compares copying XER[SO] = 1 | 0 | cleared, not built |
| #17, divisions by zero, INT_MIN / -1 | 0 | cleared, not built |
| #41, float compares with a NaN | 0 | cleared, not built |
| #42, vector max / min with a differing lane | 278,393 of 263,692,214 (0.1 %) | **off** |
| #32, words written by guest compare-and-swaps | 144 words, 113 by one thread only | nothing decided |
| Denormal flush of float copies (`REX_SSASR_PURE_FLUSH`) | 5,077,383 | **off** |
| Relaxed floats (`SSASR_RELAXED_FLOATS`) | 8 of 5,036,809,178 single operations have an input that is not a single; for those 8 the relaxed result was the same | off: the user's decision. In this room it changes nothing |
| FPSCR rounding mode | written 2,174 times, always to nearest | nothing to do |
| `kernel_handle_lookup_striped` | about 2,800 to 3,400 lookups a second, 1 or 2 found the lock taken | on: census fine. Small effect at this rate |
| `kernel_critsec_direct_futex` (Switch only) | 4 to 11 waits a second | off: under what it needs |
| `thread_mutant_acquire_fast` | 0 to 6 mutant waits a second | off: under the 1,000 it needs |
| `thread_event_pulse_exact` | 0 PulseEvent, 0 SignalObjectAndWait | off, nothing to act on |
| `sasrt_gpu_skip_cull_both` | 0 pipelines cull both sides in 27 logs, the Revelations package among them | off: nothing to act on, and the picture is the same either way |
| `renut_edram_stencil` | deko3d only: acted 0 times in the emulator's logs of both scenes | left on, as the base has it, until later chapters are logged |
| `BLUR_NX_R1_ASSUME` | would raise the functions known to keep r1 from 27,688 to 52,165 | off: only `r1_local.py` reads that set, and its list is empty here, so it changes no code |
| `BLUR_LOCALIZE_ABI_TRUST` | `python tools/abi_breakers.py`: 119 of 52,561 functions change a preserved register they did not save | **off**: the promise it trusts is not kept here |

**The Revelations run says the same:** #1, #2, #17 and #41 0 again; #42 10,602 of 301,218,088; relaxed floats 0 inputs that are not
singles in 4,724,093,898; denormals through float copies 45,498; 200 words written by compare-and-swaps, 171 of them by one thread;
FPSCR written 642 times, always to nearest; 3,198 handle lookups a second with 3 finding the lock taken, 6 critical-section waits
and 5 mutant waits a second; no PulseEvent; no pipeline that culls both sides.

The cleared ones (#1, #2, #5, #17, #41) are cleared by two scenes. They stay unbuilt until later scenes are counted as well: a NaN that
turns up in chapter 5 would be changed without anyone noticing. `BLUR_NX_ONLY` / `BLUR_NX_SKIP` build them one by one.

## The log lines of steps 7 l and m

| Line | Found | Verdict |
|---|---|---|
| "changed with no mark" (the device's chunks), "marked compare ... SetFVF's" | 0 | nothing to do |
| "MmSetAddressProtect" (read-only requests) | 0 | `guest_readonly_as_readwrite` stays off |
| "renut_fetch_spec_hi_fallback", surface epoch raises | 0 | nothing to do |
| Vertex inputs or interpolators without a location | 0 | the colour switches stay off |
| "thread on no core", spin locks with another thread's r13 | 0 | nothing to do |
| Staged draws (N18) | 82,200 draws, 300 with a state tag, none alone | nothing to narrow |
| Ring draw runs | 29,833 runs of 197,823 draws | as the base has it |
| The device's threads | 1 device, 1 thread | `banjo_renut_deferred_chain` may be tried, with its verify |

## Still to do

| Check | State |
|---|---|
| The poison race (i) | **done**: on the second code pass (15 minutes in both scenes, notes section 19) and again on the final code (runs poison6a and poison6b, 2026-12-25: three scenes, no fault) |
| Loose loop barriers, NaN signs (e, f: `SSASR_NON_EXACT`) | **not needed now** (2026-12-25): a Switch build of its own and, for a release, a new training session, for a gain nobody has measured here |
| Chapters 2 and later | not counted. Needed only before one of the cleared switches above is built; the one flush mode, which is on, was judged from two scenes and is watched by playing the later chapters (notes section 42) |
