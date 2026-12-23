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
