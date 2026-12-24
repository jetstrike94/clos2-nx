clos2-nx: Castlevania: Lords of Shadow 2 (Xbox 360, title 4B4E084D, title update 0.0.1.4) on the Nintendo Switch
================================================================================================================

A ReXGlue static recompilation, built from the renut-nx ultimate base: its SDK fork, its post-codegen CPU passes and Renut's
Direct3D-level renderer on plume's deko3d back end. Your own game files are needed: the package holds the recompiled
program and its translated shaders, not the game's data. It is for your own console, not for distribution.

Credits: Renut's renderer (its author permits reuse in these ports), the renut-nx ultimate base and the ports whose fixes
it carries (docs/ultimate-fixes.md), renut-nx, sa2-nx, NetherSX2_nx, battd_nx and the bejeweled3-nx / zuma ports; da2-nx
and shadow-nx, whose tools and fixes this port started from. GPL-3.0 where the sources are.

SD card layout
--------------
sdmc:/switch/clos2-nx/clos2-nx.nro  the program
sdmc:/switch/clos2-nx/clos2.toml    your settings, the only toml the NRO reads
sdmc:/switch/clos2-nx/game_root/    the disc's files: default.xex, Data00.packed, Data01.packed, Music.packed,
                                    English.packed, Video/ (the ISO itself is not read), and default.xexp of the title
                                    update next to default.xex
sdmc:/switch/clos2-nx/dlc/          optional: the DLC packages (Xbox 360 content files), read in place
sdmc:/switch/clos2-nx/deko3d_shaders.bin, pipeline_list.bin
                                    the prebuilt shaders (66 MB): with them the first visit to a scene does not stop to
                                    compile. The program adds to both; without them it makes them itself, with stutters

The program was made from the updated executable: without default.xexp it does not match the game's code.

The tomls
---------
The settings are compiled into the NRO; clos2.toml holds only what differs. A toml under any other name does nothing: to
use one of these, copy it over clos2.toml. Delete clos2.toml and the next start writes the short default one.

renut.toml                    the shipped settings with the log on, for a test
renut_play.toml               exactly what ships, no diagnostics
renut_ab.toml                 renut.toml with the in-run A/B, 30 s halves; target 1 is the do-nothing control
configs/renut_profile.toml    renut.toml with the console profile on

What to test on the console
---------------------------
First console runs, 2026-12-24 (handheld): title, opening scene and the throne room's first fights, no fault, 25 to 30 fps there.
Since then: the GPU's copies between surfaces left out (measured on the console in one frozen scene: 31.8 to 28.1 ms of GPU time a frame,
31 to 35.5 fps), and projected lights end where the game ends them (before, one could stop at a straight vertical line on the screen). Both
seen on the console on 2026-12-24: 36 fps in the frozen scene, 30 to 33 fps in the throne room's fight, no fault.
Then the DLC: both costumes, and Revelations up to the first bat cloud, 28 to 37 fps, no fault.
Not seen on a console yet: anything after those fights, the rest of Revelations, the TV. In this order:

1. Start it with configs/renut.toml copied as clos2.toml. The title comes after about 40 s on a PC; the first start on a console may
   take longer. Then: START, choose a save, Dracula difficulty, and the opening scene leads to the throne room.
2. The throne room's fight, two minutes. Its light shafts should be faint and grainy. A strong, smooth fan of light around the
   door is Ryujinx's fault and must not show on the console; if it does, take a screenshot.
3. The DLC, if you put its packages in dlc/ (all four work together, as they are, not unpacked): pause menu, down to "Additional
   Content": "Armored Dracula" (the costume) and "Revelations". Alucard's snowy courtyard is the second scene all measurements were
   made in. The Dark Dracula costume is under Configuration, Game Options, "Skin". The Relic Rune Pack shows in the relics menu
   after the first relic you find.
4. Bring back the whole logs folder. Lines that count: "[renut] 10.0 s: ... fps".

Two comparisons worth a session each, the same NRO and the same place, in turns A B B A:
  the memory helper     renut.toml against configs/renut_no_trail.toml (Dragon Age II gained nothing from it on the console)
  a profile             configs/renut_profile.toml, two minutes in the throne room: it says which functions to write by hand next

Edges are smoothed with SMAA (decided 2026-12-24; the game itself has no anti-aliasing). It costs 1.44 ms of GPU time a frame.
The in-game menu's "Handheld anti-aliasing" and "Docked anti-aliasing" rows switch it off or to FXAA.
The copies are left out by renut_surface_trim_width, _height and _save (on in the program); renut_surface_trim_width = "" and
renut_surface_trim_height = "" in clos2.toml bring them back.
