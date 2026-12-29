# Syncs with the ultimate base

What each sync with [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) took, how it was checked, and what is left. The newest first.

## 29 December 2026: 5c5e409a -> f06d9eab

**Taken:** all three commits, 2,566 files: `9c895ec8` (ports 988 to 2079), `1626d3d0` (port 2080), `f06d9eab` (ports 2081 and 2082, Beautiful Katamari 1.0.4). None left out.

### The merge

`tools/ult_port_sync.py --one-step` merged each file once over the whole range: 568 files merged without a conflict, 1,232 copied, 52 with conflicts, 20 for porting by hand,
693 left out (other games' files this repository does not carry), 1 deleted (`sdk/src/core/math_gcc.cpp`). This port's `sdk/tests/guest_memory_shortage_test` is gone too: `tools/tests/guest_memory_holes_test` is its wider form. After it every merged file was compared with the base's
newest, because the base had taken over much of this port's own work and a clean merge can leave both copies.

| Where | What was decided |
|---|---|
| Work of this port that is in the base now (trimmed targets, the second size of a resolve, a resolve's strips, the occlusion counts, guest memory holes, the MSAA rules: ports 990, 996, 1037-1040, 1060-1067, 1089, 1090, 1095, 1130, 1133, 1139, 1140, 1160, 1167-1169) | the base's form, this port's copy taken out |
| `gpu/d3d/d3d.h`, `d3d_native.h`, `d3d_native_setters.h`, `d3d_native_state.cpp` | this game's XDK values, for the new names as well (scissor, private states, vertex shader constants, the vertical blank's callback 0x4234 and count 0x4238, read in the game's own interrupt handler) |
| `gpu/render/draw.cpp` | the base's, with this game's full-screen vertex shader, the composite in two steps, the stencil put back where it is not zero, the resolve through a view |
| `gpu/render/ui_scale.*`, `banjo_renut_tuning.cpp`, `backend/present.cpp` | the base's, with this game's composite (`2704783DB3104059`) and its 1024x720 frames |
| `hooks/resource.cpp`, `hooks/device.cpp` | `D3DResource_AddRef` and `D3DResource_Release` through the base's new hook form, at this game's addresses |
| `XenosRecomp/shader_recompiler.cpp` | the base's; the order of a dot product stays on here |
| `game_menu.cpp`, `game_menu_text.h` | the base's new menu with this game's texts and resolutions |
| `sdk/` | the base's, but for live input in tests, the launch caller's log line and the Bink decoder |
| `app/CMakeLists.txt` | this game's name, version (1.0.1, not changed by a sync) and Bink |
| `tools/` | the base's, with this game's paths as defaults in the run scripts |
| `README.md`, `THIRD_PARTY_NOTICES.md`, `docs/` | merged; the base's documents on other games stay out, as before |

**HAND files.** Ten of the twenty are ported. The other ten are not in this repository on purpose: Katamari's movie decoder, texture tools and toml generator, Table Tennis' natives, DmC's
shader scan.

### Settings

| Key | Value here | Why |
|---|---|---|
| `renut_occlusion_last_known` | true (the base: false) | this port's own work, now port 1090: a light's glare no longer flashes through a wall while the GPU's count is on its way. This game keeps one query object for each light, so the last count is the same light's |
| `banjo_renut_present_16_9` | true by default | 1024x720 frames |
| `log_file_writer` | true | port 1590: no log means no writer, and a test's log no longer costs the game thread its writes |
| everything that is off in the base | off | no evidence of this game's own asks for it |


### Code generation

Made anew from the generator's output (`tools/code_pass.ps1`; 137 steps, about an hour), never on a processed tree. Four things in the base's batch 9 needed a repair here, each marked "clos2-nx" in the file:

| File | What happened | Repair |
|---|---|---|
| `tools/batch9/cc23.py` (rule 5562, `_BOTH`) | the pass never ended: a pattern could match each register two ways, 2^n tries on one copy with many registers | the pattern matches one way; the same lines are accepted |
| `tools/batch9/cb.py` (rule 5422) | StopIteration on a member with no register of its own; the runner took the whole rule back | that member is passed over, the rule runs |
| `tools/batch9/p.py`, `ca.py` (rules 541, 5808, the callees built in) | 17 copies did not compile: `undeclared identifier f___savegprlr_28`. A callee's members were found by names of the form `sub_...`; this game's register helpers are called `__savegprlr_NN`. Where the caller's copy had a helper of that name, the callee silently got that one, which another rule may have cut to fit the caller | the helpers travel with the callee and are compared like every member |
| `tools/batch9/ca.py`, `p.py` (rules 541, 5808) | one copy (8285F1D8) did not compile on the Switch: a callee was put in front of a member it calls, which nothing had declared yet | such a member is declared in front; `codegen_batch9_calls_test.py` counts the member's bodies, no longer its declarations |

The base's lists `app/busy_calls.txt` and `app/indirect_busy.txt` name Beautiful Katamari's functions. Both are this game's own now: the first from two counted PC runs on the tree in front of batch 9
(the gateway with Bernhard's Wing, the throne room's fight; `out/counts7_*.txt`), the second from the census of 25 December. `app/once_calls.txt` (rule 5812, a hint for the instruction cache) can be made from the same counts; the base has none
either, so it is left out until a console comparison.

`tools/copy_writeback_check.py` names 36 of 1,899 copies on the first tree, and should name none. Read by hand and with a stricter check of my own, none is a fault: 8 are returns of the PC's own guard
inside a macro's argument; most others are writes the check does not see (`REX_TINY(...)` and members write the context themselves, a real call settles the scratch registers); at 829B6E30 the context's older value is
the right one; at 822C12F0 and 826221A0 the next call writes the same registers before anybody reads them. The stricter check named five stores of an old r4 or r5 behind a real call (82249D20, 822A6D90, 82332B10,
82840848, 8294B000), which the calling convention lets a call destroy. The proof is the guard run below: every copy against its original.

### Shaders

uam and the translator changed, so all of it was made again: 5,818 shaders, none failed. 1,031 texts differ from 1.0.1's, all in one way (`clamp(log(x), min, max)` is `max(log(x), min)` now; the same result).
The list of known draws took in the new runs' (4,220 records). The cache made ahead has 78,031 shaders (74,097 before; the predictor also changes one word at a time now, port 1983), 97 MB packed, read back equal.
Checked against the program: of the 885 shaders it compiled with an empty cache, the tool's set from the same list has 880. In the docked run with the new cache no draw waited for a shader and 6 were compiled in the
background (1.0.1 with its own cache, handheld: 19).

### Hand natives

Counted by the guide's section 3 with `tools/native_bench/cycles.py`: the same functions out of two whole Switch programs, one with the natives and one with machine copies in their place, on made-up calls of many lengths
(Cortex-A57 cycles a call; every result equal). The counter did not know a table look-up over two registers written as a range; two lines in `cycles.py`. **27 before, 12 now.**

| Native | Native | Copy | | Verdict |
|---|---|---|---|---|
| memcpy 82957E60 | 76 | 440 | 17 % | stays |
| block copies 826A5530, 826A4CD4, 826A51A0, 826A49B0 | 624, 387, 624, 387 | 2,216, 1,294, 1,905, 1,104 | 28 to 35 % | stay |
| vertex and pixel shader constants 82681C00, 82681CD8 | 62, 63 | 138 | 45 % | stay |
| block copy 826A5A50 | 218 | 355 | 61 % | stays |
| memset 82957470 | 71 | 79 | 90 % | stays: 14 against 26 to 32 at 16 to 64 bytes (about half), 67 to 73 % at 100 to 128; from 256 bytes the stores themselves set the time |
| strchr, _stricmp, strrchr 82958610, 829601E0, 82958D80 | 30, 92, 42 | 42, 120, 54 | 71 to 78 % | stay, **still to look at**: under the 80 % but far from the aimed 50 %; a byte a turn, sixteen would do it for long strings. How often the game calls them on the console is not known: the next profile says whether that is worth it |
| strncmp 82958410 | 75 | 92 | 81 % | out |
| sine 829579A8 | 89 | 96 | 93 % | out |
| memchr 8295F340 | 45 | 45 | 99 % | out |
| _fpclass 8295BC30 | 14 | 14 | 100 % | out |
| exp 8295E0E0 | 82 | 81 | 101 % | out |
| wcslen 8295EB80 | 53 | 42 | 125 % | out |
| descriptor byte swap 8297CFB8 | 48 | 32 | 150 % | out |
| memcmp 82BC4AE0 | 109 | 30 | 363 % | out: the generator makes a loop of whole words of it now |
| 82975728, 8295E328, 829637A0, 82964060, 82963970, 8295B480, 826A41E0 | | | | out: no loop and under 45 instructions |

`natives_find.py` on the base's larger library found no other native worth taking (memmove 82958CC0, the second memcpy 829582E8 and the state flush 82690680 stay out for the reasons in docs/clos2-notes.md).
What each native does otherwise and its two counts stand in its comment (`tools/clos2_library_natives.py` writes them).

### Checks

| Check | Result |
|---|---|
| Final code pass from the raw tree | 137 steps; 227 edits of batch 9, none taken back; 366 hooked functions, 0 bypassed; `built_ptr_scan` 0; `cold_callers` 0 |
| `copy_writeback_check` | 37 of 1,899 named, 4 by the stricter check (822C12F0, 823B1070, 826221A0, 829B6E30), all read: no fault |
| `fixed_ctx_check` on the Switch program | 52,569 functions, 0 change x27, 0 host functions call the game without the guard |
| PC, every call of every copy against its original (`banjo_cpu_verify`) | gateway and Bernhard's Wing 343,288,737 calls, the throne room's fight 383,644,575; 1,836 of the copies and natives reached; **0 differences** |
| PC without the guard, the gateway's save loaded six times | six times right, 0 error lines |
| Emulator, the final Switch program | throne room's fight handheld with `renut_direct_verify = true` (0 differ), gateway and Bernhard's Wing docked: the menu book right (the fix of 1.0.1), 0 error lines, no draw waited for a shader |
| Pictures against 1.0.1 | same route, same settings: the same. Only the pale lens spots on the gateway's floor lie elsewhere, as they do from load to load (console pictures of December too) |
| The base's 482 tests | 377 pass as they are, 68 more with a compiler this PC has; 12 fail in the untouched base here too; the rest is about other games' addresses or needs arguments (docs/clos2-progress.md, 29 December) |

**A trap in the guard.** The key is `renut_hot_guard_patience` since this sync (`banjo_hot_guard_patience` before). The old name is ignored without a word; the first guard run therefore reported the game's unlocked memory
statistics (8226D9A8, 8226D8C8) as differences, and the game stood still while it loaded: the main thread and a loader waited for the sound library's count of open requests to fall to 0. That count is raised and lowered
without an atomic operation inside three copies (826CAF48, 8270B8F8, 826C84D8). The guard runs each call twice and puts the old bytes back in between, so another thread's change in that moment can be lost. That it happened to
this very count is the likely reading, not a proven one; the two later guard runs and the six loads without the guard did not stand still. The Switch build has no guard.

### Left for later

- **On the console** (needs the user's word and a time arranged with the other ports): the synced program against 1.0.1 at the heaviest scene; `renut_direct` true against false, and false into the toml if it is faster; the port's new
  menu looked at (not seen yet: the PC's screen was asleep, and the captures hold the game's picture only); docked and handheld.
- `tools/stall_loads.py --write` needs a new console profile of ten minutes with the program and map it came from. `tools/runahead_rules.py` was run on the old misses: the best rule covers 0.75 % of the waits, so none is in.
- strchr, _stricmp, strrchr and memset's large blocks: natives still to look at (above).
- PGO + LTO: the profile no longer fits this code. This build is plain; a release needs a new training run, on the user's word. `app/out/renut_switch_release` (the installer's shaders) is made again then.
- No version change, nothing pushed, nothing released.
