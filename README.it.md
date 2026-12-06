# CuePlayer per OBS Studio

[English](README.md)

CuePlayer by YearNorth: una scaletta di clip audio e video dentro OBS Studio, mandate in onda con TAKE.

> **Prototipo, non pubblicato.** Un solo Player, nessun pacchetto. Può cambiare senza preavviso.

- Una **Scaletta** di cue: trascina i file dal Finder o da Esplora risorse, riordina trascinando, clicca un cue per renderlo pronto.
- Per ogni cue, senza toccare il file: In e Out, fade in e fade out dell'audio, gain e cosa fa alla fine (Stop, Hold, Loop, Next).
- La riga del TAKE di YearNorth: transizione (Follow Program o una di OBS, FlyingLayers compreso), **TAKE**, play/pausa, **Clear**, più Stop.
- La fonte **CuePlayer** (Fonti → + → CuePlayer) mostra il Player in qualsiasi scena e ha il suo canale nel mixer audio.

Richiede OBS Studio 33.0.1 su macOS (Apple Silicon) o Windows (x64, ARM64).

## Compilare dai sorgenti

Stesso metodo degli altri plugin di YearNorth, da un Mac con i Command Line Tools e OBS 33.0.1 in `/Applications/OBS.app`:

```sh
python3 scripts/bootstrap-macos.py
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
cmake --build build-mac --parallel 6
ctest --test-dir build-mac
```

## Licenza

GPL-2.0 o successiva, vedi [LICENSE](LICENSE). YearNorth non è affiliato a OBS Studio. OBS e i relativi marchi appartengono ai rispettivi titolari.
