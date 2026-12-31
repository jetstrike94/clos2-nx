# A native deko3d renderer for the Switch: plan (31 December 2026, not started)

The request: no Renut render thread, Direct3D properly replaced by deko3d, then time spent on optimising the result. Not deko3d
code put into the Direct3D code. The only things that may stay of Direct3D: thin entry points that take the Xbox 360's
arguments, and the game's device struct as the place where shader constants are stored.

`renut_direct` (port 1800) is **not** this. It keeps the queue, the renderer's copy of the device and the backend, and only
moves their work to the game's thread. Our run 21 (42.4 fps with the render thread, about 34 without) measured that mode and
says nothing about a renderer written for the purpose.

## What the measurements say

| | Value | Source |
|---|---|---|
| Hall, CPU limited (540 lines): frame / render thread / GPU | 20.6 / 4.9 / 11.2 ms, 742 draws | console run 27, final build |
| The main thread's waits for the renderer there | 0 ms | same |
| Main thread in 35 windows of real play: Direct3D, setters, queue | about 8 % of its time, some 1.2 ms a frame | run 24, 201,597 samples, build without PGO |
| The rest of the main thread | the game's own code | same |
| Real play in handheld, cap 60 | the GPU's time is the frame's time in the windows looked at | run 24 |

What follows from it:

- Without a render thread the main thread loses its Direct3D and queue work (about 8 %, 1.6 ms of the hall's frame) and gets the
  whole of the new renderer. It breaks even at **about 2.2 us a draw, all included**. The two threads together spend about
  6.5 ms on the same draws now, 8.8 us a draw: the new renderer has to be about four times cheaper.
- At the default 30 cap no frame rate is to be won where the 30 holds: the GPU or the cap sets the pace. The gain can show
  where the CPU is the limit (raised clocks, 60 fps, low resolution), in input delay, in battery and in a free core.
- 1.6 ms and 2.2 us are estimates: the share comes from another scene and an older build. Stage 0 measures them.

## Rules against the easy way

1. No verdict on speed before the whole frame is native. A mixed state is slower by its nature and proves nothing, in either
   direction.
2. "Native" is checked, not claimed: in the finished Switch program the linker map has none of `render_thread`, `queued`, the
   draw stream, the device's copies and deltas, and plume. A tool counts them after each stage; the number only falls.
3. No fallback inside the frame. A draw the new renderer cannot do yet is a listed error, not a call of the old path.
4. No deko3d calls in the Direct3D files. The new renderer has its own folder and state; an entry point converts arguments and
   ends.
5. If the finished renderer is slower, the reason is found with a profile and worked on. Going back is the user's decision, with
   the numbers in front of them.
6. The picture is the same. Every scene of the test list is compared with the old renderer's before a stage counts as done.
7. The old renderer stays in its own build until the user has accepted the new one.

## Stages

0. **Baseline.** The main thread's Direct3D time in the hall, the teleport room and a fight, with the final build; reference
   pictures and frame captures of the test list; the list of every Direct3D function the game calls, with counts a frame.
1. **Foundations.** Device, memory, command lists, fences and the swap chain in deko3d alone; the title screen from it.
2. **Resources.** Textures, surfaces, buffers and the untiling, made once and found by direct handles instead of hashes.
3. **States and shaders.** The game's state blocks turned into ready deko3d states when they are set, not looked up at each draw.
   Constants from the device struct straight into the GPU's memory, once.
4. **Every draw, clear and resolve**, recorded by the thread that makes it. Then the map check of rule 2.
5. **What players have now:** 1600x900, automatic resolution, SMAA, CMAA2, FSR, frame generation, brightness, the menu, the
   overlay, docking in play.
6. **Optimising**, with profiles of the native frame: command lists kept from frame to frame, constants and textures bound by
   the pass, work the game does only for Direct3D left out, game work moved to the free core where it is safe.
7. **The decision:** both programs on the Switch, same session, ABBA, docked and handheld, then the user's own play. A new PGO
   recording belongs to it: the present one was made with the render thread.

## What it costs

- The present renderer is 98,500 lines with the effects. The game's own share of it is far smaller, but stage 5 is real work.
- deko3d is on the Switch alone. The PC build keeps the Vulkan renderer, so pictures have to be checked in the emulator and on
  the console, with more console runs than so far.
- Merges from the ultimate base no longer bring renderer fixes to the Switch build by themselves.
- mf2_nx (MasaGratoR) is the model where it was done in full. Its source is not on this PC; getting it needs the user's word.

## From the Brutal Legend port (31 December 2026, its finding, not checked here)

With `renut_direct = true` the base's short ways for draws may never be taken: its state objects (port 1801) and steady draws are refused while any memexport
result is pending, and for draws replayed from recorded command lists while `banjo_renut_resource_objects` is on. In that game the objects were never used at all. With
both out of the way 63 to 78 % of its draws took the short ways, in the emulator. The report line "steady (renut_steady_draw) ... by their state's object" shows
whether a game is hit. **This game is not:** in run 21 (s4, `renut_direct = true`) 46,155 steady draws and 55,604 by their state's object of 267,115 draws in 10 s, 38 %.
So its 34 fps are not explained by that; the mode is still only the partial one. In Ryujinx the objects are drawn only with
`banjo_deko3d_command_stage_any_core = true`.
