# CuePlayer for OBS Studio

[Italiano](README.it.md)

A Rundown of cues inside OBS Studio: the opening video, the jingle, the walk-in music, the speaker's video, the closing logo, put on air with **TAKE** and OBS's transitions. No separate playback computer.

<img src="docs/images/cueplayer-panel.png" alt="The CuePlayer dock in OBS: a Rundown of six cues, the speaker's video on air with a red dot and the time left, the jingle ready with an orange dot, and the TAKE row" width="408">

- **Rundown**: videos, sounds and pictures as cues. Drop files on the dock, reorder by dragging, click a cue to make it ready; **<** and **>** move the ready cue.
- **For each cue, without touching the file**: In and Out, audio fade in and fade out, gain, and its end action: Stop, Hold, Loop or Next. A picture stays until the next TAKE, or for the time you give it.
- **TAKE and Clear**: TAKE puts the ready cue on air and makes the next one ready; choosing another cue never changes what is on air. The ready cue is already loaded, paused on its In. The TAKE's transition is the Program's (Follow Program) or one of OBS's for CuePlayer only, [FlyingLayers](https://github.com/YearNorth/flying-layers) included; the duration is OBS's.
- **Sound through OBS's mixer**: the **CuePlayer** source has its own channel, with volume, monitoring and filters. Between two cues the sound crossfades with the same curve OBS uses for that transition.
- **Missing files** show in OBS's own **Tools → Missing Files** window, or are relinked from the dock.
- **OBS hotkeys** for TAKE, Clear, Stop, play/pause, next and previous cue.
- **Remote control** through obs-websocket, which comes with OBS: Bitfocus Companion or a script can make cues ready, TAKE, Clear, pause, and read what is on air with its time ([requests and event](docs/INTEGRATION.md#remote-control-obs-websocket)). Whoever has the obs-websocket password can put cues on air.
- Works on its own; with [EasyMatrix](https://github.com/YearNorth/easy-matrix) 2.4.0 or later a preset can put a cue on air with its TAKE ([interface](docs/INTEGRATION.md)).

Requires OBS Studio 33.0.1 on macOS (Apple Silicon) or Windows (x64, or ARM64 with native ARM64 OBS).

CuePlayer is **free and open source** (GPL-2.0-or-later), with no account or activation. If it is useful to you, you can support its development with an optional payment on [yearnorth.com](https://yearnorth.com/en/cue-player#get-plugin) or on [Buy Me a Coffee](https://buymeacoffee.com/yearnorth): nothing changes in the plugin.

## Download

Get the latest version from [Releases](https://github.com/YearNorth/cue-player/releases/latest):

| System | File |
| --- | --- |
| macOS, Apple Silicon | `CuePlayer-<version>-macOS-arm64.zip` |
| Windows x64 (also Windows on ARM with OBS x64) | `CuePlayer-<version>-Windows-x64.zip` |
| Windows on ARM with native ARM64 OBS | `CuePlayer-<version>-Windows-arm64.zip` |

`SHA256SUMS.txt` lists the checksums of the downloads; it is not a digital signature. There is no package for Intel Macs or Linux. What has been tried on which system: [COMPATIBILITY.md](docs/COMPATIBILITY.md).

## Install

**macOS.** Close OBS, then copy `cue-player.plugin` into `~/Library/Application Support/obs-studio/plugins/`. The package has an ad hoc signature and is not notarized: if macOS blocks it, open **System Settings → Privacy & Security** and choose **Open Anyway**, or run `xattr -cr` on `cue-player.plugin`.

**Windows.** Close OBS, then copy the `cue-player` folder into `C:\ProgramData\obs-studio\plugins\`, so that `C:\ProgramData\obs-studio\plugins\cue-player\bin\64bit\cue-player.dll` exists. For portable OBS use the `plugins` folder in its root. The DLL has no Authenticode signature.

Restart OBS and open **Docks → CuePlayer**.

## Usage

1. Add the **CuePlayer** source (Sources → + → CuePlayer) to the scenes where the cues belong. It is as large as the canvas and transparent while nothing is on air. It is heard when it is in a scene in Program.
2. Drop video, sound or picture files on the dock: each one becomes a cue.
3. Click a cue: it is ready (orange dot). Press **TAKE**: it goes on air (red dot). **Clear** takes it off air.
4. Set In, Out, fades, gain and end action in the **Rundown** (list icon) or with right click → **Edit…**.

<img src="docs/images/cueplayer-rundown.png" alt="The CuePlayer Rundown: one cue per row with number, name, file, In, Out, audio fades, gain and end action; the cue on air in red, the ready one in orange" width="800">

<img src="docs/images/cueplayer-edit.png" alt="The Edit cue window: number, name, file, In, Out, audio fade in and fade out, gain and end action" width="340">

The full guide is in [English](docs/GUIDE_EN.md) and [Italian](docs/GUIDA_IT.md).

| Dock | What it does |
| --- | --- |
| <, > (top left) | The ready cue moves to the previous or next cue |
| ↺ (top left) | The cue on air starts again from its In |
| i, Rundown (top right) | About; the cues as a table |
| Cue list | Red dot on air, orange dot ready; on the right the end action and, on air, play or pause and the time left. Drag to reorder, drop files to add, double click for its row in the Rundown, right click to edit, relink, duplicate or delete |
| Transition | The TAKE's transition: Follow Program or one of OBS's |
| **TAKE** | Puts the ready cue on air (⌘/Ctrl+Return); a thin bar follows the transition |
| Play / Pause (beside TAKE) | Pauses or plays the cue on air |
| Clear | Takes the cue off air with the transition |

## Build from source

The release packages are built and checked by the maintainer, then published on [Releases](https://github.com/YearNorth/cue-player/releases) with their checksums. The repository has no CI builds.

Everything builds from a Mac with the Command Line Tools (no Xcode): macOS against OBS 33.0.1 installed in `/Applications/OBS.app`, Windows as a cross build with clang-cl, lld and the Microsoft SDKs downloaded by xwin. Dependency hashes are pinned in the scripts.

```sh
python3 scripts/bootstrap-macos.py
cmake -S . -B build-release-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
cmake --build build-release-mac --parallel 6
ctest --test-dir build-release-mac
```

```sh
scripts/bootstrap-windows-cross.sh        # add "arm64" for Windows ARM64
cmake -S . -B build-release-win -DCMAKE_TOOLCHAIN_FILE=cmake/windows-clang-cl.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-release-win --parallel 6
scripts/check-windows-dll.sh build-release-win/cue-player.dll
```

`python3 scripts/package-release.py` builds the packages and `SHA256SUMS.txt` in `release/<version>`.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). CuePlayer is a YearNorth product, an independent project not affiliated with OBS Studio. OBS and related marks belong to their respective owners.
