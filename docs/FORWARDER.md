# HouseNX HOME menu forwarder

[Download the forwarder](https://github.com/Ibnuard/housenx/releases/latest/download/HouseNX-Forwarder.nsp) · [Install HouseNX](../README.md#install)

The forwarder is a small homebrew loader for a Switch setup that supports homebrew NSPs. It uses the HouseNX icon and launches the copy of HouseNX already on your SD card. It does not contain the launcher NRO, a catalog, a server address or games.

| Setting | Value |
| --- | --- |
| Title ID | `054635818CF73000` |
| Launch path and argument | `sdmc:/switch/HouseNX/HouseNX.nro` |
| Release asset | `HouseNX-Forwarder.nsp` |
| Display version | Matches the launcher version at packaging time |

The loader supports switching to a game and back via `envSetNextLoad`. The game must implement its own return action. Keep the NRO at its original location when updating the launcher. If the shortcut stops working, check the SD path and test the NRO from the homebrew menu.

## How a release is built

1. [Verify launcher](../.github/workflows/check.yml) compiles the launcher, loader and host packer without secrets. Pull requests do not package an NSP.
2. [Release launcher](../.github/workflows/release.yml) builds the merged commit on `main`. A manual run from `main` is available for recovery.
3. [The builder](../tools/forwarder.py) compiles the AArch64 loader and creates its metadata with the pinned devkitPro image. It reads the icon, application name and display version from the public launcher. Only the loader, control data, path, argument and license notices enter the packaging directory.
4. The packaging step runs without network access. It uses temporary in-memory storage for the key file and discards packer output. Missing packaging inputs fail the release before publishing.
5. The verifier checks the container bounds, three NCA content hashes, title ID, both target strings, loader, icon and version. A separate publish job verifies `SHA256SUMS` and attaches four files to the release.

## Maintainers

Create a GitHub Actions environment named `housenx-forwarder` in the repository, restricted to the `main` branch. Add the two environment secrets below using your own authorized packaging inputs. Keep the full keyset out of Git, issues, workflow logs and artifacts.

| Environment secret | Value |
| --- | --- |
| `HACBREW_HEADER_KEY` | The 64 hex characters of `header_key` |
| `HACBREW_KEY_AREA_APPLICATION_00` | The 32 hex characters of `key_area_key_application_00` |

To build on Linux, use Docker, Python 3, curl, GNU Make, GCC and the static C runtime. Run the first two commands without secrets. For the last command, provide the two values above as environment variables through your local secret manager. Do not paste them into shell history.

```sh
bash tools/ci-build.sh "$(cat VERSION)"
bash tools/build-hacbrewpack.sh
bash tools/ci-build.sh "$(cat VERSION)" package
```

The release files are written to `dist/public/`. Only the forwarder requires packaging keys.

## Source and notices

HouseNX builds the loader from [Sphaira hbl at 72a94b9](https://github.com/NaGaa95/sphaira/tree/72a94b905816de24817594109fb012a8f7107d8c/hbl). The [vendored source](../vendor/sphaira/hbl/source), [NPDM template](../vendor/sphaira/hbl/hbl.json), build scripts and notices are included in the source archive at each tag. The build sets the application name and title ID without changing the loader source.

See the [Sphaira GPLv3 license](../vendor/sphaira/LICENSE), [nx-hbloader notice](../vendor/sphaira/hbl/nx-hbloader.LICENSE.md) and [libnx notice](../vendor/LICENSE-libnx.txt). The [build script](../tools/build-hacbrewpack.sh) downloads and verifies the source archive of [hacBrewPack at 745b16e](https://github.com/rlaphoenix/hacBrewPack/tree/745b16ecfc9ce055743067d200572204cb2aac6c). The packer is used only during the build.
