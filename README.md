<p align="center"><img src="docs/icon.jpg" alt="HouseNX icon" width="96"></p>

# HouseNX

A native Nintendo Switch homebrew launcher for your own games. Browse a local library, open a game in one press, and set controller profiles for compatible ports.

[**Download the launcher**](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Launcher.zip) · [**Recompile your own game**](docs/PROMPT-RECOMP.md) · [Releases](https://github.com/Ibnuard/housenx/releases)

**The public build starts with an empty library.** It works offline and has no preset game server or login. No games, game assets, catalog, or recompiler are included. HouseNX launches native Switch `.nro` files. Converting a PC game is a separate project and depends on the game.

## Install

1. Extract [HouseNX-Launcher.zip](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Launcher.zip) at the root of your SD card. Check that `/switch/HouseNX/HouseNX.nro` exists.
2. Start HouseNX from a homebrew menu that supports chainloading via `envSetNextLoad`.
3. Add your own library using the steps below. To update HouseNX later, replace just `HouseNX.nro`. Keep your catalog, profiles and saves.

## Add your own games

**Starting from a PC game?** The [copyable porting prompt in English and Indonesian](docs/PROMPT-RECOMP.md) walks an agent through feasibility, native compilation, controls and testing. Only use software and assets you have the right to port.

**Already have a Switch build?** Use Python 3 from the root of a local checkout. Create an ignored `library/` directory, put your self-contained `mygame.nro` there, and save the following as `library/games.json`.

```json
[
  { "id": "mygame", "nro": "mygame.nro" }
]
```

```sh
python3 tools/pack.py --library library/games.json
```

Extract **`dist/HouseNX-Library.zip`** at the SD card root alongside the launcher. The packer writes `/switch/HouseNX/catalog.json` and `/switch/mygame/mygame.nro`. Open HouseNX or press **X** on the Games tab to reload. HouseNX uses the catalog to find games. Copying a standalone NRO to the SD card will not register it.

- Keep all titles in one manifest. Each pack creates a complete replacement catalog for 1–100 games. Back up the previous library before replacing it.
- Paths are relative to the manifest. Use a unique, stable ID of 1–40 lowercase letters, digits, underscores or hyphens. The ID `housenx` is reserved.
- Each NRO must be at most 512 MiB. The packer reads its English NACP title (1–60 printable ASCII characters) and version (for example `1.0.0`, at most 15 characters and 5 digits per component).
- Optionally add `"art": "mygame.png"` to an entry for a PNG of up to 512 × 512 pixels and 6 MiB. Optional printable ASCII fields include `year` (4 characters), `genre` (28) and `description` (240).
- **Keep the library ZIP private.** It contains the game binaries you supply. Do not include games, converted code, art, personal config or library archives in commits, issues or releases.

## Controls

| Input | Action |
| --- | --- |
| L / R | Switch between Games, Library and Settings |
| D-pad or stick | Move focus |
| A | Launch or confirm |
| Y | Show game details in Games or Library |
| X | Reload the local catalog in Games or Library |
| + and − together | Toggle the launcher FPS counter while browsing |
| B | Go back one level, or exit from Games |

In **Settings → Button mapping**, start with **Global**. Choose **Add Game** or press **X** to give a library title its own profile. Press **A** to assign a button or stick. **B** backs out through assignments and profiles before leaving Settings.

![HouseNX button mapping with Global and Add Game](docs/mapping.png)

Profiles apply to games that implement the [HouseNX input format](src/controls.hpp). The launcher does not intercept another application's input. See the [integration example](docs/PROMPT-RECOMP.md#controller-integration).

## Build the public launcher

Install Python 3 and devkitPro with devkitA64, libnx, Switch tools, Switch curl and zlib. Set `DEVKITPRO` to its installation directory. Run these commands from the repository root. On Windows, use `python` if needed.

```sh
python3 tools/build.py nx --public
python3 tools/verify_release.py
```

The three public files are in `dist/public/`. The `--public` build ignores local server settings and libraries. To reproduce the CI build on Linux with Docker, run `bash tools/ci-build.sh "$(cat VERSION)"`.

## Releases

[Verify launcher](.github/workflows/check.yml) builds and checks pull requests into `main`. Every merged pull request into `main` starts [Release launcher](.github/workflows/release.yml). The workflow builds the merged commit, checks its contents, and publishes a tag and three files.

| File | Purpose |
| --- | --- |
| `HouseNX-Launcher.zip` | SD card installation, containing only the launcher NRO |
| `HouseNX.nro` | Standalone launcher update |
| `SHA256SUMS` | SHA-256 checksums of both downloads |

The first release uses [VERSION](VERSION). Subsequent merges increment the patch number automatically. Raise `VERSION` above the latest tag to start a new minor or major version. A rerun reuses the tag on that commit. Direct pushes and unmerged pull requests do not publish releases.

Third-party notices are in [Notices.txt](assets/Notices.txt), [OFL.txt](assets/OFL.txt) and [vendor/](vendor/).
