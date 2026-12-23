# clos2-nx: progress log (times are IST, 2026-12-24)

- 02:20 Start. Game, title update and DLC extracted outside the repository; the base's files copied; first commit.
- 02:27 Katamari's data taken out; DA2's proven base patches applied (01-14, 16-18).
- 02:32 First successful code generation on the updated executable: 371 files in 22 s.
- 02:36 Device layout moved to XDK 2.0.21256 (184 places).
- 02:41 Hook map applied: 327 hooks by table or hand, plus lock forms, SetSurfaces, queries and the swap count.
- 02:42 Plain text icon, settings files back to the base's defaults, notes started.
- 02:47 Commit 59a2f60: hook map, device layout, settings, notes. Every shader extracted: 871 vertex, 4,947 pixel, all from the game's own Data00.packed (one more variant in the DLC).
- 02:49 PC folder configured; the shader cache (5,818 shaders) and the SDK libraries building beside the code pass. Emulator data folder clos2 made.
- 02:56 Installer page: copy of the template with the three handed-off patches, this game's game.json and shader places (tools/clos2_shader_files.py).
- 03:03 Package text and script, installer page's icon, notices and shader tools (the port's own translator and compiler builds) in place.
- 03:05 Calling convention: no pointer-reached function reads v0 or v32-v63 on entry; the only registers read after an indirect call are the debug trap's r0. Both conventions stay on.
- 03:09 Switch shader package made: 5,818 shaders, all compiled by the console's compiler (uam), 0 failed.
- 03:09 Jump tables: 354 checked, 0 truncated, 0 wrong, 0 missed. Built pointers: 0 unregistered.
- 03:11 Switch build folder configured. The page reads the DLC's own shader from the player's package.
- 03:14 The code pass stopped at step 87 of 117: a compile started beside it held renut_pch.h open. Resumed from that step (tools/code_pass.ps1 -FromStep, which now refuses to start beside a compile).
- 03:14 The port's own sources compile for the PC. Builds use Git for Windows for the build stamp (devkitPro's git re-read all 24,372 files each time).
