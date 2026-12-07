# CuePlayer per OBS Studio

[English](README.md)

Una Scaletta di cue dentro OBS Studio: il video di apertura, il jingle, la musica d'ingresso, il contributo del relatore, il logo di chiusura, mandati in onda con **TAKE** e le transizioni di OBS. Senza un computer di playback separato.

<img src="docs/images/cueplayer-panel.png" alt="Il pannello di CuePlayer in OBS: una Scaletta di sei cue, il contributo del relatore in onda con il pallino rosso e il tempo che manca, il jingle pronto con il pallino arancione, e la riga del TAKE" width="408">

- **Scaletta**: video, audio e immagini come cue. Trascina i file nel pannello, riordina trascinando, clicca un cue per renderlo pronto; **<** e **>** spostano il pronto.
- **Per ogni cue, senza toccare il file**: In e Out, fade in e fade out dell'audio, gain e fine del cue: Stop, Hold, Loop o Next. Un'immagine resta fino al TAKE successivo, o per il tempo che le dai.
- **TAKE e Clear**: TAKE manda in onda il cue pronto e rende pronto il successivo; scegliere un altro cue non cambia mai ciò che è in onda. Il cue pronto è già caricato, fermo sul suo In. La transizione del TAKE è quella del Program (Follow Program) o una di OBS solo per CuePlayer, [FlyingLayers](https://github.com/YearNorth/flying-layers) compresa; la durata è quella di OBS.
- **Audio nel mixer di OBS**: la sorgente **CuePlayer** ha il suo canale, con volume, monitoraggio e filtri. Tra due cue l'audio fa il crossfade con la stessa curva che OBS usa per quella transizione.
- **File mancanti** nella finestra di OBS **Strumenti → File mancanti**, o ricollegati dal pannello.
- **Hotkey di OBS** per TAKE, Clear, Stop, play/pausa, cue successivo e precedente.
- **Comandi da remoto** via obs-websocket, che arriva con OBS: Bitfocus Companion o uno script possono rendere pronto un cue, fare TAKE, Clear, pausa, e leggere che cosa è in onda con il suo tempo ([richieste ed evento](docs/INTEGRATION.md#remote-control-obs-websocket)). Chi ha la password di obs-websocket può mandare in onda i cue.
- Funziona da solo; con [EasyMatrix](https://github.com/YearNorth/easy-matrix) 2.4.0 o successivo un preset può mandare in onda un cue con il suo TAKE ([interfaccia](docs/INTEGRATION.md)).

Richiede OBS Studio 33.0.1 su macOS (Apple Silicon) o Windows (x64, oppure ARM64 con OBS ARM64 nativo).

CuePlayer è **gratuito e open source** (GPL-2.0-or-later), senza account né attivazione. Se ti è utile puoi sostenerne lo sviluppo con un pagamento facoltativo su [yearnorth.com](https://yearnorth.com/it/cue-player#get-plugin) o con [Buy Me a Coffee](https://buymeacoffee.com/yearnorth): nel plugin non cambia niente.

## Download

Scarica l'ultima versione dalle [Release](https://github.com/YearNorth/cue-player/releases/latest):

| Sistema | File |
| --- | --- |
| macOS, Apple Silicon | `CuePlayer-<versione>-macOS-arm64.zip` |
| Windows x64 (anche Windows ARM con OBS x64) | `CuePlayer-<versione>-Windows-x64.zip` |
| Windows ARM con OBS ARM64 nativo | `CuePlayer-<versione>-Windows-arm64.zip` |

`SHA256SUMS.txt` contiene i checksum dei download; non è una firma digitale. Non c'è un pacchetto per Mac Intel né per Linux. Cosa è stato provato e su quale sistema: [COMPATIBILITY.md](docs/COMPATIBILITY.md).

## Installazione

**macOS.** Chiudi OBS e copia `cue-player.plugin` in `~/Library/Application Support/obs-studio/plugins/`. Il pacchetto ha una firma ad hoc e non è notarizzato: se macOS lo blocca, apri **Impostazioni di Sistema → Privacy e sicurezza** e scegli **Apri comunque**, oppure esegui `xattr -cr` su `cue-player.plugin`.

**Windows.** Chiudi OBS e copia la cartella `cue-player` in `C:\ProgramData\obs-studio\plugins\`, in modo che esista `C:\ProgramData\obs-studio\plugins\cue-player\bin\64bit\cue-player.dll`. Per OBS portable usa la cartella `plugins` nella sua radice. La DLL non ha firma Authenticode.

Riavvia OBS e apri **Pannelli → CuePlayer**.

## Uso

1. Aggiungi la sorgente **CuePlayer** (Fonti → + → CuePlayer) nelle scene dove servono i cue. È grande quanto la tela e trasparente quando niente è in onda. Si sente quando è in una scena in Program.
2. Trascina nel pannello file video, audio o immagini: ognuno diventa un cue.
3. Clicca un cue: è pronto (pallino arancione). Premi **TAKE**: va in onda (pallino rosso). **Clear** lo toglie dall'onda.
4. Imposta In, Out, fade, gain e fine del cue nella **Scaletta** (icona dell'elenco) o con il clic destro → **Modifica…**.

<img src="docs/images/cueplayer-rundown.png" alt="La Scaletta di CuePlayer: un cue per riga con numero, nome, file, In, Out, fade dell'audio, gain e fine del cue; il cue in onda in rosso, il pronto in arancione" width="800">

<img src="docs/images/cueplayer-edit.png" alt="La finestra Modifica cue: numero, nome, file, In, Out, fade in e fade out dell'audio, gain e fine del cue" width="340">

La guida completa è in [italiano](docs/GUIDA_IT.md) e in [inglese](docs/GUIDE_EN.md).

| Pannello | Cosa fa |
| --- | --- |
| <, > (in alto a sinistra) | Il pronto passa al cue precedente o successivo |
| ↺ (in alto a sinistra) | Il cue in onda riparte dal suo In |
| i, Scaletta (in alto a destra) | Informazioni; i cue in una tabella |
| Elenco dei cue | Pallino rosso in onda, arancione pronto; a destra la fine del cue e, in onda, play o pausa e il tempo che manca. Trascina per riordinare, trascina dei file per aggiungerli, doppio clic per la sua riga nella Scaletta, clic destro per modificare, ricollegare, duplicare o eliminare |
| Transizione | La transizione del TAKE: Follow Program o una di OBS |
| **TAKE** | Manda in onda il cue pronto (⌘/Ctrl+Invio); una barra sottile segue la transizione |
| Play / Pausa (accanto al TAKE) | Mette in pausa o riprende il cue in onda |
| Clear | Toglie dall'onda il cue con la transizione |

## Compilazione

I pacchetti delle release sono compilati e controllati dal maintainer e pubblicati nelle [Release](https://github.com/YearNorth/cue-player/releases) con i checksum. Il repository non ha build automatiche.

Si compila tutto da un Mac con i Command Line Tools (senza Xcode): macOS con l'OBS 33.0.1 installato in `/Applications/OBS.app`, Windows con una build incrociata (clang-cl, lld e gli SDK Microsoft scaricati da xwin). Gli hash delle dipendenze sono fissati negli script. I comandi sono nel [README inglese](README.md#build-from-source).

## Licenza

GPL-2.0-or-later, vedi [LICENSE](LICENSE) e [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). CuePlayer è un prodotto di YearNorth, progetto indipendente non affiliato a OBS Studio. OBS e i relativi marchi appartengono ai rispettivi titolari.
