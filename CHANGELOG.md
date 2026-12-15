# Changelog

## 0.1.2 — 15 dicembre 2026 · Correzioni / Fixes

- **Un comando da remoto che risponde `busy` non viene più eseguito dopo.** Se l'interfaccia di OBS restava occupata più di 2 secondi (per esempio mentre carica una collezione di scene), la richiesta rispondeva `busy`, «non è stato fatto niente», ma il comando partiva lo stesso appena OBS si liberava: ripremuto il pulsante in Companion, partiva due volte. Con `Next` o `Previous` si saltavano due cue. Ora un comando che ha risposto `busy` o `not-available` non viene mai eseguito, come dice `docs/INTEGRATION.md`.
- Provato con un programma di prova sul codice stesso (OBS occupato 3 secondi: risposta `busy` e nessun comando eseguito; OBS libero: eseguito una volta); il caso `busy` non è provato in OBS.

---

- **A remote command that answers `busy` is no longer carried out afterwards.** When OBS's interface stayed busy for more than 2 seconds (for example while loading a scene collection), the request answered `busy`, "nothing was done", but the command still ran as soon as OBS was free: pressed again in Companion, it ran twice. With `Next` or `Previous`, two cues were skipped. Now a command that answered `busy` or `not-available` never runs, as `docs/INTEGRATION.md` says.
- Tried with a test program on the code itself (OBS busy for 3 seconds: `busy` and no command run; OBS free: run once); the `busy` case is not tried in OBS.

## 0.1.1 — 15 dicembre 2026 · Correzioni / Fixes

- **Il cue pronto resta fermo sul suo In.** Se OBS stava ancora aprendo il file quando CuePlayer lo metteva in pausa, la pausa si perdeva e il cue pronto scorreva senza farsi vedere: al TAKE partiva a metà, finiva subito o restava fermo sull'ultimo frame. Ora CuePlayer se ne accorge e lo rimette in pausa sul suo In.
- **Dopo Clear o Stop il cue pronto parte subito**: il TAKE usa il cue già caricato invece di aprire di nuovo il file.
- **Loop con un Out**: il cue riparte una sola volta a ogni giro.
- **Una collezione di scene nuova parte vuota**: prima riceveva la Scaletta e le hotkey della collezione aperta prima.
- Modificare il cue pronto quando il suo file manca non lo carica più.
- Provato in OBS 33.0.1 sul Mac; i pacchetti Windows hanno solo la verifica statica, non sono ancora provati su un PC.

---

- **The ready cue stays still on its In.** If OBS was still opening the file when CuePlayer paused it, the pause was lost and the ready cue played on unseen: at TAKE it started halfway, ended at once or stayed on its last frame. CuePlayer now notices and pauses it again on its In.
- **After Clear or Stop the ready cue starts at once**: TAKE uses the cue already loaded instead of opening the file again.
- **Loop with an Out**: the cue starts again once per loop.
- **A new scene collection starts empty**: it used to get the Rundown and hotkeys of the collection open before.
- Editing the ready cue while its file is missing no longer loads it.
- Tried in OBS 33.0.1 on the Mac; the Windows packages have only the static check, they are not tried on a PC yet.

## 0.1.0 — 7 dicembre 2026 · Prima versione / First release

- **Una Scaletta di cue dentro OBS**: video, audio e immagini, aggiunti trascinando i file nel pannello o con **Nuovo elemento…**, riordinati trascinando. Un clic rende pronto un cue (pallino arancione), **TAKE** lo manda in onda (pallino rosso) e il pronto passa al cue successivo. **<** e **>** spostano il pronto senza mandare in onda niente.
- **Per ogni cue, senza toccare il file**: In e Out, fade in e fade out dell'audio, gain e fine del cue (Stop, Hold, Loop, Next). Si modificano nella **Scaletta**, una tabella con un cue per riga, o con **Modifica…**; le modifiche valgono subito, anche per il cue in onda. Un'immagine resta in onda fino al TAKE successivo o al Clear, oppure per il tempo scritto nel suo Out.
- **La riga del TAKE della suite**: transizione del TAKE (Follow Program o una di OBS, FlyingLayers compreso, con la durata di OBS), **TAKE** (anche ⌘/Ctrl+Invio), play/pausa del cue in onda, **Clear**; ↺ fa ripartire il cue in onda dal suo In. TAKE è grigio quando il cue pronto è già in onda.
- **La sorgente CuePlayer** (Fonti → + → CuePlayer) mostra il cue in onda in tutte le scene dove la metti e ha il suo canale nel mixer audio di OBS, con volume, monitoraggio e filtri. Tra due cue l'audio fa il crossfade come fa OBS nelle sue transizioni, con la stessa curva.
- **File mancanti con la finestra di OBS**: i file che non si trovano compaiono in **Strumenti → File mancanti**, dove «Cerca nella cartella» li ritrova per nome. Nel pannello il cue senza file è rosso, non va in onda, e il clic destro offre **Ricollega file…**.
- **Hotkey di OBS** per TAKE, Clear, Stop, play/pausa, cue successivo e cue precedente.
- **Comandi da remoto via obs-websocket** (quello di OBS, nessuna porta nuova): il vendor `CuePlayer` offre `GetVersion`, `GetState`, `Prepare`, `Take`, `Clear`, `Stop`, `PlayPause`, `Restart`, `Next`, `Previous`, `SetGain` e `SetLoop`, e l'evento `StateChanged`, al massimo uno ogni 100 ms. Chi ha la password di obs-websocket può mandare in onda i cue.
- Un'interfaccia per gli altri plugin (`cue_player_state`, `cue_player_prepare`, `cue_player_take`, `cue_player_clear`): con EasyMatrix 2.4.0 o successivo un preset può mandare in onda un cue con il suo TAKE. Dettagli in `docs/INTEGRATION.md`.
- La Scaletta, il cue pronto e la transizione del TAKE sono salvati con la collezione di scene.
- Provato in OBS 33.0.1 sul Mac; i pacchetti Windows hanno solo la verifica statica, non sono ancora provati su un PC.

---

- **A Rundown of cues inside OBS**: videos, sounds and pictures, added by dropping files on the dock or with **New item…**, reordered by dragging. A click makes a cue ready (orange dot), **TAKE** puts it on air (red dot) and the next cue becomes ready. **<** and **>** move the ready cue without putting anything on air.
- **For each cue, without touching the file**: In and Out, audio fade in and fade out, gain and end action (Stop, Hold, Loop, Next). They are edited in the **Rundown**, a table with one cue per row, or with **Edit…**; changes apply at once, to the cue on air too. A picture stays on air until the next TAKE or Clear, or for the time typed in its Out.
- **The suite's TAKE row**: TAKE transition (Follow Program or one of OBS's, FlyingLayers included, with OBS's duration), **TAKE** (also ⌘/Ctrl+Return), play/pause of the cue on air, **Clear**; ↺ starts the cue on air again from its In. TAKE is grey when the ready cue is already on air.
- **The CuePlayer source** (Sources → + → CuePlayer) shows the cue on air in every scene you put it in, and has its own channel in OBS's audio mixer, with volume, monitoring and filters. Between two cues the sound crossfades as OBS does in its transitions, with the same curve.
- **Missing files through OBS's own window**: files that cannot be found show in **Tools → Missing Files**, where "Search Directory" finds them by name. In the dock a cue without its file is red, does not go on air, and the right click offers **Relink file…**.
- **OBS hotkeys** for TAKE, Clear, Stop, play/pause, next cue and previous cue.
- **Remote commands through obs-websocket** (OBS's own, no new port): the vendor `CuePlayer` offers `GetVersion`, `GetState`, `Prepare`, `Take`, `Clear`, `Stop`, `PlayPause`, `Restart`, `Next`, `Previous`, `SetGain` and `SetLoop`, and the event `StateChanged`, at most one every 100 ms. Whoever has the obs-websocket password can put cues on air.
- An interface for the other plugins (`cue_player_state`, `cue_player_prepare`, `cue_player_take`, `cue_player_clear`): with EasyMatrix 2.4.0 or later a preset can put a cue on air with its TAKE. Details in `docs/INTEGRATION.md`.
- The Rundown, the ready cue and the TAKE transition are saved with the scene collection.
- Tried in OBS 33.0.1 on the Mac; the Windows packages have only the static check, they are not tried on a PC yet.
