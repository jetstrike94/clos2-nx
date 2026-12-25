<h1 align=center>clos2-nx</h1>

<p align=center>Castlevania: Lords of Shadow 2 (Xbox 360) on the Nintendo Switch and on Windows, recompiled with ReXGlue.</p>

A static recompilation of the Xbox 360 game (title 4B4E084D, title update 0.0.1.4) with Renut's Direct3D-level renderer, on deko3d on
the Switch and on Vulkan on the PC. Made from [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base),
whose README is [docs/base-README.md](docs/base-README.md). The Switch is the goal; the PC build is the step before it and the test bench.

> [!IMPORTANT]
> This repository holds no game files and no code generated from the game. You need your own copy of the game (the disc's files and the
> title update 0.0.1.4; the Revelations package is optional).

> [!WARNING]
> State of 2026-12-25: **on a Switch** (handheld) played from the title to the Sciences District, about step 44 of the 276 in the game's own mission list, with both costumes and the start of Revelations. One start in dozens hung black and took the console down; fixed the same day (notes, sections 44 to 46). The PGO + LTO build
> does 35.9 fps at the newest save without a cap (28.4 before); 30 fps is the default cap. Everything after that point, the rest of Revelations and the TV mode are not tested on a Switch. What is still open:
> [docs/clos2-notes.md](docs/clos2-notes.md), section 42.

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
