# The base's documentation

clos2-nx: these are the pages of the [ultimate base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) this port was made from. This game's own pages are
[clos2-notes.md](clos2-notes.md), [clos2-near-exact.md](clos2-near-exact.md) and [clos2-progress.md](clos2-progress.md). The base's pages on starting, rebasing and syncing
a port, its records of other games, and its folders `natives/`, `shaders/` and `tools/renut_patches/` are not kept here: links to them lead to the base.

The pages in this folder: where to start, what each page is, and how they are kept. The [repository's README](../README.md)
is the summary of the base itself.

The base builds Beautiful Katamari as checked in, so the names and numbers in these pages are Katamari's unless a page
says otherwise. A new port's differ wherever they name the game: its manifest, its shader finder, its tomls.

## Where to start

| To | Read |
| --- | --- |
| Build the base | [building.md](building.md): the game files, code generation, the shaders, the Switch builds, PGO, the installer, tests |
| See what the base changed from katamari-nx 1.0.1 | [changelog.md](changelog.md), a line per port, then the port's full row in [ultimate-fixes.md](ultimate-fixes.md) |
| Find out why a switch is off, or turn one on for a game | [off-by-default.md](off-by-default.md) |
| Check that the Switch build's one flush mode (CG-13, on) suits a game | `tools/cg13_census.ps1` on the PC build: [building.md](building.md) section 6, [off-by-default.md](off-by-default.md) section 2 |
| Fix a picture bug | A RenderDoc capture first: [porting-a-360-game-prompt.md](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base/blob/main/docs/porting-a-360-game-prompt.md), appendix B, with Katamari's depth-of-field blur in [katamari-notes.md](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base/blob/main/docs/katamari-notes.md) as the worked example |
| Run a build on the console | [porting-a-360-game-prompt.md](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base/blob/main/docs/porting-a-360-game-prompt.md), appendix A (sys-botbase, sys-ftpd-light, `tools/switch_remote.py`); [building.md](building.md) section 6 on measuring |
| Take the base's later ports into a port | [building.md](building.md) section 7 (`tools/ult_port_sync.py`), then each port's row in [ultimate-fixes.md](ultimate-fixes.md) |
| Make the game's CPU side faster | [hand-and-machine-optimising-guide.md](hand-and-machine-optimising-guide.md) (sasrt-nx's, with the later tools), then [optimising-functions.md](optimising-functions.md) (the method in full) and [sasrt-batch-cc2.md](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base/blob/main/docs/sasrt-batch-cc2.md) (register liveness, stack forwarding, the calling-convention traps) |
| Stop the game code waiting for memory (its data fetched before it asks) | [memory-predictor.md](memory-predictor.md): what it is worth, how to make a game's own rules on the PC and fit the predictor to its code, what it costs, what lost |
| Take load off the render thread | [render-thread-turn-offs.md](render-thread-turn-offs.md): the keys a port turns off when its own console log shows a 0 over whole gameplay sessions, and the measurements a player's build turns off |
| Compile the game's shader variants before the console asks, or make the shader cache smaller | [shader-variant-predictor.md](shader-variant-predictor.md): the variant predictor (the whole game's variants from one recorded session), the resolution copies, the compressed (version 2) DKSH cache, and the installer's coverage levels |
| Make the game's files smaller on the SD card | [media-compression.md](media-compression.md): H.265 movies, Opus audio, LZ4 / ZXC packing, every format the ports met, the encoder settings, the traps |
| Tell players how to use mods, or make a port ready for them | [mods.md](mods.md): the `mods` folder beside the program, where a mod's file goes, archives with an index of their own |
| Show the game on a computer with Switch Frame Tap | [switch-frame-tap.md](switch-frame-tap.md): what the base does for it, and the log lines to look for |

## Every page

Three kinds of page: a **guide** applies to any port and is kept current; a **reference** grows with every port; a
**record** is one port's notes as they were written, with that game's dates and numbers, and a note at its top says
what in it still applies.

| Page | Kind | What is in it |
| --- | --- | --- |
| [bolt-switch.md](bolt-switch.md) | Guide | LLVM BOLT on the Switch: the RENUT_SWITCH_BOLT layout, the patched llvm-bolt (WSL), the Switch instrumentation runtime and its SD dumps, the probe, what Katamari found, what is verified |
| [building.md](building.md) | Guide | The tools, the game files, code generation and the shader translator, the shaders, the Switch builds (LTO, PGO, the shader package), the installer, tests (PC verify, Ryujinx, the guard, the difftests, the console, RenderDoc), taking the base's later ports |
| [shader-variant-predictor.md](shader-variant-predictor.md) | Guide | The variant predictor, `--res-copies`, the version 2 DKSH cache with its dictionary, the installer's 95 % / 99 % coverage, ssasr-nx's measurements and the review notes for the base |
| [ultimate-fixes.md](ultimate-fixes.md) | Reference | Every port by number: its source and commit, the evidence, what was run here, its switch. Also the test runs of 2026-11-07/08, the hooks that need a game's own function address, what sasrt-nx reported, what was left out and why, and what is not done yet |
| [changelog.md](changelog.md) | Reference | One line per port from port 44 on (ports 1-43 are the first round, in the README's "What's in it") |
| [off-by-default.md](off-by-default.md) | Reference | The switches that are off and why: fixes that break another game's picture, faster forms that are not exact, speed-ups the console measured as slower or as no gain, trials |
| [render-thread-turn-offs.md](render-thread-turn-offs.md) | Reference | blur-nx's (2026-11-20): the render thread's per-game checks and the job threads' tags check a port can turn off, each with its cost, the log line that decides it and what the ports found; the measurements a player's build turns off |
| [switch-frame-tap.md](switch-frame-tap.md) | Guide | Switch Frame Tap (the game on a computer): what goes wrong without the base's ports 1248-1249, the keys, the log lines |
| [hand-and-machine-optimising-guide.md](hand-and-machine-optimising-guide.md) | Guide | sasrt-nx's guide (2026-11-11): measuring first, machine copies, the order that paid off, a checklist for one function. Its section 3, hand natives, is tabletennis-nx's (2026-12-28): which functions, the plan before any code, ten worked patterns, the cycles, the bench |
| [optimising-functions.md](optimising-functions.md) | Guide | The hot-function method written for Katamari: the machine track, the hand track, console profiles, checking, measuring, PGO |
| [memory-predictor.md](memory-predictor.md) | Guide | The prefetch rules of game-code batch 3: the kinds of rule, the learned ones, recording a game on the PC, the model and the search, checking on the console, the costs, what was tried and lost |
| [media-compression.md](media-compression.md) | Guide | sasrt-nx's (2026-11-23), from twelve ports: the files the SDK reads in a game file's place (port 259), LZ4 against ZXC, H.265 movies (CRI SFD and USM, ASF with WMV3 or VC-1, Bink 1), Opus from raw PCM, XMA1 / XMA2, Wwise, XACT, Blur's `.baf` and CRI ADX, each port's results, the traps, what the base still lacks |
| [mods.md](mods.md) | Guide | The mods folder (port 1950): for players, and for whoever makes a port |

## Elsewhere

| Where | What is in it |
| --- | --- |
| [app/README.md](../app/README.md) | The app's layout (the game layer, Renut's renderer, the shader translator, plume) and reNut's credits |
| [sdk/README.md](../sdk/README.md) | The ReXGlue SDK fork and its Horizon (Switch) layer |
| [tools/difftest/README.md](../tools/difftest/README.md) | The shader difftests: a pass checked bit for bit on random inputs |
| [renut-nx's docs](https://github.com/ChanseyIsTheBest/renut-nx/tree/master/docs) | The method docs the base was built on: the renderer guide, the enhancements reference, deko3d, PGO and LTO |
| [katamari-nx](https://github.com/ChanseyIsTheBest/katamari-nx) | Katamari's console run breakdowns and progress log |

## Keeping these pages

- A port of a fix gets its row in [ultimate-fixes.md](ultimate-fixes.md), its line in [changelog.md](changelog.md), and,
  when its switch is off, a row in [off-by-default.md](off-by-default.md) (its "Keeping this page" has the rule).
- A guide changes with the code it describes, in the same commit.
- A record stays as its port wrote it. When it goes stale, say so in its top note; do not rewrite it.
- Dates are written out (2026-11-13), not "today" or "last week".
- No personal details: no names, e-mail addresses, home network addresses or user-profile folders. The console's
  address is `<CONSOLE_IP>` in the guide and `out/switch_host.txt` on your own PC (`out/` is not committed).
