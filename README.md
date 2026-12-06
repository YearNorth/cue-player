# CuePlayer for OBS Studio

[Italiano](README.it.md)

CuePlayer by YearNorth: a cue list of audio and video clips inside OBS Studio, put on air with TAKE.

> **Prototype, not released.** One Player, no packages yet. Things change without notice.

- A **Rundown** of cues: drop files from the Finder or Explorer, reorder by dragging, click a cue to make it ready.
- Per cue, non-destructive: In and Out points, audio fade in and out, gain, and what happens at the end (Stop, Hold, Loop, Next).
- The YearNorth TAKE row: transition (Follow Program or one of OBS's, FlyingLayers included), **TAKE**, play/pause, **Clear**, plus Stop.
- The **CuePlayer** source (Sources → + → CuePlayer) shows the Player in any scene and has its own channel in the audio mixer.

Requires OBS Studio 33.0.1 on macOS (Apple Silicon) or Windows (x64, ARM64).

## Build from source

Same method as the other YearNorth plugins, from a Mac with the Command Line Tools and OBS 33.0.1 in `/Applications/OBS.app`:

```sh
python3 scripts/bootstrap-macos.py
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
cmake --build build-mac --parallel 6
ctest --test-dir build-mac
```

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). YearNorth is not affiliated with OBS Studio. OBS and its marks belong to their respective owners.
