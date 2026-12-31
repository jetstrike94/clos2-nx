# clos2-nx: notes on Castlevania: Lords of Shadow 2 (Xbox 360)

What this port found and decided about the game. Addresses are guest addresses of the executable **with its title update**.
Progress by time is in clos2-progress.md, the not-exact switches in clos2-near-exact.md.

## 1. The game and its files (2026-12-24)

- Title ID **4B4E084D** (Konami), media ID 2996007C, disc 0.0.0.4, title update **0.0.1.4**. `Game.exe`, base 0x82000000,
  image 0xEB0000 bytes. MercuryEngine 3 (MercurySteam). The brief's 434307DF is Devil May Cry 4's title ID.
- The brief's `000D0000` package holds one ISO, extracted to `E:/Lords of Shadows 2/game` (tools/extract_iso.py). The title update's
  `default.xexp` lies beside `default.xex` there, and the build is made on the updated code. Every address of the disc's code is
  different, so nothing found on the disc image may be reused.
- Four downloadable content packages (`dlc/`, a folder each; section 18), extracted. The first, translated copy of Revelations is kept in
  `dlc_old_fan_translation`.
- Data: `Data00.packed` (2.94 GB), `Data01`, `Music`, `English` and 645 Bink movies.
- Sections: .rdata 82000600, .pdata 82160400 (35,132 functions), BINKCONS 821A4E00, .text 821B0000-82C86A34, BINK 82C86C00, RADCODE 82C99C00,
  BINKBSS 82CA0000, .data 82CA6000, .tls 82DFC600.
- XDK libraries **2.0.21256**: D3D9, D3DX9 (with the HLSL compiler), XGRAPHC, XAUDIO2, XAPOBA, XWMAD, XMCORE, XMIC, XMP, XNET, XONLINE.
  Shadow of Mordor (shadow-nx) has the same version, so its hooks and device layout were the reference.

## 2. Paths of the brief that differ on this PC

- The base is `D:/renut-ultimate/base/renut_nx_ultimate_base`, the installer template
  `D:/renut-ultimate/installer/renut_nx_ultimate_installer`; `D:/Banjo kazooie port` is empty (its documents are in the base's docs).
- `ryu-data/katamari` does not exist; `ryu-data/clos2` is made from a sibling port's system folders, keys and firmware.
- `app/assets` is a junction to `E:/Lords of Shadows 2/game`; nothing of the game is in the repository.

## 3. The hook map

Tools: `tools/xdk_twin_match.py` (the same instructions as Shadow's function once addresses and branch targets are masked),
`tools/renut_hook_map_clos2.txt` (every address with its evidence), `tools/renut_hook_remap_clos2.py` (writes the hook lines),
`tools/clos2_hook_args.py` (the argument registers each function reads against the hook's: 0 functions read more than their hook takes, but
for SetTexture's and SetStreamSource's last argument, a mask of dirty bits the native setters do not need, as in Shadow).

- 85 of Shadow's 102 functions have exactly one twin; 105 hooks by hand and 222 state setters and getters from the tables (render states
  82CB57B0, sampler states 82CB5C70, 12 bytes each: getter, setter, default).
- **Shadow's "GetSurfaceLevel" is the volume form.** 8267A298 allocates 32 bytes (a D3DVolume); D3DTexture_GetSurfaceLevel is 8267A0E0
  (48 bytes, a D3DSurface).
- **Lock functions** with the unused second argument (82689A50, 82679948, 82679A20): bound with the `_unused_hook` forms.
- **D3DDevice_SetSurfaces** 8267DE28 (four calls, 827D22E4-827D259C): depth and four targets at once. The base had no hook for it;
  `D3DDevice_SetSurfaces_hook` in hooks/state.cpp.
- **Queries**: CreateQuery 8268FF58, Release 8268E1A8, Issue 8268E330, GetData 8268E5E0; the object is the layout the base's hooks read.
  Conditional survey and rendering (8268D250-8268D5A8) only write ring packets: everything stays visible.
- **The wait before Swap.** The game's frame end (827D2848) inserts a fence, then sleeps in 1 ms steps until GetSwapStatus (82687A58) says no
  swap is waiting for the display, resolves into one of two front buffers and swaps. A vertical blank callback (827D1B30) holds each swap for
  an interval of refreshes read from the game's settings (82CCBAF8). No interrupt runs under Renut, so D3DDevice_Swap_hook also sets the count
  of shown swaps (+0x4250). The game's own refresh interval is therefore not applied: the frame cap is the renderer's.
- No command buffers are recorded. BeginExport / EndExport run only inside D3D's Swap, which is replaced.
- Guest functions called by the renderer: GetCurrentThreadId 826A2220, XMemFree **82257D20** (the game's own; its XMemAlloc is 82257BC0, and
  D3D's 18 allocations go there).

## 4. The device layout

`tools/clos2_device_remap.py`: 184 places in 10 files, every rule equal to Shadow's, plus the export state (+0x3650..0x3658, seen in
BeginExport 82689258). Data words: VdGlobalDevice slot 820008F4, device caps 82087860, format table 82086CB8, full viewport 82086D38,
kGameNoLargePagesVa 82D41CD0, kHiZOwnerVa 82D406F8.

A base handoff patch carried Dragon Age II's numbers into `render/draw.h` (0x2EAC, 0x2FB0, 0x3234): put back before the remap.

## 5. Code generation

- setjmp 82961ED0, longjmp 829621A0 (identical code to Shadow's; 8 and 22 callers).
- Three leaf functions without .pdata are declared by hand (821C21B0, 824F54F0, 8225DC80): each is branched to from outside.
- `tools/pointer_fixpoint.py` declared the functions reached only through stored or built pointers (app/overrides.toml, with evidence).

## 6. Movies

645 Bink 1 files in game and dlc: 496 at 1280x720 15 fps without sound, 137 at 512x384 30 fps marked grayscale (flags 0x20000), the
rest 25-30 fps with sound. The decoder is linked in (BINK section); its plane decoder's caller is 82C93270, where
`app/src/cpu/clos2_bink_ffmpeg.cpp` can put FFmpeg's decoder. Off by default until both decoders' pictures are compared.

## 7. The archives and the shaders (2026-12-24)

- `.packed` archives (magic BFPK, tools/clos2_packed.py): kind 0 stored, kind 1 one zlib stream a file, kind 2 zlib in 64 KB blocks.
  Data00 (51,937 files) is kind 2, Music and English kind 0. The game's data is already compressed on the disc: packing it again saves nothing.
- The compiled shaders are files of Data00: `bmp/vsh/psb/**.x360.psb` (6,333) and `bmp/vsh/vsb/**.x360.vsb` (1,385), a short header and one
  0x102A11xx container at an odd offset. tools/clos2_shader_dump.py writes them to app/shaders: **871 vertex, 4,947 pixel**. A scan
  of every other file of every archive, the loose files, the DLC and the executable's image finds no more.
- The DLC's Data00 holds the same 7,718 files; one differs, `rendertarget/hdrcolorgrading.0532937b` (ps_927257E4CE12FC46): with the DLC
  the game's final colour grading is another shader. The installer has to read that one from the DLC's package.
- tools/clos2_shader_files.py lists where each is (offset, size, hash) for the installer.
- The executable links D3DX's HLSL compiler: whether it compiles anything at run time shows in the first runs' logs.

## 8. Resource memory and the controller (2026-12-24)

- The game's XMemAlloc (82257BC0) serves Direct3D's 18 allocation calls from a pool of 206 MiB of physical memory made at the start (82257AB0).
  Renut's resources come from it too and go back to its XMemFree 82257D20 (`clos2_resource_memory_from_game`, on): the pool has room for
  them, the kernel's heap may not.
- XInputGetState (826A2CF8) is called at 82498400 and 82498A54 only.

## 9. Movies and sound, measured (2026-12-24)

tools/clos2_bink_census.py reads every Bink header and frame table: 645 files, 1,089.8 MB, 1,280 s of play, of which 18.8 MB sound.

| Files | Shape | Size | Video rate |
|---|---|---|---|
| DarkBook, Trailer, 1_09_00_TV, Dragon, MercurySteam | 1280x720, 30 fps, 48 kHz sound | 669 MB | 8 to 20 Mbit/s |
| Credits | 1280x720, 24 fps, no sound | 152 MB | 14.7 Mbit/s |
| 0_08_* (4) | 1280x720, 25 fps, three sound tracks | 158 MB | 16.5 Mbit/s |
| Artwork (400) and the DLC's (96) | 1280x720, one second-long still each | 65 MB | 15.7 Mbit/s |
| Skills (95) and the DLC's (42) | 512x384, 30 fps, grayscale flag | 43 MB | 0.7 Mbit/s |

Sound: Music.packed is 107 Vorbis files, 282 MB, 130-140 kbit/s stereo; English.packed 100 Vorbis files, 6.7 MB; Data00 holds 1,295
more Vorbis files (99.5 MB, 5-6 % of them stereo at 130-146 kbit/s) and 8,731 mono XMA files (281 MB, 32 and 44.1 kHz). The Vorbis
files are decoded by the game's own code (recompiled), at rates where Opus would save little for a second loss of quality: left alone.

## 10. Calling convention (2026-12-24, on the raw generated code)

tools/cc_exit_census.py: 18,276 indirect call sites, 16 read a register the exit bound calls dead, all of them r0 (the debug trap
`twi 31,r0,22`, which only logs).

Left out of the exit census are those traps (`twi 31,r0,22`, a debug service the port never runs); without them no register is
read after an indirect call that the convention does not promise: 0 of 18,276 sites. The entry census says "none": no function
reached through a pointer reads v0 or v32-v63 before writing it. `SASRT_REG_LIVENESS_EXIT_ABI` and `HOOKS_ABI` stay at their
defaults (on).

## 11. Frame pacing and the vertical blank

- The game's own refresh interval is the word 82CCBAF8 (1 by default), taken from its settings "XBVSyncMode" (default 1) and
  "XBVSyncTearing" (default 0) when the device is made (827D2940) and reset (827D30BC). There is also a "LimitFPS" setting
  (827AF648: 0 by default, so off).
- Before each Swap the game waits until `D3DDevice_GetSwapStatus` (82687A58) says that no swap is pending (827D28B8). On the 360
  the vertical blank interrupt counts the shown swaps at device + 0x4250. The port's Swap hook sets that word equal to the
  count of swaps asked for: the render thread's own limit on frames ahead paces the game.

## 12. First boots (2026-12-24)

- **PC:** `D3DDevice_QueryBufferSpace` (8268A2F0) reads the allocator of the command buffer being recorded. Renut makes none, so
  the game called address 0 after its movies. Its only caller (827D2054) shows the numbers in a statistics page. The hook answers
  0 bytes used and 2 MB left.
- **Switch:** the game ended itself 14.5 s after its start, in `CThread::Create`'s own check
  `GetThreadPriority(m_hThread)==THREAD_PRIORITY_NORMAL`. `KeQueryBasePriorityThread` gave the host thread's priority; it now
  gives the increment the game set (`thread_query_guest_priority`, on).
- A failed check of the game (`8225B760`) writes its text into a stack buffer, then launches `game:\\default.xex` again
  (826A1DE0). `XamLoaderLaunchTitle` now logs its callers and that text: look for `[loader] text on its stack` first when the
  game ends by itself.
- The game plays its movies with its own Bink code, on both.
- It says "highly recommended you install the game to the Xbox 360 Hard Drive" at the first start: it sees a disc. Not a fault.


## 13. Light shafts stronger in Ryujinx: the emulator, not the port (RenderDoc, 2026-12-24)

**Seen:** the light shafts of the throne room are about 1.3 to 2 times as bright in Ryujinx as on the PC, without their fine grain.
**Draws:** the two shaft draws (1,968 and 2,004 vertices, vertex shader 87B8C869D9C492A2, pixel shader 9F2AD8946B09F1B4; PC event
1245, emulator event 2989). Vertices, constants and the first texture are the same on both.
**Cause:** the shader dims the shafts by `1 - noise x w`, the noise from a 32x32x32 volume texture of six mip levels that the game
fills with random numbers. In Ryujinx slices 1 to 31 are zero (`tools/rdc_slices.py`): its copy engine ignores the slice number.
The port sends the whole volume in one copy, which the console's engine takes. The base's workaround (fix 12,
`sasrt_renut_deko3d_volume_as_array`) covers volumes of one level only.
**So:** nothing to change. On the console, look at the shafts of the first room once: faint and grainy, as on the PC, is right.

## 14. The PC build and a sleeping screen

With the PC's screen asleep each present takes 500 ms: 3.8 fps, all of it in Swap's frames-ahead wait. The test scripts start the
PC build with `renut_vsync` off (`tools/play.py`, `run_pc.ps1`, `run_pc_rdc.ps1`).

## 15. Settings the logs of the first room decide (2026-12-24)

- **The frame's end** (`banjo_renut_diag_draw_log_s`, frame 2518 in the throne room): motion pass, motion blur, bloom, light shafts,
  then the final composite, a full-screen draw with pixel shader **2704783DB3104059**, then the HUD (588F9351EA802D51), two overlays
  and the last copy (3CE60B3347AEC370). `banjo_renut_smaa_after_ps` names the composite, so SMAA runs before the HUD.
  The game has no anti-aliasing of its own; SMAA is on because the base has it on, and the user keeps it on (section 27).
- **720 lines on the TV as well:** with the composite named, the base would draw gameplay at 1080 lines when docked. This port keeps
  the game's own 720 (`banjo_renut_render_height_docked = 720`) until a console test says otherwise.
- **Command buffers:** the game records none, so `ultimate_renut_replay_inherit_same = false` and `banjo_renut_tags_check = 256`
  save their checks. No stream was redeemed: `banjo_renut_stream_redeem = false`.
- `sasrt_gpu_skip_inert_draws` stays on: it left out 841 to 2,528 draws every 10 s.
- **The controller** is read first on the thread that swaps (300 of 300 frames), so `banjo_late_input` stays on.
- **XMA frame cache:** 92.3 % of the frames came from the cache over 25 minutes (17,080 of 18,496) with its 24 MB full and 1,425
  frames thrown out. 84 % in the first 15 minutes. Enough as it is.
- **Sound:** all six channels carry sound (speaker configuration 00010001).

## 16. Playing the first room by script

`tools/play.py` presses buttons and collects pictures; with `DA2_PC=<folder under app/out>` it drives a second copy of the program.
From the title: START, A, A, A, wait 14 s, START reaches the block lesson of the throne room's checkpoint. Holding LT answers it; the
counter lesson wants a block just before the hit, then X four to six times at an easy pace. `tools/pc_mem.py PID` finds and holds
a value in this port's own running game: the scripted fights keep Dracula's health full so that long runs do not end on the death page.
It is a test tool; nothing of it is in the port.

## 17. Smaller game files: what is possible, and what was decided (2026-12-24)

The disc's files are 4.31 GB, the largest Data00.packed (2,939 MB), the movies (1,090 MB with the DLC's) and Music.packed (282 MB).

| Kind | Now | Could be | Decided |
|---|---|---|---|
| Movies (645 Bink files) | 1,089.8 MB | about 360 MB as H.265, at the third other ports reached. An estimate: none was encoded | not done tonight: it needs FFmpeg with the Switch's hardware decoder (not installed here) and an H.265 encoder on this PC. Both are downloads: the user's decision |
| XMA sounds (8,731, mono) | 281 MB inside Data00.packed | perhaps 140 to 200 MB as Opus | not done: they lie inside the archive's zlib blocks, so the archive itself would have to be built again; at most about 3 % of the game |
| Vorbis (1,502 files: music, speech, effects) | 388 MB | little less at the same quality | left alone: the game decodes them itself, and a second loss would be heard |
| Everything else in the archives | zlib already | the same | nothing: LZ4 and ZXC would make it larger |

The page's installer therefore copies the archives and movies as they are.

## 18. The DLC (Revelations) on the PC (2026-12-24)

- The package is read in place from `dlc/` and shows up in the book's "Additional Content" page. From the pause menu: down four
  times, A, down, A, left (the question starts on "No"), A. It then starts its own title screen, with Alucard.
- The first copy of this package was a Russian fan translation: texts in code page 1251 drawn with the game's Latin letters
  ("Íàæìèòå START"). Only its `DataEnglish.packed` differed from the untouched package, which the user put in on 2026-12-24
  (08:36 by the folder's date): there the English texts come from `Data00.packed`. Every other file is the same, byte for byte, so what was measured,
  counted and profiled with the first copy holds. The one shader the installer reads from the package lies at the same place in both.

**The four packages** (all LIVE, signed, content ID right; the game opens them at the start as `root00` to `root03`):

| Package | Folder inside | What it is | Where it shows | Seen on the PC (run `dlc1`) |
|---|---|---|---|---|
| Dark Dracula Costume (25E8D7D7..., 57 KB) | DLC1 | a key: `content.dat` holds "100" | Configuration, Game Options, "Skin: Default / Dark" (A switches it) | white hair and beard |
| Relic Rune Pack (F59C8ED7..., 57 KB) | DLC2 | a key, the same | the relics menu (D-pad down), after the first relic drop | the game's variable `COD_2_Status` (82CEE9EC) is true, as the dark costume's `COD_1_Status` (82CEE6AC); the relics themselves: not yet, they come later in the game |
| Armored Dracula Costume (2AEC8B31..., 5.3 MB) | DLC3 | 45 textures, no shader | Additional Content, "Armored Dracula" | title, cut scene, corridor; goes with the dark skin |
| Revelations (38092AB4..., 827 MB) | DLC4 | Alucard's chapter | Additional Content, "Revelations" | menus and scenes in English |

The Switch build in Ryujinx (`emu8_dlc`) takes the four packages the same way: both costumes seen in the throne room, 28 to 30 fps.

With the armored costume in, "Revelations" is the third line of the Additional Content page (one step further down than above).

**On the console** (2026-12-24, 16:20 to 16:33, handheld, `out/console/run7`): all four packages opened; the armored costume at the title and in the throne room, the dark
skin on top of it, Revelations from its title through the opening scene, the courtyard, the bridge and the first bat cloud. No fault in the picture or the log. The rune pack
is loaded; its relics come later in the game. The courtyard: 36 fps, GPU 27.7 ms. **On the ledge after the bat cloud, for one 10 s line 27.8 fps with the GPU still at 27.8 ms**
(mean frame 36 ms, median 38): there the game thread is the limit, not the GPU. **Looked into (runs 8 and 9): it is
an event of the level itself.** Once, some 20 s after the landing, for 58 frames (2.7 s together) the main thread needs about 47 ms a frame instead of
25, and computes all the time (1 to 2 % waiting). Three runs of three had it, whatever the camera did; the PC's profile has the same burst of the same
functions for some 4 s (`out/pc_profile_slow2.log`, windows 90 and 91), where it costs too little to be seen. At that moment new sounds start (1,771 XMA
frames decoded against 4), the first controller rumble goes out, 20 pipelines are built and the draws a frame change (800, 670, 800); nothing of it is in
the pictures, so what the event shows is not known. What the frame has more: Lua 9.7 ms, small memory blocks 5.8, the calls between scripts and objects
5.4, the C runtime 3.5, ray tests and physics 3.3 (the groups are read off the functions' addresses); the render engine does less; the port's own code
0.02. Not the cause: loading, shader compiles, the garbage collector's thread, clocks, heat, the port's guard (not in the console's build). No single
function stands out (the first has 1.2 ms), so no hand-written copy mends it: only what makes the whole main thread faster does, that is PGO + LTO (step
9; it took the main thread from 9.81 to 5.18 ms a frame in the base's own measurement, docs/bolt-switch.md there; not measured in this game). To hold
30 fps in the event the main thread must get 30 % faster. **To sample one thread on the console:** `switch_profile_stacks = true`,
`switch_profile_stacks_ms = 1`, `switch_profile_stacks_thread = "Main XThread"` (9,500 samples in 10 s; without the last key 130), read with
`tools/main_thread_profile.py`.
20 shaders were not in the prebuilt cache (one of them held a draw up for 0.3 s); they are in it now. Revelations keeps its progress in a save folder of its own (`savegamedlc`);
costume and skin are in the main save.

## 19. The self-checks of the second pass (2026-12-24, PC)

| Run | Scenes | Copies reached | Calls compared | Differences |
|---|---|---|---|---|
| verify1 | title to the throne room's fights, 14 minutes | 1,358 of 1,362 | 240,008,793 | 3 functions, below |
| verify2, with `banjo_hot_guard_patience = 500` and the counters under the guard's lock | the same way, then the DLC's courtyard | 1,352 of 1,362 | 526,239,602 | 1 (the sine's slots); 53 more went away when made again |

| Function | What differed | Why it is harmless |
|---|---|---|
| 8226D8C8 | the word at 82CF22E0 | The allocator's statistics (bytes in use, blocks, sizes), one block for all threads, written without a lock. The copy loads and stores in the game's own order. With the lock around the check it never differs |
| 82753520 | a sample of a 256-sample audio block | The mixer reads a buffer that the XMA decoder's thread is filling. Once in 55,863 calls; with the patient guard never |
| 828A5E20 | stack bytes below its own frame | The save slots of the sine it calls (829579A8, a library native): the copy holds f30/f31 in locals. Nothing reads them after the return. The same kind as in Dragon Age II |

**`banjo_hot_guard_patience`** (`renut_hot_guard_patience` since the sync of 29 December 2026, the old name does nothing; new, off by default): a difference that repeated in the guard's three passes is made again up to that
many times, a millisecond apart. A wrong copy differs every time (the sine's slots: 503 of 503 passes); a writer on another thread
has gone. A test key: only the PC build and a guard build have the guard at all.

**Later passes.** verify3 (third pass, throne room and fights, 18 minutes): 411,404,238 calls compared over 1,437 of 1,459 copies, 1
difference (828A5E20 again). From the fourth pass on the sine has a hook of its own and showed the same slots itself: Blur's native
writes zeros there, because Blur's generated code keeps f30/f31 as locals. `tools/clos2_library_natives.py` now writes the registers'
bytes, as this game's original does, so the guard compares every call of the sine and its result.
verify5 (12 minutes, 268,806,923 calls, 1,456 copies and natives): one difference, the save slots of the block copy 826A4CD4 (r30, r31,
v64, v65 below its stack pointer, restored before the return). `ChunkFrame` in the same tool leaves those bytes for the three block
copies that have them, compiled only where the guard compares.
**verify6** (fourth pass, the packaged code, 14 minutes): 373,232,852 calls compared, 1,456 copies and natives reached and all still on,
**0 differences**. That sentence is about the calls the guard can compare to their end. **230,591,933 more calls stop at a call outside the
copy**; of these the guard compares only the registers and stores before that point: 230,591,891 the same, 410 only on a second
or third pass, and **42 differed in three passes in a row**.
verify7 (from the save after the throne room: corridor, chasm, climbing; new scenes): 256,761,726 compared to the end, 1,394 copies and
natives reached and all on, 0 differences; 161,170,070 stopped ones, 20 of them different three times in a row.

**Those 42 and 20.** All in functions that share memory with another thread: 82B82400 (takes an audio buffer over through `lwsync`),
8226E618, 8226D9A8 (the allocator and its counters), 826A35E8, 82895130, 82898610. `banjo_hot_guard_patience` now works for these
passes too, and verify8 asks whether they are races: a wrong copy would differ in all 503 passes. **verify8** (patience 500 for them too, title, menu and the corridor again, 16 minutes): 356,802,592 compared to the end, 0 differences; 230,683,248 stopped ones, **none stayed different** (632 went away when made again). At the rates of the two runs before, 29 to 42 would have. So those were races on shared memory, not wrong copies.

## 20. The memory predictor's rules (2026-12-24)

Made as docs/memory-predictor.md says, from three recordings of 36 million accesses in one run of the recorder: two in the throne
room's fight (the search used these) and one in the DLC's courtyard (the test, which the search never saw).

- **This game waits little for memory:** 25 to 29 % of the time of its busiest waiting thread, 2 to 10 % on the others that matter.
  (The guide's games: 43 % for Katamari's main thread, 26 % for PGR4's.)
- **Prefetch rules:** 11 kept (`app/src/cpu/hot/prefetch_ahead.txt`), 2.4 % of the modelled cycles in the first room, **1.4 % in the
  courtyard** (thread 1 -3.3 %, thread 8 -5.8 %, thread 3 -0.9 %). A quick search: `--top 40 --rounds 1`.
- **The trail** (`memory_trail`): 446 loads, 76 % of the waits, by the guide's quick way from the recorder's list. It gained nothing on
  the console in Dragon Age II, so `configs/renut_no_trail.toml` is in the package for an A/B. **Seen in run 8 (no A/B):** when its judge
  took it off LUAGC (its own measure: +2.0 % CPU a visit) and gave it to the main thread, the main thread went from 24.8 to 24.1 ms a frame on the
  ledge and from 22.2 to 20.9 ms looking away, LUAGC from 21 to 14 % of a core. At the start it follows LUAGC for minutes. An A/B candidate: no trail
  for LUAGC, or none at all.
- **Run-ahead rules: none.** 64 candidates; one covers 0.75 % of the waits that are left, the rest 0.00 %. A helper thread for that
  would only move work to another core.
- **Silent stores:** 12.
- All of it is a model of the console's caches. The console's A/B decides.

## 21. The second test scene and the third code pass (2026-12-24)

- Profile of the courtyard (`out/pc_profile_dlc.log`): 100 more functions with at least 20 samples each, 17,683 samples together
  (828B67C0 alone 4,687): 1,462 bulk copies.
- Counted runs of both scenes added up (`out/hot_counts_both.txt`): 2,099 functions entered, 163,578 instructions executed.
- Indirect calls of the courtyard merged: 359 promoted sites became 566 (44 targets added to old sites).

**Poison run of the second pass** (`banjo_hot_poison_dead`: every register a copy calls dead after its return is filled with garbage):
15 minutes, the throne room's fights and the DLC's courtyard: no fault, no difference seen in the pictures.

## 22. The library's hand-written natives: 56 offered, 27 in

**Since the sync of 29 December 2026: 12.** Counted against the machine copies, 15 came out again (docs/ultimate-sync.md, "Hand natives"). Below is how it was.

`tools/natives_find.py` (`out/natives_find.txt`) found 56 of this game's functions in the natives library: 30 the same instruction for
instruction, 26 more to be checked by hand.

**In: 27** (`app/src/cpu/hot/hand.txt`, written by `tools/clos2_library_natives.py`): memcpy, memset; 13 more of the C runtime (strchr,
strrchr, strncmp, _stricmp, wcslen, mbtowc, memcmp, memchr, _fpclass, frexp's exponent, rounding, two control and status word
translations); pow's classifier and the sine, with this game's constants; SetLastError; the five 128-byte block copies and the
descriptor's byte swap. **From the third code pass on, also:**
- Direct3D's two shader-constant writers (82681C00, 82681CD8): 949 and 368 samples of the PC profiles. They had machine copies.
- **exp** (8295E0E0, from Blur): 3.6 to 4.0 % of an audio thread in the PC profiles, 891 samples. The original writes a double to the
  stack and reads half words of it back, three times, which the A57 cannot forward; the native keeps all of it in registers. Its
  table is at 82CCDB30 here. Blur's memo of recent arguments (an option of its own there) is left out.

**Not in: 29**

| Functions | Samples in the three PC profiles | Why not |
|---|---|---|
| 82958CC0 memmove | 0.1 % of a thread | Its forward case jumps to memcpy, which is native; the library's native declines the backward case. Machine copy kept |
| 82690680 Direct3D's state flush | none | Our renderer draws without it |
| 829582E8 a second memcpy, by words | 1 in three windows | Nothing to gain |
| 10 wrappers (823CCDF0, 824A48D8, 824A7328, 824D7788, 8261EC38, 826396D8, 8263AAE8, 827D02F0, 828A1950, 828A5D18) | none of their own | They call one function and return; the library's calls a function of Project Gotham Racing 3 |
| 5 constructors (829572D0, 8299C7D8, 8299C828, 82B609A0, 82B64C48), 8264D4D8 delete | none | They hold another game's table address or call its functions |
| 6 of XAudio's glue (826E42F8, 826E8EC0, 8278C028, 82A4D608, 82A4D630, 82BC1000) | 82BC1000: 5; the others none | 4 to 24 instructions each |
| 8295E7F0, 829629F0, 82973088 (C runtime), 82B80C30 (from Ketsui) | 82973088: a few, already inlined | Nothing to gain |

This is about the two scenes profiled so far; look again with the console's profile.

**Two traps met here.** The base has two memsets under different names (`n_827E7A40` calls `n_82C116F0`): the second was taken for
memmove for a minute, and found by reading its code before anything was built. And the third column of `out/hot_counts_both.txt` is
not a number of calls: by it exp looked like four calls. The sampled profile is what says how much a function takes.

**The natives had no hooks of their own until the fourth code pass.** `tools/localize_native.py` gives a function of `hand.txt` a hook
only when `localized.txt` has a line for it; without one the native runs only inside its callers' copies, and every other caller runs
the generated code. I had emptied `localized.txt` of Katamari's functions and not written this game's. Callers without a copy, so
without the native: memcpy 632 of 674, memset 543 of 558, the sine 97 of 118, exp 12 of 13, the constant writers 4 of 6. The tool's
warning named only the three functions that were also on the machine copies' list (the ones added for the third pass), which is how it
came out. `tools/clos2_library_natives.py` now writes both files. Dragon Age II's port has the same gap (25 natives, no line).

## 23. The warning "Resolve through a view of format ... its pixels are not carried over"

Every run prints it eight times (a log limit), on the PC and on the Switch build. Looked at 2026-12-24, 07:10-07:22, because it could
mean lost pixels in every frame. It does not:

- The game keeps three colour views of the same EDRAM (8_8_8_8, 32_FLOAT, 2_10_10_10_FLOAT) at 1040x720 and two at 560x368, draws into
  one, resolves it with a clear, and the renderer writes the clear into the other views too.
- By the default rule the "later" view is the one bound last. In every case counted after the title appeared, that view was bound but
  not written after the one being resolved (the write numbers in the new log line), so the resolve reads the right pixels.
- By the written-last rule (`dmc_renut_view_sync_write_seq=true`) 64 cases are left in a whole run, all within a second of a scene's
  first frame, when a draw is left out because its pipeline is still being built; then 90 s of fighting add none that doubles the
  count, at several hundred resolves a second.

Nothing changed in the shipped settings. The line "Resolve through a view, N so far" (at 1, 2, 4, 8...) is new in `draw.cpp`: a count
that keeps growing under the written-last rule in a later chapter would be a real case.

## 24. The prebuilt shader cache (DKSH) and the emulator runs of the packaged code (2026-12-24)

    python tools/deko3d_variant_cache.py --list <the emulator's pipeline_list.bin> --glsl out/deko3d_shaders/glsl_opt
        --runtime-log <the run's renut_001.log> --merge <the run's deko3d_shaders.bin> --generic
        --out out/deko3d_shaders/deko3d_shaders.bin --jobs 5

8,362 shaders, 66 MB, 9 minutes beside a build, 0 failed. `--generic` is the form of every shader that a draw can use while its own is
compiled: scenes nobody has visited yet start with it. `tools/package_switch.ps1` takes the cache and `pipeline_list.bin` from
`out/deko3d_shaders/`. Of the 482 shaders the emulator had made itself before, 479 of 481 in both were the same bytes; two differ
(not looked into: the merge keeps the emulator's).

| Run | Code | Shaders compiled in the run | Scenes | Frame rate under the 30 cap |
|---|---|---|---|---|
| emu5 | third pass | 64, some in play | title, throne room's fights, a death, the DLC's title, opening scene, courtyard, bat flight, tower | 27-30; 20-23 for the 10 s of a load |
| emu6 | fourth pass, the packaged code | 7, all in the first loading screen | title, fights, pause menu, the DLC's title and courtyard | 27-30; 20 once, at the load of the throne room |

The frame rates are the emulator's on a PC with an i7-12650H: they say that nothing stalls, not what a console does.

## 25. The installer page's shaders against the native ones (2026-12-24)

`test/full_node.mjs --native-glsl` in clos2-nx-installer reports "863 the same, 4954 differ". The texts differ only in how SPIRV-Cross splits
and numbers intermediate values (the page has its own build of it). Every one of the 4,954 was compiled in both forms with the console's
compiler (uam, generic form): **4,954 of 4,954 give the same bytes**, the other 863 have the same text. The page makes the native
build's shaders. Made again at 15:50 with the fix of section 30: again 863 and 4,954; the 464 corrected shaders and 200 others compared: all the same
bytes. The package it makes was checked entry by entry (`test/check_zip.py`): 519 entries, 513 game files, the update, the program,
5,817 shaders and 7,232 compiled variants, all right.

## 26. Playing further by script: the health held, golden knights found (2026-12-24)

The scripted fights always died in the throne room, so nothing after it had been seen. For PC test runs only (nothing of it is in the
port): `out/gmem.py` reads and writes the guest memory of my own game process. Dracula's health is a big-endian float out of 200; it was
found by comparing snapshots while the bar fell (94, 88, 88, 82, 76: 6 a hit). Its address belongs to the run (437B85C8 in `far1`): search again
after each start. `out/fight3.py` answers the lessons (block 1.3 s, then X without a break; dodge LT and stick; A to get up), and
`out/feed.py` walks to a golden (stunned) knight it sees in the captures and presses B at the moment the two circles meet.

**What this showed (`far1`, final code, 33 minutes, no fault and no error line):** the throne room to its end for the first time: block and
counter, dodge, quick recovery, feeding, the Void Sword (LB) and the Chaos Claws (RB) with their scenes and effects, the shield knights,
the door scene with the siege titan, then the castle corridor after it (chasm, double jump, "Jump up to grab on"). Every picture was
looked at on contact sheets (one every 2 seconds): no fault found in any of the new scenes. 30.0 fps under the 30 cap, 1 % low 26.8.
The save made after the throne room is `out/saves/after_throne_room` (this PC only): a second starting point, 25 minutes further.

## 27. The first console runs (2026-12-24)

Handheld, 1280x720, Sphaira opened with R held on a game's tile (title 0100D0B01C4F4000): the program has cores 0 to 2, not core 3; that needs a
forwarder of its own. Logs and pictures: `out/console/run1`, `run2`. The log can be fetched only after the game has ended, and each start
writes the next number (renut_001, renut_002).

| Scene (run 1, SMAA on, frame cap off) | Frame rate | GPU a frame | Render thread a frame |
|---|---|---|---|
| Title | 33 to 35 fps | 28 to 30 ms | 8 ms |
| Opening scene | 26 to 28 fps | 35 to 38 ms | 11 to 21 ms |
| Throne room, tutorial and the soldiers' fight | 25.4 to 29.7 fps | 34 to 39 ms | 11 to 17 ms |

**The GPU is the limit** in every scene so far; the render thread and the game thread have time left. No shader was compiled in play, no
fault, no error line. The light shafts are faint and grainy, as section 13 expected.

**The frame is 1024x720.** The game draws and swaps that size, and the 360's video scaler stretched it over the 16:9 screen. The base fitted the
frame by its size in pixels: 15 % of the height cut off, bars of 38 pixels left and right. `renut_present_16_9` (on) shows it as 16:9; run 2:
"1280x720 at 0,0, 100.0 % of its width and 100.0 % of its height shown". The PC and Ryujinx had the fault as well: `nfsmw_captura_*` pictures are
the game's frame before this step, and their contact sheets were stretched to 640x360 by the tool.

**SMAA costs 1.44 ms of GPU time a frame** (run 2, A/B target 19, the frozen picture of the blocking lesson in the throne room, 19 periods of
10 s): on 31.79 ms and 31.38 fps, off 30.35 ms and 32.87 fps, each period the same to 0.02 ms. Control (target 1): 31.80 and 31.80 ms.
The game itself has no anti-aliasing. **The user's decision (2026-12-24): it stays on**, handheld and docked.

## 28. Where the GPU's time goes on the console (run 3, 2026-12-24)

Handheld, the card's program (052a5b0), SMAA on, cap off; `renut_gpu_profile = 10.0`, `banjo_renut_diag_gpu_shaders`, `renut_gpu_profile_counters`,
`deadpool_frame_diag_at_s = 300` (`out/console/run3`: toml, log, one frame's whole report). The profiler marks one frame in 8. Fight in the throne
room, 12:00:00 to 12:02:10: 27.5 to 32.1 fps, GPU 30.3 to 35.9 ms a frame. Average of the 25 blocks from 28 ms up (32.5 ms a frame,
`tools/gpu_profile_summary.py`):

| Work | ms a frame | Share |
|---|---|---|
| Draws into the 1040x720 targets | 18.0 | 55 % |
| **Colour resolves (copies out of a target, and clears after)** | **7.8** | **24 %** |
| SMAA | 1.5 | 5 % |
| Draws into the 560x368 targets | 1.4 | 4 % |
| Depth resolves | 1.3 | 4 % |
| Depth-only draws at 1040x720 | 1.0 | 3 % |
| Present | 0.5 | 2 % |

No single shader stands out: the dearest is 1.5 ms (5BCA818868C5B659, one full-screen draw).

**The resolves are the first thing to go after.** The base can leave a resolve in the target's image instead of copying it
(`banjo_deko3d_color_handover`, on). Here it does nothing, for two reasons, both in `HandOverResolveLocked`:
1. The target is 1040 wide (1024 rounded up to a multiple of 80, the EDRAM's tile), the texture 1024; it asks for equal sizes. The same for
   560 against 512. The log: "drawn at once: part of the target into another size" 12,722 in one report.
2. It is off while SMAA is on, unless `sasrt_gpu_handover_with_smaa` is set. (Corrected later the same day: on the Switch it is set by default, so
   the width was the only reason.)

What it can give at most: in the frame looked at (34.4 ms, 42 colour resolves with a texture) the resolves whose target is cleared right after,
the ones that need no copy at all, are 4.0 ms with their clears. Not all of that will be won. 33.3 ms is 30 fps.
How: a target that is never drawn past column 1024 can be made 1024 wide, or the texture reads the wider image through a view of its own size.
Both have to be proven (no draw, clear or resolve past the edge) and then compared on the console in one run (A/B).

## 29. Targets at the size the game uses: the copies can be left out (2026-12-24)

The follow-up to section 28. **On the console: 3.75 ms of GPU time a frame less, 31.35 to 35.55 fps in the frozen lesson** (below). **On by default since
2026-12-24, the user's decision ("Yes, turn it on")**, right edge included: in `app/clos2_switch_defaults.toml`, so in the NRO. The PC build has no hand-over and leaves it off.

**Keys** (`surfaces.cpp`, read at start): `renut_surface_trim_width = "1040:1024,560:512"`, `renut_surface_trim_height = "368:360"`,
`renut_surface_trim_save = true`. A listed D3D size gets a host target of the game's size, so whole resolves and clears count as whole and the
hand-over takes them. In-run A/B: target 260 (its off half makes the targets at the D3D size again).

**Why it is safe for this game.** Every resolve of those surfaces reads 1024x720, 512x360 or 1024x1024 (`renut_diag_formats`). One exception: at a
frame's start the game saves the whole 1040x720 surface into a texture of that size and draws it back with one point-sampled fetch, pixel for pixel
(shader E9FE2FB57333A562); columns 1024 to 1039 only go back to where they came from. In a capture those columns are 0 after every draw into the
1040 wide targets that was read out (`tools/rdc_columns.py`). A guard ends the trim for the run, with a warning, if another resolve ever reads past the edge.
Not trimmed: 320x256, 160x96 and 80x32, which serve several texture sizes.

**The picture.** The frozen picture of the blocking lesson, the switch flipping every 10 s, a picture every 2 s, those less than 4 s after a flip left
out (`tools/still_compare.py --settle 4`):

| Run | Pixels that never change | Of those, different between on and off |
|---|---|---|
| PC, SMAA off (41 on, 42 off) | 84.1 % | **0** |
| Emulator (deko3d, copies really left out), SMAA off (26 on, 27 off) | 94.1 % | **0** |
| PC, SMAA on (19 on, 21 off) | 73.1 % | 270: 227 in the 16 columns at the right edge (at most 121 levels), 43 elsewhere (at most 2 levels) |
| Emulator, SMAA on, as it ships (16 on, 18 off) | 95.8 % | 191, none at the right edge (nothing bright touches it in that view), at most 2 levels |

The game's own picture is the same. **SMAA's result changes at the right edge**: it runs on the whole target, so until now it saw the black unused
columns next to column 1023, took that for an edge and darkened the last one or two columns. With the trim that border is gone. The 43 others are most likely
rounding (SMAA's coordinates are 1/1024 steps instead of 1/1040). A change of the picture is the user's decision: asked together with the console result.

**The seconds after a flip** are not the trim's: a flip makes the targets again, and a slow value of the game (probably the eye adaptation) needs
about 2 s to come back (322,000 pixels off after 0.2 s, 28,000 after 2 s). Without an A/B there is no flip.

**Copies** (emulator, the lesson, 30 fps): of about 43 colour resolves a frame that were "part of the target into another size", about 15 are left with the
trim on (the small sizes), about 20 a frame are never drawn. The emulator says nothing about time.

**On the console** (run 4, 2026-12-24 13:20 to 13:32, handheld, SMAA on, cap off, one NRO (5b8ebb1), `out/console/run4`): the frozen lesson for 6 minutes,
targets 260, 73 (the hand-over itself) and 1 (control) in turn, halves of 20 s:

| Target | On | Off | Periods |
|---|---|---|---|
| 260, the trim | 28.06 ms, 35.55 fps | 31.81 ms, 31.35 fps | 3, each the same to 0.04 ms |
| 73, the colour hand-over (trim on in both) | 28.06 ms, 35.54 fps | 31.38 ms, 31.78 fps | 3 |
| 1, control | 28.05 ms, 35.55 fps | 28.05 ms, 35.55 fps | 3 |

The render thread's time is the same (10.0 against 9.7 ms). Two periods in the fight after it: 31.7 against 34.3 ms and 24.9 against 28.8 ms, but there each
half is another moment of the fight, so no measurement. No error line, the guard quiet, the save unchanged.

## 30. A light that ended in a straight vertical line: vector kills compared one component (2026-12-24)

**Seen**: in the throne room a bright light stopped at a vertical line on the screen, across the floor and across Dracula's coat
(`out/console/run4/d_02.jpg`; in the frozen lesson at about x = 122 of 640). On the Switch, in the emulator and on the PC; older than section 29's trim.

**The draw** (RenderDoc, `out/pc_runs/light1/capture_01_frame30134.rdc`, event 1296): a projected light from a window, drawn as a box of 36 vertices over the
G-buffer, additive. The lit pixels beside the line are outside the beam: in the light's own picture u = 1.45, where the beam is 0 to 1. The line is the outline of
the box on the screen. Nothing had cut the light off at u = 1, and the light's pattern (slot 7, wrapping) repeated out there.

**The cause**: the original shader ends the light with one instruction, `KILLGT 0 > (u, v, 1 - u, 1 - v)`, which kills a pixel if any of the four compares is true and
writes no register. XenosRecomp took the lanes of the operands from the write mask; with an empty mask it compared x only, so three of the four edges were open. The base
knows this (its port 343, from dmc_devil-nx) but keeps it behind the translator's environment key `DMC_RECOMP_KILL_LANES`, off. **Here it is on unless that key is 0**
(`shader_recompiler.cpp`).

**How many**: `tools/kill_lanes_census.py` reads the microcode: **464 of the 5,818 shaders** have such a kill, all KILLGT, none uses DST (the key's other half). The text of
2,379 shaders changes (the operands are written out in full); the other 1,915 mean the same as before.

**Checked**: PC, the frozen lesson with the old and the new program from one save (`out/pc_runs/light2/shots/lesson_before.png`, `lesson_after.png`): the line and the
light beyond the beam are gone, the rest of the room is as it was. A fight through the room without a straight edge. The picture is darker where the stray light was:
that is the original's instruction, not a choice of this port. The emulator (`out/emu_runs/kill_emu`, the Switch build with the new shaders): the same, no error line.
On the console (16:00, `out/console/run5`, the package's NRO): the line and the stray light are gone there too.

**Not a fault**: Dracula's shadow on the carpet can look like a box with straight sides and a thin slit. It is his long coat, seen with the light behind him and the shoulders
outside the picture; `out/pc_runs/far1` picture 121, from before the fix, has the same legs, hem and straight sides.

**The prebuilt shaders afterwards**: a changed text is a changed key, so the variants of the 2,379 changed shaders had to be compiled again.
`tools/runtime_log_rebase.py` writes the run-time variants older logs name for the new texts; `tools/dksh_cache_carry.py` brings over what the emulator had
compiled itself (without it the first run compiled 111 shaders, 74 of them before the title) and leaves the old texts' variants out. 8,367 variants, 67 MB; every
pipeline in the console's own list is in it.

**For the tools**: RenderDoc's constant views and its shader debugger show wrong constants here (one descriptor set object serves both stages at two offsets);
`tools/rdc_ps_consts.py` reads them at the offset bound at the draw.

## 31. Lights that shone through walls: the occlusion queries (2026-12-24)

**Seen** by the user on the console (ten screenshots, `out/console/run10/album`): stars of lamps and visors over walls, crates and heads.

**The cause**: the game asks the GPU how many samples of each light's test box pass (128 queries a frame in three sets; made in 82872C00, read in 82872910 and
828729B0 as samples seen / samples expected) and dims the light's flare by the answer. The renderer answered always 1000, "all of it". 32 more queries (82897708,
828995B8) let the game leave out lights whose test sees nothing.

**The fix, Switch only** (`d3d/hooks/state.cpp`): `renut_occlusion_real = true` in `app/clos2_switch_defaults.toml`. New: the count is given in the console's samples
(divided by the ratio of the host target), and while the newest answer is not in yet, the newest of up to three older ones of the same query is given instead of
"visible" (`renut_occlusion_last_known`), so that a flare does not flash.

**Checked** in the emulator with the user's save (`out/emu_runs/occl_emu`, `rawvin_emu`): the same camera positions as in the PC run before the fix, side by side in
`out/report/lights_before_after.png`. The stars on the walls are gone, lamps in sight keep theirs. 25,000 answers: 18,968 of them "nothing seen", none missing. No
error line. **Seen on the console** the same evening (section 36). The PC version has no real queries (Vulkan path) and still shows the lights through walls. Not looked at: the
conditional surveys (8292F460, 8292F520), also answered "visible".

## 32. Dark areas: the same as on the original console (2026-12-24)

The user found the black levels wrong in many places. No fault was found. The chain (light, luminance readback 0.035, tone map, grading) does in a capture what the game's
shaders say; the tone map itself takes 0.03 off every value. Compared with a recording of the console version (youtube.com/watch?v=QuzL6AP1GcA), the
brightest channel at the 5th, 10th, 25th, 50th, 75th, 90th, 95th and 99th percentile:

| Screenshot | This port | Original |
|---|---|---|
| 19:06:58 | 0 0 1 10 84 116 128 143 | 0 0 0 5 84 116 128 140 |
| 19:09:34 | 5 7 17 57 93 121 135 154 | 5 7 19 54 92 129 145 168 |
| 18:44:31 | 1 2 5 9 18 51 83 112 | 0 2 6 9 18 60 95 124 |

Two more are comparable, one could not be matched to a moment of the recording. The recording is compressed video, so a level or two means nothing.
**The game's own setting works**: Configuration, Video, Gamma; at its maximum the dark room goes from 0 2 7 19 37 65 92 to 4 7 18 37 66 97 114. It is kept in the save.
The display's gamma ramp that the port leaves out is almost neutral with the TV curve (20 to 17). A brighter default would change the picture: the user's decision.
Looked at again the same evening with better references: section 36.

## 33. The user's own session: 73 minutes with the profiler (run 10, 2026-12-24)

18:09 to 19:22, handheld, CPU 1,020 MHz, GPU 460.8 MHz, SMAA on, no cap. `python tools/session_report.py out/console/run10/renut_010.log` gives one row per 10 s.
No crash, no error line, memory level (572 MB of the game's from the first level to the end, 1,194 MB of heap free), at most 47 C at the chip, one gap in the sound in 73 minutes.

**The frame rate** (396 rows of 10 s with a scene): mean 30.2, median 29.5. Under 20 fps 1.5 %, 20 to 25: 16 %, 25 to 28: 21 %, 28 to 30: 16 %, 30 to 33: 23 %, above: 22 %. The profiler
was running and costs something itself (not measured); without it the numbers should be a little better.

**What held the frame**: the GPU in 219 rows, the game's own thread in 175.

- **The slow stretch, 18:46 to 19:02: 20 to 25 fps, all of it the game thread** (38 to 48 ms a frame; the GPU 26 to 27 ms, the render thread 16 to 20). 1,250 to 1,700 draws
  a frame, two to three times the other places. 39 of the 47.5 ms are the game's own code in 1,769 functions, the first ten together 8.7 ms: no single thing to
  fix. This is the case for PGO + LTO. 7.3 ms are the renderer's part of that thread.
- **GPU limited, 24 to 30 fps**: 18:25 to 18:40 (34 ms, up to 43 at 18:39) and 19:05 to 19:15 (30 to 31 ms). Copies out of the targets 4.5 to 6.5 ms, the rest spread over
  many full-screen passes. The answers of section 31 may take some of the light passes away: to be measured.

**The freezes**: 30 rows have a frame over 150 ms; in 24 of them the render thread waited for a shader compile ("uam: BLOCKING (a draw waits)", 64 times, 15.7 s in
all, the longest 4.6 s at 18:20 because the compiler was busy with another shader). All 64 were vertex shaders with only the constants 1430 to 1445, the raw vertex inputs
(`pgr3_gpu_raw_vertex_inputs`). A draw whose shader is still being compiled takes the generic variant, but these constants are kept there too, because the vertex layout goes with
them: so the "generic" one had to be compiled first, while the draw waited.

**The fix** (`renut_raw_vertex_no_wait`, on; `plume_deko3d.cpp`, `createGraphicsPipeline`): a pipeline made on a drawing thread whose vertex shader has no raw variant at hand
takes the plain vertex inputs, which the shipped cache has for every shader (`--generic`). They are the form the raw ones were made from, so the same bits; the GPU fetches a few more attributes until the
pipeline's own form is ready. In the emulator, the same way to the same scene with a cache without any raw variant and no pipeline list: **37 draws waited 5.8 s before,
none after** (247 pipelines took the plain inputs; `out/emu_runs/raw_off_emu`, `raw_on_emu`). On the console since the same evening: no draw waited (section 36).

The six other rows: 18:18:10 (550 ms), 18:31:13, 18:40:04, 19:15:37, 19:19:08 (156 to 204 ms) are waits of the game thread at changes of scene (data archives, saves);
18:10:49 is the first level's start.

**For the last batch of machine copies before PGO**: of the game code's samples in this session 88 % are in functions that have one; 132 functions without a copy take over 0.02 %
each, 7.3 % together (`out/uncopied.py`'s list).

## 34. The shader variant predictor: in the tree, not used so far (2026-12-24)

`tools/deko3d_variant_predict.py` and `predict_curve.py` are the base's, unchanged, but no cache of ours was made with them: the shipped `deko3d_shaders.bin` holds the
recorded variants and the `--generic` form of every shader, uncompressed (version 1). The installer page's variants.txt has no `--predicted` part either.

What it would have given the user's session: `predict_curve.py --sample out/console/run9/pipeline_list.bin --truth out/console/run10/pipeline_list.bin`
(1,695 records before the session; 1,149 stage variants known after it, 583 of them before = 51 %):

| Of the variants known after the session | Predicted variants needed | MB, uncompressed | Score |
|---|---|---|---|
| 80 % | 18,162 | 270 | 0.1202 |
| 85 % | 38,789 | 576 | 0.0214 |
| 90 % | 63,245 | 939 | 0.0077 |
| 95 % | 101,331 | 1,504 | 0.0004 |

All predictions together reach 95.3 %. "Known" is what this port has recorded up to 19:22, not the whole game. The raw vertex inputs' constants are not in these counts: they
are not in the pipeline record. So the predictor alone would not have removed the 64 waits of section 33 (all raw vertex inputs); `renut_raw_vertex_no_wait` does that.
What it can remove is the rest of the session's 608 compiles on the console (394 ms each on average; 289 of them the prebuild waited for). The gain on the console is not measured.
Compression (`--dksh-dict`) needs Python 3.14; this PC's `python` is 3.11.

**Since the same evening it is used: section 35.**

## 35. The predicted shaders in the shipped cache, compressed (2026-12-24, the user: "Yes, add them", "also, update the python for compression")

`out/deko3d_shaders/deko3d_shaders.bin` is now a version 2 cache: **74,097 variants, 85 MB** (367 MB unpacked, 4.2x; the guide's 6x is another game's). All 8,999 of the
console's own cache are in it with the same bytes, and the whole file read back equal to the uncompressed one. Made with Python 3.14.11 in `C:\Python314` (`python` stays 3.11;
`switch_shaders.ps1` takes 3.14 by itself from now on):

    python tools/deko3d_variant_predict.py --sample out/deko3d_shaders/pipeline_list.bin --table out/deko3d_shaders/shader_cache_deko3d.cpp
        --glsl out/deko3d_shaders/glsl_opt --out out/predict/predicted_all.txt
    C:\Python314\python.exe tools/deko3d_variant_cache.py --list out/deko3d_shaders/pipeline_list.bin --raw-inputs out/deko3d_shaders/pipeline_list.bin
        --raw-inputs-borrow 2 --predicted out/predict/predicted_all.txt --predicted-min-score 0.01 --shipped-only --generic --generic-wide-only
        --glsl out/deko3d_shaders/glsl_opt --runtime-log <the console's log> --merge <the console's cache> --out <a new file> --jobs 10
    C:\Python314\python.exe tools/deko3d_dksh_dict.py <that file> out/deko3d_shaders/deko3d_shaders.dict      (then the same command with --dksh-dict, or write_cache)

About 65,000 compiles, 30 minutes, 0 failed. No `--res-copies`: every record of this port is at 1x (both render heights are 720).

**Two new options in deko3d_variant_cache.py:**
- `--generic-wide-only`: no classic generic variant beside the wide one. The build asks for the wide one first and the cache has it; 13,000 variants less at score 0.12.
- `--raw-inputs-borrow 2`: a vertex shader nobody has drawn takes the two most common raw layouts of the known ones with the same inputs: 57 of the 69
  (shader, layout) pairs the user's session added would have been right.

**Held back** (`out/predict/holdout.py`: everything from before the user's session, asked for the 566 variants the session added; raw layouts not counted): score 0.12: 18,195
variants, 60 %; 0.01: 60,593, 77 %. A twin of every prediction with the other depth-write constant (909) doubles the set for 2 to 3 points more: left out.

**In the emulator** (`out/predict/emu_test.sh`), the user's save, a place the "before" cache had never seen, the same way there:

| Run | Cache | Compiles | Draws that waited |
|---|---|---|---|
| pred_off_emu | before the session (8,390) | 68 | 0 |
| pred_on_emu2 | the same + predictions, score 0.12, no borrowed layouts | 48 | 0 |
| pred_on_emu3 | the same + predictions, score 0.01, borrowed layouts | 30 | 0 |
| pred_final_emu | the shipped file (the scene is in its recordings) | 0 | 0 |

0 error lines in each; 1,915 records unpacked in 146 ms in all. One run each. pred_on_emu is void: Ryujinx started a minute later than usual and the presses came before the title.
**On the console** since the same evening (section 36): the first walk took 1.56 s, nothing was compiled in play; the user's 57 minutes of 25 December waited for no shader either (section 40).
The installer page makes this set too since its release 0.2.0 (section 43).

## 36. On the console: lights, freezes, speed; and the dark areas a second time (run 12, 2026-12-24)

Package `2026-12-24_2028_lights_and_freezes_fixed` on the card, 22:15 to 22:21, handheld, the user's save (Bioquimek room), log `out/console/run12/renut_012.log`.

- **Lights**: no star shines through walls, crates or heads in the cutscene, at rest or with the camera turned once around. 125,000 answers, 87,472 of them "nothing seen", none missing.
- **Freezes**: 0 compiles, 0 draws that waited, 0 error lines. Longest frame in play 52 ms, 94 ms at the first picture of the scene. Of the user's session with the old version an hour earlier
  (run 11) the 30 shaders the Switch compiled were all in the predicted set. One pause of 1.4 s in the menu: START at the title opens the Revelations package.
- **Start**: the cache's first walk (74,097 variants) 1.56 s; from now on its `.idx` answers. 2,167 variants unpacked in 155 ms in the whole run.
- **Speed**: not changed. The same room 22 to 25 fps with 870 to 970 draws, before 23 to 25 with 790 to 970; GPU 26 to 28 ms a frame in both. Not an A/B. The main thread is the limit there (PGO's case).

**The dark areas** (the user: "The blacks are still crushed", "pretty obvious from dracula's hair and any object that was a grey or black color"):

1. The Switch shows what the PC version draws: the same frozen tutorial message ("You can distract certain enemies"), Switch screenshots p1-p6 against PC run blk1: within about one level in the dark parts.
2. The original shows the same: the recording QuzL6AP1GcA has this frozen message at 3002 s. Brightest channel at the 5th, 10th, 25th, 50th, 75th, 90th, 95th percentile:

| Place | Original | Switch |
|---|---|---|
| Dracula's hair | 4 5 6 7 19 33 37 | 5 6 6 8 19 29 34 |
| grey tank | 8 11 17 23 32 45 72 | 9 12 18 22 29 41 72 |
| white tank | 6 12 24 35 59 80 214 | 8 14 23 31 53 73 203 |
| dark wall | 0 0 2 5 9 11 13 | 1 1 2 5 9 13 15 |

3. Digital Foundry's direct captures (youtube u0mg2AoO56Y, 360 against PS3; AYPdSs0_uxI, PS3 against PC): the 360 itself is darker in the shadows than the other two, 7 11 15 26 46 against the PS3's
   13 17 21 29 43 (1st, 5th, 10th, 25th, 50th; 20.2 s). PS3 and PC are close to each other. The port's picture of that cutscene (far1, 713) has 20 26 29 36 50: not the same instant, but on the light side.
   It fits the display curve the port leaves out: applying it (`banjo_renut_game_gamma`) would make the shadows darker still.
4. **The Gamma setting** works in the game's shaders, not in the display curve (the ramp did not change while the slider moved), so on the Switch as well. The user's save has it at 55 %.
   Same place, middle against maximum: hair median 4 against 14 (the strands show), grey box 27 against 41, wall 2 against 11. `out/report/gamma_middle_and_maximum.png`.
5. False leads: `banjo_gpu_no_texture_signs` belongs to the older renderer; Renut's `sasrt_renut_texture_signs` is on. The emulated GPU draws no 3D scene here, so it is no reference.

Not done and not needed now: a setting of the port's own that lightens the shadows only. The game's Gamma and, since section 39, the port's Brightness lift them; the user closed the matter ("Leave it").

## 37. The user's own screenshots against the recording (2026-12-24, 23:03 to 23:10)

Four album screenshots (`out/console/run13/album`) against the walkthrough QuzL6AP1GcA. Scripts: `out/refcmp/tool` (`curve.py` matches blocks and gives the brightness curve
between two pictures, `gate2.py`, `hang.py`). Album pictures are taken before the display: the panel's calibration (the user asked) is not in them.

- **The bright gateway, frame 3093 against 23:10:03** (nearly the same camera): the same. Level 0-1: 31 % of the original, 32 % of the Switch; below 8: 49 % and 50 %. Medians original / Switch:
  hair 0/0, far wall 0/0, wall at the lamp 9/9, lit crate 20/27, right floor 3/11, cloak 31/25. The original's mid-tones are slightly brighter (75th to 95th percentile 29 62 123 against 26 53 105),
  which would fit the display curve the port leaves out (section 32); not tested. `out/report/frame_3093_original_and_switch.png`.
- **Hanging from the beam, frame 3049 against 23:03:56 and 23:04:46: OPEN.** The original is lighter than the first shot: wall below the stairs 18 against 5, steel beam 11 to 12 against 6, cloak 38 against 14;
  the second shot has 23, 17 to 18, 19. The cameras point in different directions (the Switch's view holds the bright windows). A guess, not tested: the game's exposure follows what is in view.
  The test would be the PC version at the recording's angle; begun (run hang1, not past the guards), then left on the user's word ("Leave it").
- **Between the two beam shots** the brightness changed along the same curve as the PC's Gamma from middle to maximum (3-6 to 16, 16-24 to 33, 36-52 to 62 in both), so Gamma was probably raised
  for the second one.
- **The Gamma value in the save**: `data.dat`, the field `RT_CopyRamp` (little-endian float, one byte after the name), 0 = middle; the user's was 0.0999 and is 0.0499 since about 23:04. `TimePlaying` beside it.

## 38. The scene's four images without copies: strips joined for every target, tiled targets trimmed (2026-12-24, the user: "Steady 30")

Same pixels in the emulator, and **measured on the console: 1.1 to 1.2 ms less GPU time a frame, 36.6 to 38.3 fps** at the user's save (cap off). `renut_resolve_strips_whole` is on in
`app/clos2_switch_defaults.toml`, off in the code and on the PC. `pgr3_post_handover` brought nothing on top and is off again.

**Found.** Run 10 (73 minutes on the console) copied 3.6 million pixels whole a frame, about 4.9 images of 1024x720; colour resolves were 4.78 of 32.7 ms of GPU, depth
resolves 1.34. In a level the game draws its scene as two tiles (1024x384, 1024x336) into four colour targets and depth, and resolves and clears each in two strips. Three causes:

1. Port 796 joins a target's two strips, but only for every second target. The next target's first strip overlaps the held clears, so those went first and the strip was then
   pushed by itself: its second strip found nothing to join. Now such a resolve starts a held group of its own. The order between targets is as before.
2. The clears stayed two half clears (`renut_resolve_clear_joins` is off by default), and the hand-over needs a whole clear to give the image to the texture. Joined now. The
   compare of the stack headers looks at the entries in use only (the captures are pooled, what is past `count` is an older one's). What a clear wipes in the EDRAM besides its
   target is asked for each strip, as before the join: on the console every tile is the same EDRAM, so the union would be more of it than any strip filled.
3. The trim (section 29) did not reach these targets: `SetTilingExtentLocked` sized them by the tiles' rects, 1040 wide. It goes through the same list now.

Keys: **`renut_resolve_strips_whole`** (all three, in-run A/B **261**; needs `renut_resolve_clears_held` and `renut_resolve_joins`, both on by default) and
**`pgr3_post_handover`** (A/B 433): the base's proof that a full-screen pass covers its target knows this game's vertex shader 786351DC70DB861B too (position x, -y, 0, 1).

**Copies** (emulator, `out/refcmp/tool/ab_pixels.py`: least squares over the 10 s lines), images of 1024x720 a frame at 30 fps:

| Scene | Before (261 off) | Now |
|---|---|---|
| Throne room, the blocking lesson (`strips_emu1`) | 5.18 | 0.18 whole and 1.00 in part |
| The user's save, the Bat Swarm message (`strips_emu2`) | 4.20 | 0.14 whole and 0.83 in part |

(The second scene ran below 30 fps in the emulator, so its true numbers a frame are higher, by the same factor in both columns.) The one left is most likely AEE53970 into
AEE52F70, which blended draws follow: it needs its copy. The cover proof took one image a frame and refused none at a target that held one; it makes no difference to the
"copied whole" counter (see the console below: with the strips joined there is none left for it). The one-frame report (`out/strips_frame.log`) has one whole resolve and one whole clear for each of the four targets.

**The picture.** `tools/still_compare.py --settle 3.9 --target 261` (or 433; new: the halves of one target, from the lines "[renut A/B] target N on|off from this frame"):

| Scene | Target | Pictures on / off | Pixels that never change within either half | of those different |
|---|---|---|---|---|
| Throne room | 261 | 10 / 8 | 91.6 % | **0** |
| Throne room | 433 | 12 / 8 | 94.4 % | **0** |
| The user's save | 261 | 12 / 8 | 30.5 % (smoke and lights move) | **0** |
| The user's save | 433 | 6 / 4 | 37.2 % | **0** |

Also looked at: the fight in the throne room, walking in the laboratory, map, pause menu. No resolve lost, no error line.

**On the console** (run 14, 2026-12-24 23:57 to 2026-12-25 00:11, "Yes, measure it"; handheld, cap off, SMAA on, one NRO, 505fdb50..., `out/console/strips_ab.toml`: 261, 433 and
1 as control, halves of 20 s; the user's save, camera still; `out/refcmp/tool/ab_periods.py`):

| Target | View | GPU ms on / off | fps on / off | Render thread ms on / off | GPU ms saved, each period |
|---|---|---|---|---|---|
| 261, strips joined | the bright gateway | **26.07 / 27.23** | **38.3 / 36.6** | 8.99 / 9.31 | 1.19, 1.17, 1.16, 1.14 |
| 261, strips joined | the red pipe | **21.77 / 22.87** | **45.9 / 43.6** | 5.99 / 6.12 | 1.10 (the other period caught the end of the walk) |
| 433, cover proof | the bright gateway | 26.04 / 25.98 | 38.4 / 38.4 | 8.96 / 8.86 | -0.09, -0.07, 0.00 |
| 433, cover proof | the red pipe | 21.80 / 21.84 | 45.8 / 45.8 | 6.00 / 5.90 | 0.05, 0.02 |
| 1, control | the bright gateway | 26.07 / 26.01 | 38.3 / 38.4 | 8.99 / 8.97 | -0.10, -0.01, 0.01, -0.13 |

- Copied there: 3.09 against 0.87 million pixels a frame, 4.2 against 1.2 images of 1024x720. So an image costs about 0.39 ms, and what is left is under half a millisecond: three
  resolves a frame that draws write over afterwards (their copy is needed) and the small ones of the blur chain.
- **The estimate before the run, 2.5 to 4.5 ms, was too high.** It came from the 4.78 ms that run 10's profile books as colour resolves. That time holds more than the copies
  themselves (not looked into; probably the wait for the draws before them). Do not take a copy's cost from that line again: 0.53 ms a million pixels is measured.
- 433 has nothing to do any more: its log line counts about one image a frame in the halves with 261 off and none in those with 261 on (366 images in 10 s of 36.6 fps, none in the
  20 s before). It costs the render thread 0.1 ms, so its key is out of the defaults; the code stays, off.
- Pictures right in both halves, standing and moving. No error line, no resolve lost (every hand-over line says 0), no shader compiled, no draw waited. The "Resolve through a view" warnings
  are the ones of every earlier run (19; 18 to 22 in runs 10 to 12).
- For "steady 30" (`out/refcmp/tool/whatif2.py`: run 10's 10 s lines with this gain): 49 % of the time at 30 fps or more now. This gain alone: at most 58 %, 30.2 to 31.2 fps on average (only the
  lines the GPU held can gain, and what the game thread would allow there is not known), and nothing in the slow stretch, where the game thread is behind in 90 of 93 lines.
- What PGO + LTO took off the game thread elsewhere: 17 % in SASRT (29.8 to 24.6 ms), 47 % in Katamari (9.81 to 5.18 ms). Estimates for this game with 17, 30 and 47 %: at 30 fps or more 83, 89 and
  93 % of the time; the slow stretch (24.5 fps now) 29.5, 34.5 and 39.8 fps. The table the user chose by (2026-12-24, 23:21) assumed 30 % and 2 ms of GPU: 91 % and 34.5 fps.

## 39. The port's own settings tried; Brightness made to work; 60 fps checked (2026-12-25, the user: "Does other port settings like -Upscaler -lsfg -dynamic resolution work?", "I want the port to have both 30 and 60 option", "check the brightness setting as well if it works or not")

All in the emulator (the user's save, the gateway) and on the PC build. Nothing of this was tried on the console.

| Setting | Result |
|---|---|
| Resolution, 540 to 720 lines handheld, 720 to 1080 docked | Right picture at every step, no seam, no flash at a change, HUD sharp. Below 720 lines two needless whole-screen copies a frame: fixed, see below |
| Dynamic resolution | Changes size while playing without a flash (also with the emulator switched between handheld and docked) |
| Upscaling: bilinear, FSR Full, FSR Lite, MAKO | All four work and differ. Sharpness (mean Laplacian) at 576 lines 2.20 / 2.96 / 2.50 / 2.93; docked, 720 to 1080 lines, 1.17 / 1.69 / 1.44 / 1.72. Nothing to do at handheld 720 (the last stretch, 1024 to 1280 wide, is the present's bilinear) |
| Frame generation (LSFG) | 30.0 real frames shown as 59.9 to 60.0; 17 self-checks byte for byte, 0 different. Small fixed text over a moving background smears while the camera turns. Without its shader files: a warning, real frames only |
| Brightness, -5 to +3 | Did nothing in this port. Fixed, see below |
| Frame rate cap 30, 60, Off | The game runs at the right speed at each |
| The menu (hold L+R+PLUS since section 41, before that A+B+X+Y+L+R) | Opens, closes with +, writes the file, all of the above take effect |

**No upscaler in handheld: the user's wish** (2026-12-25, "I want the upscaling to be off on handheld"), and already so. The pass runs only when the picture's scale is not the display's
(`UiScaleWillRunLocked`, `render/ui_scale.cpp`): at 720 lines with the dynamic resolution off, never, whatever the Upscaling row says. The card's `clos2.toml` at 08:36 names no height (720 is the default)
and has `banjo_renut_dynamic_resolution_handheld = false`. Logs of runs 10 and 14, all handheld: 442 and 82 reports, not one "internal resolution" line, which is written as soon as one frame was scaled.
So the handheld defaults stay 720 lines and dynamic off. Below 720 lines something has to enlarge the picture, so the row has no "Off". What is left is the present's stretch from 1024 to 1280 columns, the
360's scaler did the same (section 27); without it the picture is too narrow, with bars at the sides.

**The copies below 720 lines** (`renut_resolve_alt_scale`, A/B 262, on): below 720 lines two resolve destinations take a scaled and an unscaled picture in turn within a frame. Each change of scale
made the host texture anew and copied the whole old one into it: 1.23 to 1.55 million pixels a frame. Both textures are kept now (`render/alt_resolve_rule.h`): 0.16 to 0.27 million at every height.
By the console's 0.53 ms a million pixels (section 38) that is 0.6 to 0.7 ms a frame, not measured there. Frame by frame (480 consecutive frames, halves of 4 s): no flash, no step at the flips. Nothing
changes at 720 lines.

**Brightness.** `ssasr_brightness` puts an exponent on the game's gamma ramp, and the present looked the ramp up only with `banjo_renut_game_gamma`, which is off here (the 360's display curve would
darken the shadows). Now the exponent goes on a straight ramp when the game's is left out (`present.cpp`, `PrepareGameGammaLocked`). Step 0 makes no ramp at all: the picture and the cost as before.
Measured at the gateway against the step 0 picture, level by level: every step from -5 to +3 is on its curve, 255 (L / 255)^(1 - 0.1 step), to within 1 of 255; 0 and 255 stay
(`out/refcmp/tool/brightness.py`). The window's own picture (the 1024 to 1280 stretch) the same. Started with +3 in the file: right from the first frame (RenderDoc, the scan-out and the emulator's
window image). With frame generation: real and generated frames equally bright (28.3 / 28.2 to 28.3 / 28.3).

- A trap: a black picture of the emulator's window is no proof of a black game. `PrintWindow` gave black once nobody had used the PC for a while, at brightness 0 as well. Look at the captures or RenderDoc.

**60 fps** (PC build): the game's 1,636 clocks run at 1.000 of real time (0.995 to 1.005) at 30, 45, 60 and uncapped (about 117 fps). Walking 155.1 / 155.3 / 156.6 units a second at 30 / 60 / 147 fps,
the camera's turn takes the same time, a jump 377.5 high and 1.094 s at 30, 375.8 to 377.3 and 1.079 to 1.094 s at 60. So 30 and 60 are both sound choices. The default is 30 from this build on
(`app/clos2_switch.toml`, written when the player has no file); the user's own file on the card says Off.

**The menu's words**: the frame cap's help spoke of "busy tracks" (another port's game), now "busy scenes" in all twelve languages; the resolutions are named by their lines (720p), since this
game's picture is 1024 wide at 720 lines, not 1280.

**The emulator stopped with LSFG on and no shader files**: GCC 16's exception unwinder holds `mrs xN, gcspr_el0` behind a test the Switch never passes; Ryujinx translates it anyway and stops at the
unknown register. Not the port's fault. `tools/relink_emu.py` writes 0 there in the emulator's copy only.

Tests: 141 of the 166 scripts in `tools/tests` pass as they are. `resolve_clears_held_test.py` follows section 38's change now (142). The other 24 do not: 9 of them fail in the base's
own folder too (run there), the rest need arguments or a tool that is not on PATH here, look for another game's list, or for text this port changed on purpose (the guard's patience, the quoted
include path).

## 40. Before the recording build for PGO: even 30 fps, the last machine copies, indirect calls (2026-12-25, the user: "if everything works, you can start with the PGO + LTO")

**Even steps at the 30 fps cap** (`street12_present_two_refreshes`, on in `clos2_switch_defaults.toml`; the base leaves it to ports with a 30 fps release). The cap released the game's frames at every
second refresh, but an image went to the screen as soon as it was drawn: at the first refresh after its release, or the second when the scene was heavier. Where the work takes about one refresh the
images came unevenly, one for a single refresh and the next for three. Now each is held until its second refresh. Emulator, the user's save, the same walk, 23 windows of 10 s each:

| | Images shown for one refresh only, in 10 s of about 300 | From a frame's release to the screen |
|---|---|---|
| Off (run pace0) | up to 33; 7 of the 23 windows with 14 or more | 16.7 to 33.5 ms, changing with the scene |
| On (run pace1) | 15 once, on the way into the save; at most 7 in the others, 0 to 2 in 15 of 23 | 33.3 to 36.6 ms (43.4 in the first of these) |

The price is input that shows up to one refresh later in light scenes. Nothing changes at a cap of 60 or without one. Not measured on the console.

**The optimiser's tools were half blind in this port.** Found from the user's console profile (`out/refcmp/tool/where_saves.py`): the game thread spent 2.8 % of its samples in the register save / restore
helpers (`__restgprlr_29` and its kind), which the machine copies should have taken in. Causes, each one a wrong reading of the sources or of the generated text, never of the game:

| What was misread | What followed | Fixed in |
|---|---|---|
| `app/src/renut_branch_thunks.inc` (port 688: jumps to jumps, which replace nothing) and the code generator's own sources name the helpers: four scans took them for hooked by the port | the end of nearly every function with a frame counted as a call that reads every register; 4,854 calls stayed out of their callers' copies ("an app hook may replace it"), 86 with the fix | `direct_calls.py` (`NAMES_ONLY`), `dead_ctx_defs.py`, `call_reloads.py`, `localize_native.py`, `stale_mentions.py` |
| a comment naming `__restfpr_14` | the same for that helper | `dead_ctx_defs.py` reads code without its comments |
| `volatile_rereads.py`'s mark, a comment written like the generator's instruction comments | an unknown instruction, "reads everything", in 3,661 functions, and through them in every indirect call | the mark has no space after `//` now |
| `fres`, `frsqrte`, `nand` missing in `leaf_dead_stores.py`'s table; `vrfip128`, `vsubuwm`, `vsro128`, `vslo128` in `reg_liveness.py`'s | the same at 13 and 9 places | the tables |
| the one call of a constant target (`sub_8294A498`) kept "reads everything" although counted as a direct call | every indirect call read cr0, cr1, cr5, cr7, f9 to f13, v3 to v13 | `reg_liveness.py` (`node.hook`) |
| `flush_mode_flow.py` knew direct calls of `sub_...` only, not of the helpers | no function that returns through a helper had a known mode at its end | `flush_mode_flow.py` (`HELPER_CALL`) |

Registers that need not be handed over at a call, counted on the finished tree of code pass 5 with `reg_liveness.py --check` (register-sites: general / float / vector / condition and count): 705,037 / 202,192 /
977,350 / 154,317 before, 1,070,431 / 1,800,182 / 8,120,625 / 1,405,656 with all of it. The first cause needs a port whose register diet is off, the second any port with `volatile_rereads.py`.

**The last machine copies.** From the user's own session (`out/console/run10`, 2.88 million samples of the game thread) 396 functions more, 9 from a PC profile of the gateway and Bernhard's Wing (`prof_gate`),
8 from the first PGO run below: 1,875 functions in `localized_bulk.txt`. The profile is flat (the busiest game function has 3.0 % of the thread), so no hand-written native is worth its risk now.

**Indirect calls** (`census_gate`, PC, 3,275 sites, 125 million calls): 5 targets added to old sites, 63 new sites in `app/indirect_promotions.txt`; one more site in `app/indirect_no_cache.txt`.

**PGO round 1, in the emulator, only to make the lists** (`app/out/switch-pgo-gen`, code pass 5, no LTO; runs pgo1a and pgo1b). The counts are how often each branch ran, not times, so the emulator is good
enough for them. Two sessions of 8 and 9 minutes: the gateway and Bernhard's Wing; the throne room with its fights and Revelations' bridge. 621 `.gcda` files, 18,042 of 54,552 generated functions entered; the
machine copies have 95.9 % of the branches counted in game code. From it: `app/config/hot_edges.txt` (482 callers of 35 small functions, copied into them), `app/config/hot_functions.txt` (3,223 functions laid
side by side), 8 functions for the copies. Its `.gcda` files stay out of the final build (`out/pgo_round1`): they belong to code pass 5.

**Code pass 6, the final code** (04:07 to 04:39; `out/post_codegen.log`): 372 hooked addresses, 0 bypassed; 0 callback candidates; 1,872 bulk copies and 27 library natives. Against pass 5, which had the same
functions but the tools' misreadings only partly fixed: members inside the copies 5,824 to 10,761; member calls without a hand-over 8,533 to 16,745; flush-mode checks proven 11,818 to 12,593; functions with
registers they need not write back 3,265 to 4,454; functions proven to keep r1 9,867 to 10,929; register stores left out of real calls 9,732 to 21,287, of indirect calls 1,079 to 8,991. Callees still left out of
the copies: a call tree over the size limit 2,971, longjmp 219, a hook 86, RtlCaptureContext 81.

**The copies grew, and why they stay as they are.** 1.58 to 2.33 million lines; a few functions 5 to 15 times (sub_828871C0 435 to 6,661 lines, sub_828873E8 2,587 to 15,849). In Beautiful Katamari copies that grew
11 times made a thread 12 to 13 % slower on the console (docs/off-by-default.md, section 18). So the same walk (gateway, Bernhard's Wing; 11,429 and 11,272 frames, 10.3 million guest instructions a frame in
copies) was counted with both (`out/counts5_gate.txt`, `out/counts6_gate.txt`; `out/refcmp/tool/ctx_traffic.py` and `footprint.py`):

| | Pass 5 | Pass 6 | |
|---|---|---|---|
| Register stores per 1,000 guest instructions | 347.0 | 258.6 | -25 % |
| Register loads per 1,000 | 569.9 | 451.8 | -21 % |
| Real calls per 1,000 | 22.4 | 13.2 | -41 % |
| Save / restore helpers called per 1,000 | 5.27 | 0.00 | gone |
| Different instructions run at least once a frame | 139,151 | 161,277 | +16 % |
| Different instructions that make up 80 / 90 / 99 % of what runs | 12,604 / 26,690 / 93,617 | 17,596 / 34,398 / 119,128 | +40 / 29 / 27 % |

The throne room with its fights (`out/counts5_throne.txt`, `out/counts6_throne.txt`): stores 344.0 to 264.1, loads 559.6 to 447.3, helpers 4.64 to 0.00 per 1,000; different instructions run at least once a
frame 143,825 to 192,116 (+34 %), those of 80 / 90 / 99 % of what runs 14,972 / 30,377 / 100,739 to 20,600 / 40,266 / 132,294 (+38 / +33 / +31 %).

Less work for somewhat more code: 5.7 members a copy, about what the other ports have (Beautiful Katamari before its big closures: 9,783 members in 1,476 copies). Not the 11 times. The closure limits are the base's
own. Whether it pays on the console is not measured: only a comparison there says so.

**The checks of pass 6 on the PC, all without a fault:**

| Run | What | Result |
|---|---|---|
| verify6a | every call of a copy made twice, copy against original: the user's save, Bernhard's Wing, menus, map | 340,944,593 compared, 0 differences; 1,780 of 1,872 copies reached; 1.48 billion proven flush-mode checks, 0 wrong |
| verify6b | the same: throne room with fights, the way to the DLC | 499,407,558 compared, 0 differences; 1,823 copies reached; 2.22 billion, 0 wrong |
| guard6c | the first 4,000 calls of each thread, then one in 8: Revelations' level, seven minutes | 62,347,302 compared, 0 differences; 1.94 billion, 0 wrong |
| poison6a, poison6b | every register the copies call dead at their end is overwritten: the three scenes | right pictures, no fault |
| late6a, late6b, late6c | the late forms (`RENUT_LATE_FORMS_CHECK`, `app/out/pc_check`): the three scenes | 589.7 million stack addresses and 36.7 million vector lanes, 0 differences |

A trap of the check build: its shader table (`renut_gpu/shader_cache.cpp`, taken over from `app/out/pc`) names the compressed shaders of `app/out/pc` by path; when those are made again the old table no longer
fits ("SPIR-V shader cache decompression failed", a black picture, the game runs on). Copy the table again. And the DLC packages must lie in its own `dlc` folder (hard links are enough).

**The recording build** (`app/out/switch-pgo-gen/renut.nro`, 05:24, code pass 6, instrumented and with LTO, 146,488,554 bytes, md5 12d499012d9f6150893125c3a9896e97, the shaders inside): `fixed_ctx_check` 0 and 0. Its
emulator twin (`tools/relink_emu.py`, a second whole link) played the user's save, Bernhard's Wing, the throne room's fights and Revelations' bridge (runs rec1a and rec1b, 10 minutes each): right pictures, no
fault, the counts written every two minutes (`out/pgo_round2/streams`, 9.4 MB each). `BANJO_SWITCH_LTO_JOBS=12` makes the link 14 minutes instead of more than an hour (512 pieces of about 0.3 GB each).

**The whole chain tried once, with the emulator's two sessions as the training** (nothing in the tree changed in between): `python tools/pgo_merge.py out/pgo_round2/streams pgo-inplace --all --gen-build
app/out/switch-pgo-emu/renut.nro` (621 files), then `-DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON -DBANJO_SWITCH_LTO_JOBS=12` into `app/out/switch-pgo-use`: 25 minutes with a PC game running beside it, 6 to 7 of them the
link. NRO 113,507,562 bytes, md5 0e6914c27b26ef135f203d44dd27953b (the plain build has 103,480,554). `pgo_profile_check`: 0 functions of the three renderer files missing or changed; `fixed_ctx_check` 0 and 0 over 53,708
functions; no mismatch line in the build's log; crt0 reaches `__libnx_exception_entry` with one jump in both builds (port 738's fault is not here). Its emulator twin (`app/out/switch-use-emu`, runs use1a and use1b): the three
scenes right, no fault, the port's menu opens and writes `clos2.toml`. Code the training never entered is compiled as in a plain build (`-fprofile-partial-training`), so later chapters lose nothing.
Its speed is not known: emulator runs say nothing about it.

**The player's session** (console run 15, "Yes, copy it", 2026-12-25 08:28 to 09:49, 57 minutes with the game running, the console asleep twice): the recording build, from the save at the bright gateway on to the
Sciences District ("I must investigate Bioquimek Corporation"), handheld, cap off. Mean 30.6 fps with the counters running, no draw waited for a shader compile (64 did in run 10), no error line. Files in
`out/console/run15`: `pgo/banjo_pgo_1.stream` (9,939,453 bytes, fetched twice, the same md5), both halves of the log, the saves before and after, the NRO that was on the card before
(`clos2-nx_18268f8.nro`, md5 505fdb50182c1fd1b9ac09e10bc2d087; there is no other copy).

**The final build** (`app/out/switch-pgo-final/renut.nro`, 10:55, 114,384,106 bytes, md5 c2a750519c4687d83d11d13d552ba3e6; package `builds/2026-12-25_final_pgo_lto`):

- Training: the player's stream and the emulator's two (`out/pgo_final/streams`, merged with `--all` into `pgo-inplace`, copy in `out/pgo_final/gcda`). 18,833 of the game's functions ran, 1,040 more than in the emulator's two.
- `sha256sum -c out/pgo_round2/tree.sha256`: all 28,334 source and generated files as they were for the recording build. The commits in between touch `docs` only.
- No profile mismatch in the build's log; CMake's settings the same as the trial build's but the time stamp; `pgo_profile_check` 0 missing, 0 changed (353, 1,173 and 184 functions); `fixed_ctx_check` 53,877 functions, 0 and 0; crt0
  reaches `__libnx_exception_entry` with one jump.
- Its emulator twin (`app/out/switch-final-emu`, runs final1a and final1b): the player's newest save, fights, menus, map, the port's menu, the throne room's fights, Revelations with the bat cloud: right pictures, 0 error lines.
- 53 minutes for the build, 23 of them the link (6 to 7 the time before): the PC had other programs open, the 12 link jobs got 40 % of a core each. Order that worked: `renut_recomp` alone with 11 jobs, the 12 shards alone with 4
  (`out/build_fin.ps1 -Targets`), the rest with 11.

**A false alarm of the PC build's everyday guard** with the newest save (run final_pc15, 33 and 63 seconds after the start, both while the game was loading): `DIFFERENCE sub_8226D9A8` and `sub_8226D8C8`, both on
the word at 0x82CF22E0. That is the running total of the game's memory statistics (`sub_8226D8C8(freed, size, stats)`, called through 8226D9A8 by its `new`, 8226E1D8, and `delete`, 8226E400, without a lock). In the
second one copy and original were 44 bytes apart while the call's own size was 76: another thread's block came in between. Checked again with every call compared and the patience on (run verify15b, the same save loaded and
walked through, 10 minutes): 2,761,042 calls of 8226D9A8 and 6,712,542 of 8226D8C8, 0 differences; over all copies 399,066,784 calls, 1,754 of 1,872 reached, 0 differences. Section 19 had met 8226D9A8 the same way. The
Switch build has no guard, so nothing of this happens there.
A trap: without `--banjo_hot_bulk_lines=true` a verify run's log gives one total and does not name the copies it compared. Run verify15 (393 million calls, 0 differences) therefore proves nothing about these two.

**The streaks in the light beam** of the hall at the newest save (the fan above the blue Void Sword light): rough and yellowish, along the beam, strong when the camera stands in it. They are the game's own. The emulator
(`out/final_pics/two.png`), the PC (`captura_238_0510s.png`, `captura_252_0540s.png` there) and the recording of the original (QuzL6AP1GcA at 4911, 4922 and 4925 seconds) all have them. Nothing to change.

**On the console: 28.4 to 35.9 fps** (run 16, 2026-12-25, 11:56 to 12:21, the user: "Copy and test"; handheld, charging, cap off, the user's newest save, order new, old, old, new). Old = commit 18268f8 (505fdb50...), new = the final
build (c2a75051...); settings, shaders and save the same. The save's first picture with nothing pressed, 7 or 8 lines of 10 s a run (`out/console/run16/ab16.py`):

| Run | fps | Frame ms | 99th percentile ms | Slowest 1 % fps | Render thread ms | GPU ms | Draws |
|---|---|---|---|---|---|---|---|
| new 1 | **35.95** | 27.82 | 32.4 | 29.5 | 7.90 | 23.13 | 745 |
| old 1 | **28.70** | 34.85 | 41.2 | 23.8 | 11.50 | 22.99 | 741 |
| old 2 | **28.17** | 35.50 | 41.3 | 23.4 | 11.42 | 22.91 | 740 |
| new 2 | **35.85** | 27.89 | 32.5 | 29.7 | 7.72 | 23.06 | 745 |

- fps +26 %, the frame 35.2 to 27.9 ms (-21 %; the game thread holds it in all four runs), render thread -32 %, GPU the same.
- That is everything since 18268f8 together: the last machine copies, the optimiser tools' corrections and PGO + LTO. How much each brings was not measured. It lies at the low end of the range told before (17 to 47 %).
- Two more views with the camera turned (not quite the same angle in both, the stick's time is not exact): 29.8 to 36.4 and 31.4 to 36.6 fps.
- Moving and attacking beside the crates, new version only, one line of 10 s with six screenshots in it: 29.6 fps, 941 draws, GPU 25.9 ms. So a fight costs more than standing; the old version was not measured there.
- An estimate for the session of 24 December (run 10) if the gain is the same everywhere: 30 fps or more in about 87 % of the time, the slow stretch from 24.5 to about 31 fps on average with a quarter of it still below 30.
- Right pictures standing and moving, no error line in the four logs (`out/console/run16/{new1,old1,old2,new2}.log`), no crash report.

The final build stays on the card (read back twice, the same md5). The recording's counts (`pgo/banjo_pgo_1.stream`, 10 MB) lie there unused.

**After it:** the user set `frame_cap` = 30 themself the same day ("Let it to 30"). Next is their normal play, whose log shows where it still falls below 30 (section 42).

## 41. The smoke, and the player's settings as the defaults (2026-12-25)

**The question** (the user, who had started a new game to compare): does the smoke look greyer than it should? Their reference picture is Dracula's tomb, the first scene after the prologue. **Answer: no
fault, in the Switch build or the PC build.** The smoke has the reference's colour and thickness; how thick it is at a given moment is chance.

**Going straight to a scene.** The save is `savegame/data.dat` (1,081,348 bytes, little-endian): one block at 0 (the last checkpoint), one at 0x80000 (the mission's start), one at 0x100000 (the profile, with the
game's own gamma as `RT_CopyRamp`: 0 = middle, negative = darker), then 4 bytes: the sum over all bytes before of (byte xor (position and 255)). A block is a list of keys and values as text (`Checkpoint@Map`,
`Checkpoint@Mission`, `Checkpoint@SpawnPoint`, `Checkpoint@SectionList`, `MainMission@...`). `tools/clos2_save_goto.py SAVE --show` prints it, `--mission Awake_1 --map Cathepre --out NEW` makes a save that starts there.
The missions in order are in `levels/missionlist.lc` of `Data00.packed`; the tomb is `Awake_1` on `Cathepre`, the prologue `Siege_1` to `Siege_8B` on `Throne`.

**How the game draws smoke.** Every effect is an XML definition in `Data00.packed` (`fx/**/*.ps.xml`, 2,296 of them). Those with the pass REDUCTION or REDUCTION_LOW go into a layer of half the size (colour in gamma 2, alpha = how much of the
scene is left), laid over the HDR scene as scene x alpha + colour² x 8. `LightColor` is how much the scene's lamps colour the clouds (0: the fixed colour, 1: the lamps', worked out by
the CPU; values between are used too, not followed in the code). In the tomb (PC capture): eight fog draws in a fixed brown (0.580, 0.423, 0.235), two in a darker one (0.384, 0.275, 0.157), and `fx/environment/fog/cathedral/fog3`, coloured by the
candles (0.996, 0.784, 0.549 and darker), two new clouds a second at **random places**, each 12 to 16 seconds long and growing.

**Measured** at the same camera position (the camera flies in on rails; `out/console/run17/refexact.py` finds, for every run, the frame and the crop whose edges fit the reference best, then takes the same places in both), mean
red/green/blue and the shares:

| Picture | Wall left of the coffin | Wall right of the curtain | At the statue's foot |
|---|---|---|---|
| **The user's reference** | 46 31 18 (0.488 0.323 0.188) | 84 57 34 (0.480 0.323 0.196) | 88 62 38 (0.468 0.329 0.203) |
| Switch build (emulator), run tomb5 | 29 19 10 (0.501 0.322 0.176) | 70 47 29 (0.482 0.321 0.197) | 78 55 33 (0.469 0.330 0.202) |
| tomb6 | 31 20 11 | 76 52 34 (0.472 0.320 0.208) | 86 60 40 (0.461 0.325 0.214) |
| tomb2, tomb4 | 35 21 11, 26 16 8 | 64 41 26, 66 41 24 | 76 53 34, 72 49 29 |
| tomb1, tomb3 (thin) | 16 7 3, 37 23 13 | 50 28 16, 48 24 13 | 54 33 18, 54 32 17 |
| PC build, two runs | 35 22 13, 44 29 17 | 76 51 33, 74 48 30 | 84 60 39, 73 48 30 |

- Thin smoke is redder (the red curtain and the brown fog show through), thick smoke greyer: that holds for all of them. In thick smoke the shares of red, green and blue are the reference's within about 0.01.
- The Xbox 360 recording (QuzL6AP1GcA, 1690 to 1706 s) happens to show a thin moment (at 1700 s: 19 9 3, 55 25 10, 61 35 13 in hand-placed areas), the reference a thick one; ours lie between and at both ends. The same recording's health bar and relic icon have our colours (`hud.py`), its solid things in the
  tomb too.
- The factory hall of the user's old save, the console's own screenshots of run 16 against the same recording at 4911 to 4925 s: the haze's shares are 0.329 0.360 0.311 and 0.331 0.370 0.299 on the Switch, 0.331 0.363 0.306 and 0.332 0.371 0.298 in
  the recording. The rough yellowish beam is there too. Picture: `out/console/run17/smoke_side_by_side.png`.
- The real answers to the light queries (section 31) make no difference to the smoke: three runs with and three without them overlap.
- The prologue in the user's new game (console screenshots) against the recording: the same colours, darker only by the game's own gamma slider, which stands at -0.66 in that save.
- Grey steam and grey ground fog are the original's own look in the city: recording part 6 (T8fUNrndlmE) at 585 s, part 7 (GxFi5-5DyXc) at 209 and 495 to 515 s, the gorgon fight in part 5. The factory's steam jet
  (`fx/environment/steam/pharmaentr/steam1r`) is defined as neutral grey (0.663, 0.663, 0.663), coloured by the lamps to 0.6.
- The port's own Brightness at +3 makes everything lighter but does not change the smoke's colour against the rest.

**Wrong turns, for the next time:** one run is not enough where the game uses chance. The first pictures (two thick runs of the PC build beside a thin moment of the recording) looked like a fault of the PC build, one thin run of the Switch build like the
proof that only the PC build has it. Five more runs and the reference measured by numbers showed that both are normal.

**The player's settings as the defaults** ("read my port settings and make those the default for when we bundle the installer"). Read from the console's card at 13:07. The installer brings no `clos2.toml`: the program writes
`app/clos2_switch.toml`, which is compiled in, at its first start. New in it: `input_menu_combo = "L+R+PLUS"` and `[input_p1]` a = "A", b = "B", x = "X", y = "Y". The rest of the player's choices were the defaults already (30 fps cap, 720 lines and no
dynamic resolution in handheld, SMAA, brightness 0, English). Left out: `log_level`, `log_file_writer`, `prototype_report_seconds`, `profiler_overlay_combo`, which are there for the measuring only.

**No new build for it.** The new text has exactly the length of the old one (1,193 bytes), so `tools/clos2_set_player_defaults.py IN.nro OUT.nro` puts it into the finished NRO and checks that every byte outside it stays. The program that was trained, measured
and tested is therefore the one the installer gets: `builds/2026-12-25_final_pgo_lto_defaults` (md5 ec11a8f67be51f86fd9fe9bd1207bf94, made from c2a750519c4687d83d11d13d552ba3e6). A text of another length needs the real build with the same profile. The next
build from the sources has the new defaults by itself. The user's card needs nothing: its own file holds these values.

**Checked** in the emulator with the twin (`app/out/switch-final-emu-def`, runs first_def and first_def3): without a `clos2.toml` the program writes exactly `app/clos2_switch.toml`; at the next start the port's menu shows 30 fps, 720p, dynamic resolution off, brightness 0, SMAA
and A, B, X, Y by letter, and the game runs at 30.0 fps. L+R+PLUS cannot be pressed by the emulator's test pad (`window_switch.cpp` knows only the old six there); the player uses it on the console since 2026-12-24.
**A trap**: a test script that puts keys in front of `[input_p1]` must look for the whole line, not for the characters (a comment had them too, and the whole file was then not valid and not read).

**For the installer page this file is not the one**: it has the translated game shaders inside. The page needs the same program linked without them (section 43).

## 42. What is still open, and what is not needed (2026-12-25, the user: "check the still to do list, is it relevant or not required now")

Every list written so far was gone through: "Still to do for a steady 30" (told to the user on 24 December), the morning report's "What is next" and "Your decisions", `clos2-near-exact.md`, and the "not yet" lines of these notes.

**Done, off the list:** the fixes of 25 December handed to the base (items 26 to 32 of the handoff); the scene's copies measured on the console (section 38); PGO + LTO (40); the 30 fps cap, set by the user and the default; the user's settings as the installer's defaults (41); lights through walls on the
Switch (31, 36); the freezes for shaders (33, 35, 36); the dark areas and the smoke, both as in the original (32, 36, 37, 41); untouched DLC files (18); the poison race on the final code; a forwarder on the Home menu (the user's).

**Still needed:**

| What | Why | Needs |
|---|---|---|
| The later chapters | The user's save of 25 December is at `AcolOne_1A`, about step 44 of 276 in `levels/missionlist.lc`. Nothing after it has run in any version. A fix found there means a new training session, so early is better | The emulator: `tools/clos2_save_goto.py` starts at any mission. Then the user's play |
| 30 fps in normal play | The opening holds it (below). Not known yet for the city, where the slow stretch of 24 December was | The log of the user's next sessions |
| TV mode on the console | Only tried in the emulator (section 39). It draws 720 lines there too | The dock, about ten minutes, the user's word |
| The rest of Revelations on the console | Only its start ran there; its tower and the bat cloud ran on the PC and in the emulator | The user's play or a run with their word |
| Publishing the installer | `release/` holds the final version since 25 December (0.2.0, section 43). Before it goes out: a package made with 0.2.1 (its program has not run on the console; the same fix has, section 46), the check for personal details, `test/check_release.py` with `release/` committed | Only when the user wants a release |

**Not needed now:**

| What | Why not |
|---|---|
| Lights through walls on the PC version | Only that version has it; the Switch is the goal. Needed if the PC version is to be played or given to others |
| Smaller movies (section 17) | About 700 MB less on the card; needs two downloads and a second loss of quality: the user's decision |
| Loose loop barriers, NaN signs, relaxed floats, the cleared switches | No measured gain here, and each would need a new training session |
| Hand-written functions for this game | The load is spread over 1,769 functions (section 33), and PGO + LTO has taken 21 % off the frame |
| A setting for lighter shadows only | Gamma and Brightness do it |
| The 1.4 s pause at START on the title | The Revelations package is opened there, once per start |
| The PC window's title and icon | Still the base's. Only for a PC release |
| Cleaning up | 126 GB are free. The old packages and the first DLC files are about 3 GB; the test runs' logs and pictures are far more: `out/pc_runs` 46 GB, `out/emu_runs` 15 GB (these notes point to some of them). `builds/copy_over_usb` is hard links to the game's files, so deleting it frees nothing |
| Telling the Dragon Age II session of the optimiser tools' misreadings | Its work is paused; when it goes on |

**The user's new game with the final version and the 30 cap** (log renut_022 of 25 December, `out/console/run18`, `fps18.py`): the opening's fights, 12:58:45 to 13:03:45. 29.9 fps on average, every 10 s between 29.1 and 30.0, 29 of 30 of them at
29.5 or more. GPU 28.9 ms a frame on average, 33.5 ms in the heaviest 10 s, so the graphics chip has little to spare there. Three single frames of 87 to 98 ms: two at a checkpoint (the game writes its save and loads the next part), one not
looked at. No shader compiled. The three error lines of the log (`xeXamUserReadProfileSettingsEx requested unimplemented setting 00000000`) come once, when a new game starts without a save.

**What the 10 s report costs on the game thread** (its own line "report took"): on the console 2.8 ms at most in this session, 1.3 to 1.7 in runs 1, 2, 12 and 16, once 10.4 in the 57 minutes of run 15. So it makes no hitch there. The
95 ms of 24 December (progress log, 08:27) are a source comment's figure, not measured here; the emulator's runs have up to 125.

**The saves on the card** (2026-12-25, 14:40, "Put it back"): the user's old save is in place again, all four files the same as the copy on the PC (`out/console/run17/save_user_1252`). The new game's save lies beside it as
`save_newgame_2026-12-25` (copy: `out/console/run18/save_new_game`).

## 43. The final version in the installer: release 0.2.0 (2026-12-25, the user: "Yes, put it in")

**The program** is the final build (section 40) linked again without the translated game shaders: `app/out/switch-pgo-final` with `-DBANJO_RENUT_RELEASE_SHADERS=ON` (`out/build_fin_release.ps1`; `tools/renut_release_shaders.py` first, for
the shader table without SPIR-V). 87,223,530 bytes, md5 501770392234a30995821ce089fa8215, kept in `out/release_1225` with its ELF; the final build's own files are kept in `out/final_keep`.

- The same sources: `sha256sum -c out/pgo_round2/tree.sha256`, 28,334 files, only `app/clos2_switch.toml` (the player's defaults) differs. The same profile, no mismatch line; CMake's settings differ only in the shader option and its two paths.
- No game shader in it: 0 of 600 samples of the shader packages and 0 of 30 original containers are found, while the final build has all 600. No user path, name or home address in it.
- It is a link of its own, so its code need not lie at the same addresses as in the build measured in section 40. It ran on the console the same evening at the same speed (section 44).
- `app/out/switch-pgo-final` is now configured without the shaders. For a normal build there: `out/build_fin.ps1` with `-DBANJO_RENUT_RELEASE_SHADERS=OFF` added.

**The shaders**: `variants.txt` has 70,473 variants (7,235 before): the console's list of run 11 and the list of the chapter runs of 25 December, the log of run 15, and the predictions from score 0.01 on, with the options of section 35.
Of the 93 variants those chapter runs met beyond the emulator's old file, the file on the user's card had 78; the new list has the other 15 from the recording. One level only (`--coverage 77:0.01`): the page adds its further levels to the
first, so a smaller choice would have to be the default. The number is the held-back measurement of section 35, not a promise.

**No dictionary in the release.** The native shader files are compressed against two zstd dictionaries trained on the game's shaders. Such a dictionary holds pieces of them (51 of 60 samples of ours were found in the compiled shaders), so it is
game data and must not be handed out. The page now makes both from the player's own shaders (`--own-dicts 1024:512`, manifest `own_dicts`, `lib/zstd.js` `joinDict`): some of them, evenly spread, one after the other, taken by zstd as plain content. The
NRO reads them as they are (`ZSTD_createDDict`; up to 4 MB). Measured on samples:

| | Trained, 128 KB | From the player's shaders |
|---|---|---|
| Compiled variants (2,500) | 4.27 times | 3.92 at 128 KB, 4.30 at 256 KB, **4.79 at 512 KB**; without any 2.40 |
| Shader texts (700) | the native package: 157 MB to 13.8 MB | 9.7 at 128 KB, 10.0 at 256, 10.6 at 512, **10.9 at 1 MB**, 11.3 at 2 MB |

The texts matter beyond the size: without a dictionary the page wrote 166 MB of plain texts, and the program then reads each from the card when its shader is made. With one it holds them in memory, as the version on the user's card does.

**A trap for the tools here:** `deko3d_variant_cache.py`'s `zstd_dict` takes trained dictionaries only. To read a file made by the page, give `ZstdDict` `is_raw=True` (`out/release_1225/compare.py`). Not changed in `tools/` so that the tree stays the one of the
PGO training.

**The page's keys are not the native ones.** A variant's key is the hash of its text, and the page spells most texts otherwise (section 25): only 17,528 of the first package's 70,474 keys are in the file of the user's card. By content 70,450 of them are byte for
byte programs of that file. So `deko3d_glsl.bin` and `deko3d_shaders.bin` of one package belong together: never mix them with those of a full package.

**Checked** (2026-12-25, 15:55 to 16:46):

| What | Result |
|---|---|
| The page in Chrome (hidden), the user's disc image, update and DLC folder | 803 s, 4.97 GB, 5,818 shaders, 70,474 variants, none failed; every mix-up of the fields still answered rightly |
| The same in Node without the DLC, now the manifest's reference | 702 s, 5,817 shaders, 70,461 variants |
| `check_zip.py` on both | 522 and 518 entries, CRCs, program, update, 512 disc files: OK |
| `out/release_1225/compare.py` on both | every text and variant unpacks; each text's own compiled form is in the shader file; 70,450 of 70,474 variants are byte for byte programs of the user's card's file, 7 more were compiled by the emulator, 17 are new |
| The package's shader files, list and program (its emulator twin, `app/out/switch-release-emu`) in the emulator (`out/release_1225/emu_test.sh`) | first start without a settings file: writes the player's defaults; then the user's save, walking and attacking: right pictures, 0 error lines, 14 MB of texts in memory, 9 variants made in the first start and none after it |

With the DLC the page says "not the reference build's", because Revelations brings a shader of its own; the reference is the build without it.

## 44. The installer's version on the console, and a start that crashed the Switch (run 19, 2026-12-25, 18:08 to 19:31, the user: "Yes, test it")

The package was built again through the page, with the disc image, update and DLC. Its program, both shader files and pipeline list went onto the card beside the user's files, which waited under other names (`out/console/run19/swap.py`: renames only).
The card's own `game_root` and `dlc` were used; the package's have the same sizes.

**It works, at the same speed.** First start without a settings file: title screen in under a minute, the player's defaults written, the user's save loaded, walked and attacked: right picture. Then with the cap off, the save's first picture, 7 lines of 10 s each:

| Run | fps | Frame ms | 99th percentile ms | Render thread ms | GPU ms |
|---|---|---|---|---|---|
| installer 1 | 36.76 | 27.21 | 31.4 | 7.55 | 23.10 |
| user's 1 | 36.76 | 27.20 | 31.5 | 7.57 | 23.08 |
| user's 2 | 36.94 | 27.07 | 31.9 | 7.59 | 23.09 |
| installer 2 | did not start, see below | | | | |

0 error lines, no shader made while playing. The order was to be ABBA; the last run is missing, so a drift within the session is not ruled out, but the two versions lie within 0.2 fps.

**The crash.** The fifth start of the evening (19:12:58, installer's version) stayed black. Someone pressed Home after about 45 s; resumed at 19:15:36 it was still black. At 19:16:26 the game crashed (2168-0002), two seconds later the
system's graphics service nvservices (2001-0103), and with it the Switch. All of it is in `out/console/run19` (`crash/`, `i2.log`, `rex/`, `sym.py`).

What the reports show:
- The game's main thread was in its first memory set-up: `sub_82266CA8` writes the last word of the main pool (guest BFC9FFCC; the pool is 206 MB from B2EA01E8). It never drew.
- It made about 148,000 page faults a second, every one answered "handled" (profile column "SDK handler"; 0 in good runs). So our records had that page as mapped and writable while the kernel did not have it.
- About 3 s of log lines are missing (19:12:59.0 to 19:13:01.9), from several threads: one batch of the log writer did not reach the card.
- 2001-0103 is 0xCE01, "out of the kernel's memory blocks". Those are shared by the whole console.

**The fault in the code** (read, not reproduced), `sdk/src/core/guest_memory_switch.cpp`, from port 56 of the base: when a chunk cannot be mapped into a view in one call, `MapChunkIntoViewPagewise` maps it page by page and takes every page that fails for one
"already mapped", whatever the kernel's answer was. That is right for 0xD401, for which it was made. With 0xCE01 the pages are missing, the chunk is still noted as mapped, and the game faults on them forever. `RexGmCommit` waits and tries again on
0xCE01; mapping into a view does not. And thousands of single pages use up more of the very blocks that are short.
**Likely, not proven:** the first map failed with 0xCE01. The line that would say so ("[gm] fallbacks ... first failed map") belongs to the lost batch. Why the blocks were short on that start is not known (the fifth start
of the evening; other homebrew and the remote-control modules use them too).

**Not the installer's:** the same source is in the user's version. All starts seen before, of any version, were good, so it is rare.

**The fix to make** (made the same evening, section 45): 0xCE01 at a view's map waits and tries again as the commit does; page by page only 0xD401 counts as mapped already; anything else ends with a message instead of a hang. It is a change in `sdk` after the PGO training: the user's decision.

**After it:** the user's files are back under their names and read back: program c2a75051..., settings and the four save files unchanged, all 74,124 shader variants readable. The installer's files stay on the card as `*.inst` (about 188 MB; nothing is deleted there).

**Two smaller things:**
- The buttons by letter in the defaults are `[input_p1]`. A wireless pad used while the console is in the hand counts as player 2 (the console itself is player 1), so it has the buttons by position: there the Switch's B accepts. The remote control is such a pad.
- Windows kept the hidden Chrome on the four small cores: the package would have taken over an hour. With that limit lifted it went on at full speed. A player's window that is minimised or covered may meet the same; the page does not say so yet.

## 45. The fix for the black start (2026-12-25, 19:35 to 20:35, the user: "Yes, fix it", without a new training session)

**In the code** (commit 53a4982, `sdk/src/core`):
- A chunk's map into a view waits when the kernel answers 0xCE01, 100 ms at a time, 5 s in all for one chunk, as `RexGmCommit` does. It no longer goes page by page then, which needs more of what is short.
- Page by page (port 56's case, 0xD401) a page counts as "already mapped" only when the kernel says it has it (`svcQueryMemory`).
- A page recorded as mapped that the kernel does not have is mapped again (`RexGmFaultIn`). This ends the endless faults whatever made the record wrong, so it does not rest on the 0xCE01 guess of section 44.
- What still cannot be mapped ends the game with "guest memory could not be mapped, kernel result ..." in `logs/rex/rex_crash.log`, not with a black screen.
- The "[gm] fallbacks" line also counts lost pages mapped again. In good runs there is no such line at all.

**Test** (since the sync of 29 December 2026 the base's wider form of it, `python tools/tests/guest_memory_holes_test.py`): the real file against a pretend kernel on the PC, 8 cases. The new code passes all; the old code (`--old d0a15ee`) fails 12 checks and faults forever after a shortage of only 7 tries.
The emulator cannot show this: Ryujinx delivers no such faults and maps everything at once.

**The profile is kept.** The same training as section 40; the user decided against a new one. Compared function by function with the build on the card (`out/fix_1225/cmpelf.py`, address bits masked): 153,145 of 153,153 the same. Different are the six of the fix
and `sub_821D7340` (with its second name): the same source, but the call of a register-save helper is a call now instead of a copy, the inliner's limit for the whole program falls one call earlier.

| Build | File | md5 |
|---|---|---|
| The user's version | `out/fix_1225/renut.nro`, 114,388,202 bytes | 945e741952503b49d21fac474e86018a (built twice, the same) |
| The installer's | `out/fix_1225/release/renut.nro`, 87,227,626 bytes | 3f24ac4c79069ca172704f2ed6429958 |

`app/out/switch-pgo-final` is configured WITH the shaders again. The shader files on the card stay as they are for either.

**Emulator** (`out/fix_1225/emu_test.sh`, `emu_test_user.sh`): both versions' twins, each with its own shader files (the user's: the very files of the card): a first start that writes the player's defaults, then the user's save, walking, attacking, both magic weapons: right pictures, 0 error lines, no shader made, no "[gm]" line.

**The installer** is 0.2.1: only the program and its hash changed. 0 of 600 samples of the shader packages are in it, while the user's version has all. A whole package with it was not made again.

**Can the sysmodules be the cause?** (the user's question) In part. By the published kernel source (Atmosphere, `kern_kernel.hpp` and `.cpp`) games have a table of 20,000 memory blocks and system programs one of 10,000 of their own, so sysmodules cannot use up the game's. But the block info (4,000)
and the page tables are one pool for all, and each being empty gives the same 0xCE01. nvservices, a system program, stopped with it too, which fits a shared pool. So sysmodules can make it tighter; that they did is not shown. The game is by far the larger user, and it had been closed and started several times shortly before.

## 46. The fix on the console (run 20, 2026-12-25, 20:28 to 21:05, the user: "Yes, copy and test")

The user's version with the fix (`out/fix_1225/renut.nro`, md5 945e7417...) is `clos2-nx.nro` on the card since then, read back whole. The one from before lies beside it as `clos2-nx.nro.old`.

- **Starts:** 12 of 12 good, 10 of them in a row, each closed at the title screen and started again within seconds (`out/console/run20/quick.sh`): title screen after 57 to 58 s every time. 0 error lines, no new crash report.
- **The new code never had to step in:** no "[gm]" line in any of the 12 logs. So the shortage did not come up again, and this shows that the fix harms nothing, not that it cures the fault: that rests on the PC test (section 45). With the fault as rare as it was, 12 good starts were likely without the fix too.
- **Speed** (cap off, the save's first picture, 7 lines of 10 s each, `ab20.py`):

| Run, in this order | fps | Frame ms | 99th percentile ms | Render thread ms | GPU ms |
|---|---|---|---|---|---|
| with the fix 1 | 36.69 | 27.25 | 32.3 | 7.72 | 23.13 |
| before the fix | 36.54 | 27.37 | 31.7 | 7.57 | 23.11 |
| with the fix 2 | 36.76 | 27.20 | 31.8 | 7.60 | 23.12 |

No difference (run 19 the same evening: 36.76 and 36.94 for the version before the fix).
- **After it:** the user's settings (30 fps cap) are in place again, the save's four files unchanged. New on the card: `clos2-nx.nro.old`, `clos2.toml.speedtest`, the logs renut_027 to renut_039.
- If a black start ever comes back: `logs/rex/rex_crash.log` now names the reason, and the "[gm] fallbacks" line of the log says whether the new code stepped in.

## 47. Both repositories on GitHub, private (2026-12-25, 21:05 to 21:20, the user: "cleanup the trees and upload both")

- `jetstrike94/clos2-nx` and `jetstrike94/clos2-nx-installer`, both private (the user's word; without signing in GitHub answers 404). Branch `main`, the whole history; their one-line first commits are joined in, nothing was forced.
- Checked before: every file of both histories (24,557 and 268). No personal details, no home-network address, no key (one chance match in base64), no game file, game shader or generated code. All commits use the GitHub noreply address.
- `pgo-inplace/` (the profile of the current builds) is in the repository now. The installer's `release/` too, as 0.2.1; `test/check_release.py`: 4 of 4 files match the manifest, in a fresh clone as well. Its NRO is the recompiled program, without the game's shaders and files.
- Not done: no GitHub release or tag, no GitHub Pages. Making either repository public is the user's decision. Before that: a package made with 0.2.1 on the console.
- Work folders (`out/`, `app/out/`) are not in git and were left alone.

## 48. The repository without what this port does not use (2026-12-25, 21:25 to 23:20, the user: "cleanup all unnecessary files from the clos2-nx repo")

- 511 MB in 25,011 files became 188 MB in 7,666. The history keeps everything: `git checkout ca04be06 -- <path>` brings a file back. The ultimate base has it all too.
- **How it was chosen:** the files the Switch and PC builds, uam and glslang really read (ninja's records of 10 build folders, 3,809 of them). A library's source stays when a configuration of this build could compile it.
- **Out:** the libraries' tests, documentation and examples (208 MB); FFmpeg's sources the SDK's CMake does not list (66 MB); SPIRV-Tools' sources, only its headers are read (27 MB); MoltenVK, vulkan-loader and metal-cpp, for Apple systems only (16 MB); `natives/`, `shaders/`, `tools/renut_patches/` and the tools and pages of other games (10 MB, with nfsmw-nx's uncompiled renderer in `app/src/native`).
- `tools/clos2_library_natives.py` and `tools/natives_find.py` read `natives/`: copy it from the base before running them.
- **Found on the way:** nine generated FFmpeg files (`config.h`, `avconfig.h`, the codec lists) were kept out of git by FFmpeg's own `.gitignore`, so a fresh clone could not build. They are in now, the same as the base's.
- **Checked:** a fresh clone with only the generated code, the shaders, spirv-cross and the DXC files put beside it built from nothing: the code generator, uam, glslangValidator, the Switch NRO (1,252 steps) and the PC program, no compile failure. The clone
  also found two folders the first list had missed (the shader translator compiles `zstd/programs` and `xxHash/cli`; its build folder lies inside the PC one): back in. The trained final build in this folder needs only its version stamp again.
  `tools/tests`: the same 26 fail before and after (they need arguments, a compiler on the path or another game); one test went with `natives/`. Not run: the clone's two programs. The test clone is `out/clean_check` (6 GB, not in git; can go).

## 49. Release 1.0 (2026-12-25, 23:20 to 23:35, the user: "create the 0.2.1 release on GitHub call it v1.0", "Yes, update to 1.0")

- The installer's repository was public by then, with GitHub Pages on and a release "v1.0" (tag `release`), all from the user's account. A push to its `main` changes the public page https://jetstrike94.github.io/clos2-nx-installer/.
- 1.0 is the program tested as 0.2.1: only the 16 bytes of its version label (NACP, 0x532ed4a) changed, from "0.1.0" to "1.0"; `app/CMakeLists.txt` says 1.0 as well for later builds. sha256 4deede61...; `test/check_release.py` passes on HEAD and on the public page.
- The tag `release` was moved from 7b95dcf to 2b733e1, so the release's source download holds 1.0. Its text on GitHub needs the user's sign-in: ready in `out/release_v1.0_text.md`.
- Still open: a whole package made with it on the console; this repository (the source of a GPL-3.0 program that is now public) is private: the user's decision.

## 50. The working folder cleaned up (2026-12-26, the user: "cleanup the local folder on the pc", "Yes, delete all five")

101 GB deleted for good. What earlier sections name and is gone:
- the pictures and captures (.png, .rdc) of `out/pc_runs` and `out/emu_runs`; their logs are still there;
- the tree copies `miss_tree` and `pass_tree`; the build folders in `app/out` but `pc`, `pc_dlc`, `pc_play`, `renut_switch_release` and `switch-pgo-final`. The recording build (`switch-pgo-gen`), the check build (`pc_check`) and the emulator twins have to be built again when needed;
- in `out`: scale, rdc, parts, lists, before_kill_lanes, pass2_sym, gen_done, gen_pass4, gen_pass5, gen_test, gen_raw, final_keep, normal_nro, pass3_keep, ptrscan, release_nro, gmem, shots_far1, emu_after_1225, emu_after_1225b, hot_pass5, before_pass6, speed60_r*.npz. Their small scripts are in `out/kept_scripts`;
- every package in `builds` (all from before the fix of section 45) and `builds/copy_over_usb`.

Still there: the user's version and the installer's program with their ELF files (`out/fix_1225`), the console runs with all saves (`out/console`, `out/saves`), what `make_release.sh` reads, the profile (`pgo-inplace`).
All 72,064 files that were to stay were compared by name and size before and after.

## 51. The black book when docked (2026-12-27, the user: "check my last two screenshots, the book becomes black when the switch is in docked mode")

**Seen:** version 1.0, docked: both pages of the menu book and their text black; frame, ribbon and button hints right. Handheld right. The emulator showed the same docked, with the default settings. With the docked resolution at 1080 the book was right.

**Cause** (draw log, `out/console/book_1227/dl`): on the book screens the game draws its final picture in two halves by the stencil. Draw 126 (the final composite, 2704783DB3104059) fills everything but the pages (EQUAL, reference 0, mask 0x80), draw 127 copies the pages in (NOTEQUAL, the same reference and mask).
Docked, the 3D is drawn at 720 lines and enlarged to 1080 right after the composite, and the rest of the frame goes into the enlarged picture. That came between the two halves. The enlarged picture's stencil is 0 everywhere, so the second half filled nothing. Handheld enlarges nothing.
The title screen's composite has no stencil test.

**The fix** (`renut_split_composite`, on; `render/split_composite_rule.h`, `ui_scale.cpp`): a composite with a stencil test that can fail, after which the enlargement would run, holds SMAA and the enlargement back until the other half is drawn (same target, same depth surface, same reference and mask, opposite test).
Any other draw, or a resolve, runs them first, as before. It acts only when the picture is enlarged: handheld and docked at 1080 take the same way as before.
A difference that stays: handheld, SMAA runs between the halves as before, so the pages get none; docked, the pages get it now.

**Checked** (emulator, `out/console/book_1227`, `python tools/relink_emu.py --from switch-pgo-final --to book-fix-emu`):

| Run | Result |
|---|---|
| docked, both start screens and the page turn | right; the log names the two halves once |
| docked, the user's save: loading, play, pause book, map book | right, 0 error lines |
| handheld, before and after the fix | looks the same; the new code never acts (0 lines). The book sways, so no two frames could be compared pixel by pixel |

`tools/tests/split_composite_rule_test.cpp` passes. NOT checked: on the Switch, its speed there, the PC version (not built).

**The build:** `out/console/book_1227/fixed/renut.nro` (the user's version, shaders built in, 114,404,586 bytes, md5 52eae1b1...). It uses the profile of section 40 (`pgo-inplace`), not a new training: `pgo_profile_check.py` finds 2 of 1,173 functions of `draw.cpp` changed, none in `textures.cpp` and `queued.cpp`. The edits keep the line numbers of `draw.cpp`, `smaa.cpp` and `fxaa.cpp`, by which GCC finds the profile.

**The shader input was gone** (`app/out/renut_switch`, deleted in section 50's clean-up; a build with shaders needs it). `tools/switch_shaders.ps1` makes it again (20 minutes), but 5 of the 5,818 GLSL texts came out different (without the pre-computed constants part; why is not known) and the package with them.
So the package was taken out of the last build's object file instead: byte for byte the one in the user's version of section 45. Keep `app/out/renut_switch`.

**The installer's version:** since the fresh install of 26 December the card runs the installer's program (no shaders built in). The same source built that way: `out/console/book_1227/fixed_release/renut.nro`, 87,244,010 bytes, md5 75f2ec6b..., version label "1.0". This is the one that fits the card.
Its emulator twin with an installer package's shader files (`emu_release.sh`, docked, the same way through the game): right, 0 error lines, the halves named once. `app/out/switch-pgo-final` is configured WITHOUT the shaders now.
28 shader variants were compiled during that docked run; the handheld tests of section 45 had none. They are the game's own shaders, so most likely the shipped list lacks variants only TV mode uses. Not looked into; on the Switch each would cost a short wait once.

On the user's Switch since 27 December, 14:28, the old program beside it as `clos2-nx-v1.0.nro.old` (to go back: rename the two). Not started there yet.

**On the Switch** (27 December, the user: "the book works now"). Speed there not measured.

## 52. Release 1.0.1 (2026-12-27, the user: "update the installer too, do we need to update pGO?")

**The profile still fits, no new training advised.** `tools/pgo_profile_check.py` with the changed files named:

| Source | Functions | Not in the profile | Changed |
|---|---|---|---|
| `draw.cpp` | 1,173 | 0 | 2 |
| `textures.cpp`, `queued.cpp` | 537 | 0 | 0 |
| `ui_scale.cpp` | 111 | 18 | 15 (the tool says LOST) |
| `smaa.cpp`, `fxaa.cpp` | 258 | 0 | 2 |

The two in `draw.cpp` are `DrawStateLocked`, a short wrapper run for every draw, and `ResolveTargetsLocked`, run for the copies between targets. The work of a draw is in `DrawStateLockedInner`, which has its profile.
`ui_scale.cpp` is the enlargement and the hold, done once a frame. The build has `-fprofile-partial-training`: a function without a profile is compiled for speed, not for size. This is reasoning, not a measurement.

**The program:** `fixed_release/renut.nro` (the one on the user's Switch) with only its version label changed (NACP, 0x5332d4a, "1.0" to "1.0.1"): 87,244,010 bytes, sha256 bdf0e816..., md5 1e71600e.... `app/CMakeLists.txt` says 1.0.1 for later builds.
Shader list and texts as in 1.0, so 1.0 is updated by replacing `clos2-nx.nro` alone. Not in it: the 28 variants the docked run compiled (section 51), most of them while loading.

**Checked** (`test/check_release.py` on the commit: 4 of 4 files; a whole package in Node from the disc's files and the update, without the DLC): 1,143 s with 12 threads, 5,817 shaders and 70,461 variants, the same as the release's reference build; the program in the zip is bdf0e816....
`check_zip.py` needs Python's `lz4`, gone from this PC: run with a stand-in that fails when called (this game has no LZ4 file). NOT done: the page in a browser with these files (its code did not change), 1.0.1 itself on a Switch (the same program but for the label is there).
Installer commit 2be7def, local; its release text is `out/release_v1.0.1_text.md`.

**Published** 27 December, 15:57 (the user: "Yes, publish it", with the profile of section 40): installer `main` = 2be7def; `check_release.py` on the public page: 4 of 4 files. The tag `release` and GitHub's release "v1.0" are unchanged: a release entry for 1.0.1 needs the user's sign-in.

## 53. Release 1.1 prepared (2026-12-31, the user: "Release first", "Yes, fix it")

**The program:** this branch at c45895d5, PGO and LTO, without the game's shaders in it (`-DBANJO_RENUT_RELEASE_SHADERS=ON`): `out/release_11/prog/renut.nro`, 66,899,178 bytes, sha256 54d9ef4d..., md5 d0671a86....
A first 1.1 of the same day (md5 23bb6588..., `prog_first`) went through the long console run; the later one differs in `switch_apm.cpp` alone.

**The undocking fault.** Started in the dock the port asked for nothing, so after undocking the GPU stayed at the system's 307.2 MHz: 26.3 fps in the teleport room, GPU 38 ms. Now the request stays open and is made at the third second out of the dock.

| Teleport room, by Status Monitor | GPU | Load | Frames in a second |
|---|---|---|---|
| Undocked, before the fix | 307.2 MHz | 100 % | 26 |
| Undocked, first and second time, after it | 460.8 MHz | 85 % | 30 |
| Docked before and between | 768 MHz | 89 % | 30 |

**The package:** 5,817 shaders, 95,343 variants. The first list lacked six vertex variants (the logs of one run were not in it): found because the console's file grew at its first start. After the correction the file has the same keys and programs as the console's.
An owner of 1.0.1 has to make the whole package again: the shader texts changed, and with the old files the game compiles while playing.

**Measured on the console with the 1.1 files** (run 29, 31 December): docked 30.0 fps at 1600x900 in the hall (GPU 27.5 ms) and at 1472x828 in the teleport room; a start in handheld 30.0 fps, GPU 23.4 ms; no errors, no shader compiled in play, no crash report. The last build has only the undocking test behind it (about seven minutes, default settings), without a log of its own.

**Left for the next version:** Status Monitor's average FPS can stand still after a drop (`switch_saltynx.cpp:857`, in the base too; display only). The base has moved on to 172efc30 (port 2083).
Release text: `out/release_v1.1_text.md`. Not published: that waits for the user's word.
