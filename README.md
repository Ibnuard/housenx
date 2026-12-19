<p align="center"><img src="docs/icon.jpg" alt="HouseNX icon" width="96"></p>

# HouseNX

A native Nintendo Switch homebrew launcher for **GameHouse games you recompile yourself**. Browse your GameHouse library, launch a port, and set up global or per-game controls.

[**Download the launcher**](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Launcher.zip) · [**Recompile your GameHouse game**](docs/PROMPT-RECOMP.md) · [Releases](https://github.com/Ibnuard/housenx/releases)

**The public build starts with an empty library.** It works offline and has no preset game server or login. No games, game assets, catalog, or recompiler are included. HouseNX launches native Switch `.nro` files. Each GameHouse PC title needs its own compatible port. HouseNX is an independent homebrew project unaffiliated with GameHouse.

## Install

1. Extract [HouseNX-Launcher.zip](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Launcher.zip) at the root of your SD card. Check that `/switch/HouseNX/HouseNX.nro` exists.
2. Start HouseNX from a homebrew menu that supports `envSetNextLoad`, or install the optional [HouseNX-Forwarder.nsp](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Forwarder.nsp) on a setup that supports homebrew NSPs.
3. Add your own library using the steps below. To update HouseNX later, replace just `HouseNX.nro`. Keep your catalog, profiles and saves.

### HOME menu shortcut

The forwarder opens `/switch/HouseNX/HouseNX.nro` on the SD card. Install the NRO first and keep that exact path. The shortcut contains the loader and HouseNX icon only. You can update the launcher by replacing the NRO without reinstalling the shortcut. Its HOME menu version reflects the forwarder build you installed.

The stable title ID is `054635818CF73000`. If another title already uses that ID, keep using the homebrew menu. See the [forwarder build notes](docs/FORWARDER.md) for sources, build steps and verification.

## Add your own games

**Starting from a GameHouse PC installation?** The [copyable porting prompt in English and Indonesian](docs/PROMPT-RECOMP.md) walks an agent through feasibility, native compilation, controls and testing. Only use software and assets you have the right to port.

**Already have a compatible NRO?** Copy it to `/switch/HouseNX/games/mygame/mygame.nro` or drop `mygame.nro` directly into `/switch/HouseNX/games/`. Replace `mygame` with the port’s ID. Open HouseNX or press **X** on Games. The launcher reads the title and version from the NRO. No catalog is required for manual installs. If both layouts exist, the copy in the game’s own folder wins.

**Upgrading from the old layout?** Back up your SD card first. For a matching title in the local catalog, HouseNX moves `/switch/<id>/<id>.nro` into `HouseNX/games/<id>/` if the destination is unused. Original saves and settings stay where older ports expect them. Updated ports should import their own legacy files on first run. Keep your backups until you have confirmed your progress in the new build.

**Removing a game?** Delete just its NRO, then reopen HouseNX or press **X**. Keep the save files in the game folder. The offline launcher hides removed titles even when their catalog entries remain. A build configured with a server offers **Download** again for titles in its catalog. Auto-update skips uninstalled games. Copying a manual NRO back restores its listing.

### Optional library ZIP with artwork

Use Python 3 from the root of a local checkout. Create an ignored `library/` directory, put your self-contained `mygame.nro` there, and save the following as `library/games.json`.

```json
[
  { "id": "mygame", "nro": "mygame.nro" }
]
```

```sh
python3 tools/pack.py --library library/games.json
```

Extract **`dist/HouseNX-Library.zip`** at the SD card root alongside the launcher. The packer writes `/switch/HouseNX/catalog.json` and `/switch/HouseNX/games/mygame/mygame.nro`. Open HouseNX or press **X** on the Games tab to reload. The catalog adds artwork and metadata to matching IDs. Additional manual installs remain visible.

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

### Pause inside a GameHouse port

Press **+ and − together** in a port with the [pause menu integration](docs/PROMPT-RECOMP.md#in-game-pause-menu). In updated ports, releasing **+** alone also pauses the game if the buttons arrive on separate frames. Choose **Resume** with A or press B to continue. **Back to Launcher** uses the game’s normal exit path and returns to `/switch/HouseNX/HouseNX.nro`. If the launcher cannot be loaded, the menu stays open so you can resume.

The game runs in its own process. Older ports need to be rebuilt with this feature. Updating HouseNX alone cannot add a pause menu to a running game.

## Build the public launcher

Install Python 3 and devkitPro with devkitA64, libnx, Switch tools, Switch curl and zlib. Set `DEVKITPRO` to its installation directory. Run these commands from the repository root. On Windows, use `python` if needed.

```sh
python3 tools/build.py nx --public
python3 tools/verify_release.py
```

The NRO, ZIP and checksum file are in `dist/public/`. The `--public` build ignores local server settings and libraries. To reproduce the CI build on Linux with Docker, run `bash tools/ci-build.sh "$(cat VERSION)"`.

## Releases

[Verify launcher](.github/workflows/check.yml) builds and checks pull requests into `main`. Every merged pull request into `main` starts [Release launcher](.github/workflows/release.yml). The workflow builds the merged commit, checks its contents, and publishes a tag and a **HouseNX vX.Y.Z** release marked **Latest** with four files.

| File | Purpose |
| --- | --- |
| `HouseNX-Launcher.zip` | SD card installation, containing only the launcher NRO |
| `HouseNX.nro` | Standalone launcher update |
| `HouseNX-Forwarder.nsp` | Optional HOME menu shortcut for the launcher on SD |
| `SHA256SUMS` | SHA-256 checksums of all three downloads |

The first release uses [VERSION](VERSION). Subsequent merges increment the patch number automatically. Raise `VERSION` above the latest tag to start a new minor or major version. A rerun reuses the tag on that commit. Direct pushes and unmerged pull requests do not publish releases.

Third-party notices are in [Notices.txt](assets/Notices.txt), [OFL.txt](assets/OFL.txt) and [vendor/](vendor/).
