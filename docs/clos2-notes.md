# clos2-nx: notes on Castlevania: Lords of Shadow 2 (Xbox 360)

What this port found and decided about the game. Addresses are guest addresses of the executable **with its title update**.
Progress by time is in clos2-progress.md, the not-exact switches in clos2-near-exact.md.

## 1. The game and its files (2026-12-24)

- Title ID **4B4E084D** (Konami), media ID 2996007C, disc 0.0.0.4, title update **0.0.1.4**. `Game.exe`, base 0x82000000,
  image 0xEB0000 bytes. MercuryEngine 3 (MercurySteam). The brief's 434307DF is Devil May Cry 4's title ID.
- The brief's `000D0000` package holds one ISO, extracted to `E:/Lords of Shadows 2/game` (tools/extract_iso.py). The title update's
  `default.xexp` lies beside `default.xex` there, and the build is made on the updated code. Every address of the disc's code is
  different, so nothing found on the disc image may be reused.
- One downloadable content package (`dlc/38092AB4...`: Revelations and the outfits), extracted.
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
  The game has no anti-aliasing of its own; SMAA is on because the base has it on.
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
