<h1 align=center>clos2-nx</h1>

<p align=center>Castlevania: Lords of Shadow 2 (Xbox 360) on the Nintendo Switch and on Windows, recompiled with ReXGlue.</p>

A static recompilation of the Xbox 360 game (title 4B4E084D, title update 0.0.1.4) with Renut's Direct3D-level renderer, on deko3d on
the Switch and on Vulkan on the PC. Made from [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base),
whose README is [docs/base-README.md](docs/base-README.md). The Switch is the goal; the PC build is the step before it and the test bench.

> [!IMPORTANT]
> This repository holds no game files and no code generated from the game. You need your own copy of the game (the disc's files and the
> title update 0.0.1.4; the Revelations package is optional).

## Install

**1. Make the package** with the web installer, [clos2-nx-installer](https://jetstrike94.github.io/clos2-nx-installer/). It
runs in your browser and uploads nothing: give it your Xbox 360 disc of the game. It makes the shaders and packs the
game. The package goes to `switch/clos2-nx/` on the SD card (about 5.5 GB); start the game from a forwarder made in Sphaira,
with a 39-bit address space and 4-core mode.

The package holds the game: it is for your own Switch. Do not share it.

## Performance

Measured on a Switch with version 1.1 and SMAA on. No overclock was used.

| Clock | Handheld value |
| --- | --- |
| CPU | 1020 MHz |
| GPU | 460.8 MHz |
| Memory | 1331.2 MHz |

460.8 MHz is one of the Switch's own handheld GPU speeds. The port asks the system for it at the start and when you undock (it is 307.2 MHz otherwise) and
leaves the CPU and memory clocks alone.

| Where | Mode | Frame cap | Average fps | Notes |
| --- | --- | --- | --- | --- |
| Opening fights | Handheld, 720 lines | 30 | **29.9** | Measured with 1.0. Every 10 seconds between 29.1 and 30.0 |
| Sciences District | Handheld, 720 lines | Off | **44.9** | 36.8 in 1.0 |
| Teleport room | Handheld, 720 lines | Off | **41.8** | 30.0 with the 30 cap; its short cutscene dips to 28.6 |
| Sciences District | TV, 1600x900 | 30 | **30.0** | The default settings |
| Teleport room | TV, 1472x828 | 30 | **30.0** | The default settings: the resolution moved down by itself |

- **60 fps is not reached at these clocks.** The option is there for raised clocks: in one handheld test with them, two
  places ran at 60. On the PC build the game runs at the right speed at 30, 60 and without a cap.
- On the TV the port lowers the resolution when the graphics chip is busy, down to 720 lines, to hold 30 fps.
- Only these places have been measured. Heavier ones may fall below 30.

How each figure was measured: [docs/clos2-notes.md](docs/clos2-notes.md), sections 33, 40, 42, 44 and 46.

## Port settings

Hold **L + R + Plus** while playing to open the port's menu. Up and Down choose a row, Left and Right change it, L and R switch between the
tabs (settings, achievements, controls), and Plus closes it. Changes are saved to `sdmc:/switch/clos2-nx/clos2.toml`. If you delete that file, the next
start writes the defaults again. This menu is separate from the game's own options.

### Picture and speed

| Setting | Default | What it does |
| --- | --- | --- |
| Framerate cap | 30 fps | 30 to 60 in steps of 5, or Off. 30 is the steadiest. "Game" means no cap in this game |
| Fixed handheld resolution | 720p | 540p to 720p. Lower is faster and softer; the HUD stays sharp |
| Handheld dynamic resolution | Off | Moves between 540 and 720 lines, lower while the GPU is busy. Replaces the fixed resolution |
| Fixed docked resolution | 900p | 720p to 1080p, for the TV. Used when the docked dynamic resolution is off |
| Docked dynamic resolution | On | Moves between 720 and 900 lines, lower while the GPU is busy |
| Handheld / Docked anti-aliasing | SMAA | Smooths edges. SMAA costs about 1.4 ms of GPU time a frame (31.4 against 32.9 fps in one scene). CMAA2 looks the same in still pictures and costs about as much. FXAA is cheaper and softer. Off is the original look |
| MSAA | Off | The game's own kind of edge smoothing: 2x or 4x, more GPU work |
| Upscaling | Bilinear | How a picture below the screen's resolution is enlarged: Nearest, Bilinear, FSR Full, FSR Lite or MAKO. **Does nothing in handheld at the default 720p** |
| MAKO sharpness | 0.8 | 0.0 to 1.0, only used with MAKO |
| Brightness | 0 | -5 to +3. Changes the midtones; black and white stay as they are |

"720p" counts lines. In handheld mode the game draws 1024x720 and the picture is stretched to the screen's width, as on the Xbox 360. Started in the
dock it draws the full width: 1280x720 up to 1600x900. The width is chosen at the start, so if you dock later, restart the game for the sharpest picture.

### Frame generation (LSFG)

Shows one generated frame between every two real ones. It is off by default, and needs shader files that the web installer makes from your
own copy of Lossless Scaling (`Lossless.dll`).

> [!NOTE]
> It only works with the framerate cap at 40 or more, or Off. **With the default 30 fps cap it does nothing.** On a Switch it showed 60 fps from 30 real
> ones in two places. In an emulator, small text smeared while the camera turned.

| Setting | Default | What it does |
| --- | --- | --- |
| Frame generation (LSFG) | Off | 30 x2, 25 x2 or 20 x2: the real frames are held at 30, 25 or 20 fps, and the screen shows 60, 50 or 40. Dynamic: at most 30 real frames, filled up to 60 |
| LSFG quality | Performance | Quality is cleaner in motion and costs more GPU time |
| LSFG motion detail | Quarter | Half and Full follow small, fast things better and cost more |
| LSFG frame size | 1280x720 | One for handheld, one for TV. Smaller is cheaper; only the generated frames get softer |

### Controls and system

| Setting | Default | What it does |
| --- | --- | --- |
| Language | System | The game's language. System follows the console. Takes effect at the next start |
| Rumble | On | Controller vibration |
| 4-core mode | On | Uses all four CPU cores when started from the Home Menu icon. Leave it on: Off is much slower. Takes effect at the next start |
| Xbox button layout | On | Face buttons by position (the bottom button is A). Player 1's A, B, X and Y are set by letter in the controls tab, which goes first |
| Joy-Con sideways | Off | For single Joy-Cons held sideways |
| Joy-Con sideways stick | On | Turns the stick to match that grip |
| Right stick throttle | Off | Left over from a racing game's port. Leave it off: it takes the camera off the right stick |
| Menu buttons | L + R + Plus | The buttons that open this menu |
| Menu colour, font, background opacity | Green, System, 80 % | The look of this menu |

The controls tabs choose which Switch button presses each Xbox 360 button. A wireless controller used while the Switch is in handheld mode
counts as player 2, so it has its own tab.

## Where things are

| Page | What it is |
| --- | --- |
| [docs/clos2-notes.md](docs/clos2-notes.md) | Everything found about this game: files, hook map, device layout, settings, checks and their numbers |
| [docs/clos2-near-exact.md](docs/clos2-near-exact.md) | What is not exact, counted on this game, and which switches are on |
| [docs/clos2-progress.md](docs/clos2-progress.md) | The work's log, by the clock |
| [docs/building.md](docs/building.md) | Building, code generation, shaders, Switch builds, PGO (the base's) |
| [dist/switch/README.txt](dist/switch/README.txt) | The console package: SD card layout, settings files, what to test |

This game's own tools are `tools/clos2_*.py`; its settings are `app/clos2_switch_defaults.toml` (built into the NRO) and
`app/clos2_switch.toml` (the player's). The web installer is a repository of its own, clos2-nx-installer. `pgo-inplace/` is the profile the current
builds were trained with: counts of which code ran, no game code or data.

Not in the repository, and needed to build it: the game's files, the code and shaders made from them (`app/generated`, `app/shaders`, see
[docs/building.md](docs/building.md)), and for the PC build Microsoft's DirectX Shader Compiler in
`app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin` (its [NOTICE.md](app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/NOTICE.md) names the files). The third-party libraries
are without their tests, documentation and unused modules; the ultimate base has them whole.

## Credits

- **reNut and [masterspike52](https://github.com/masterspike52/reNut)**: the renderer, reused with its author's permission.
- **ChanseyIsTheBest**: the ultimate base and the ports it was made from (renut-nx, katamari-nx, kameo-nx and the others).
- **[Tom Clay](https://github.com/rexglue/rexglue-sdk)**: the ReXGlue SDK, built on the work of the **[Xenia](https://xenia.jp)** team.
- da2-nx and shadow-nx, whose tools and fixes this port started from; sa2-nx, NetherSX2_nx, battd_nx and the bejeweled3-nx / zuma ports.
- Every other port and library the base carries: [docs/base-README.md](docs/base-README.md),
  [docs/ultimate-fixes.md](docs/ultimate-fixes.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

GPL-3.0 where the sources are ([LICENSE](LICENSE)).
