# CuePlayer · compatibilità / compatibility

Versione / version 0.1.1 · 15 dicembre 2026

OBS di riferimento / reference OBS: **33.0.1** (compilato contro questa versione / built against this version).

Livelli di prova / test levels: **provato su hardware** (macchina vera, prodotto usato in OBS) · **provato in emulazione** (macchina virtuale o emulazione) · **verifica statica** (pacchetto controllato senza avviarlo) · **non provato**. / **tried on hardware** (real machine, product used in OBS) · **tried in emulation** (virtual machine or emulation) · **static check** (package checked without running it) · **not tried**.

## Sistemi / Systems

| Sistema / System | Pacchetto / Package | Prova / Tested | Note / Notes |
| --- | --- | --- | --- |
| macOS 13+ Apple Silicon, OBS 33.0.1 arm64 | `CuePlayer-0.1.1-macOS-arm64.zip` | **provato su hardware** / **tried on hardware** | Provato in OBS sul Mac di sviluppo (macOS 26.4, Apple M5): video, audio e immagini, TAKE e Clear con Dissolvenza, crossfade dell'audio tra due cue, pausa, fine del cue, Scaletta, file mancanti e Ricollega file; le correzioni della 0.1.1 (cue pronto in pausa, TAKE dopo Clear, Loop con Out, collezione nuova) provate il 15 dicembre 2026. / Tried in OBS on the development Mac (macOS 26.4, Apple M5): videos, sounds and pictures, TAKE and Clear with Fade, the audio crossfade between two cues, pause, end actions, Rundown, missing files and Relink file; the 0.1.1 fixes (ready cue paused, TAKE after Clear, Loop with an Out, new collection) tried on 15 December 2026. |
| Windows 10/11 x64, OBS 33.0.1 x64 | `CuePlayer-0.1.1-Windows-x64.zip` | **verifica statica** / **static check** | Non ancora provato su un PC. DLL verificata con `check-windows-dll.sh`: architettura, entry point, versione, funzioni importate presenti nelle DLL di OBS 33.0.1; Media Foundation si carica solo quando serve, così il plugin si carica anche sulle edizioni N di Windows. / Not tried on a PC yet. DLL checked with `check-windows-dll.sh`: architecture, entry point, version, imported functions present in OBS 33.0.1's DLLs; Media Foundation is loaded only when needed, so the plugin loads on Windows N editions too. |
| Windows ARM, OBS 33.0.1 ARM64 nativo / native | `CuePlayer-0.1.1-Windows-arm64.zip` | **verifica statica** / **static check** | Come x64. / As x64. |
| Mac Intel, Linux | — | — | Nessun pacchetto. / No package. |

## Funzioni provate a parte / Features tried separately

| Funzione / Feature | macOS | Windows x64 | Windows ARM64 |
| --- | --- | --- | --- |
| Comandi da remoto / Remote commands (obs-websocket 5.7.6) | **provato su hardware** / **tried on hardware**: con RemoteControl 0.2.0 in Companion 5.1.3 (`action-test.mjs`, tutte le azioni e i feedback `cp_`; tasti pronti, tempo che manca e durata uguali al pannello), 7 dicembre 2026; `scripts/remote-test.mjs` non ancora eseguito / with RemoteControl 0.2.0 in Companion 5.1.3 (`action-test.mjs`, every `cp_` action and feedback; ready buttons, time left and length matching the dock), 7 December 2026; `scripts/remote-test.mjs` not run yet | **non provato** / **not tried** | **non provato** / **not tried** |
| Cue nei preset di EasyMatrix / Cues in EasyMatrix presets (EasyMatrix 2.4.0) | **provato su hardware** / **tried on hardware**: richiamo in Preview, TAKE, Diretta, cue con file mancante, 7 dicembre 2026 / recall in Preview, TAKE, Direct, a cue with its file missing, 7 December 2026 | **non provato** / **not tried** | **non provato** / **not tried** |
| FlyingLayers come transizione del TAKE / FlyingLayers as the TAKE transition | **non provato** / **not tried** | **non provato** / **not tried** | **non provato** / **not tried** |

## Limiti / Limits

- Il target macOS 13 non è un collaudo di ogni versione dalla 13 in poi. / The macOS 13 target is not a test of every version from 13 on.
- Con un OBS diverso da quello di riferimento il plugin può non caricarsi: ABI e versione di Qt possono cambiare. / With an OBS other than the reference one the plugin may not load: ABI and Qt version can change.
- I file si leggono con la Sorgente multimediale di OBS (FFmpeg): i formati sono quelli che OBS apre. / Files are read by OBS's Media Source (FFmpeg): the formats are the ones OBS opens.
- Firma: Mac ad hoc, non notarizzato; Windows senza Authenticode. / Signature: Mac ad hoc, not notarized; Windows without Authenticode.

## Test automatici / Automated tests

`ctest --test-dir build-release-mac`: Scaletta (nuovi cue, numeri, ordine, lettura e salvataggio, cue pronto dopo un riavvio, fine del cue, immagini) e stato per gli altri plugin e i comandi da remoto. / Rundown (new cues, numbers, order, reading and saving, ready cue after a restart, end actions, pictures) and the state for the other plugins and remote commands.

`node scripts/remote-test.mjs` (con OBS aperto / with OBS open): ogni richiesta del vendor `CuePlayer`, gli errori e l'evento. / every request of the `CuePlayer` vendor, the errors and the event.

Un problema su un sistema non provato? Scrivi a info@yearnorth.com con il log di OBS. / A problem on a system not tried? Write to info@yearnorth.com with the OBS log.
