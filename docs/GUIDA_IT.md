# CuePlayer · guida utente

CuePlayer mette in OBS Studio una **Scaletta di cue**: il video di apertura, il jingle, la musica d'ingresso, il contributo del relatore, il logo di chiusura. Prepari i cue una volta, e in diretta li mandi in onda con **TAKE** e li togli con **Clear**, con le transizioni di OBS. Tutto avviene dentro OBS: niente computer di playback separato, niente applicazioni esterne, niente connessione necessaria.

CuePlayer è gratuito e open source (GPL-2.0-or-later). Sostegno facoltativo su [yearnorth.com](https://yearnorth.com/it/cue-player#get-plugin) o [Buy Me a Coffee](https://buymeacoffee.com/yearnorth).

## 1. Requisiti

- OBS Studio **33.0.1**.
- macOS 13 o successivo su **Apple Silicon**, con OBS arm64.
- Windows 10/11 **x64**, oppure Windows ARM con OBS ARM64 nativo (pacchetto `Windows-arm64`) o con OBS x64 in emulazione (pacchetto `Windows-x64`).

## 2. Installazione e aggiornamento

Chiudi OBS prima di installare o aggiornare.

**macOS**: estrai `CuePlayer-<versione>-macOS-arm64.zip` e copia `cue-player.plugin` in `~/Library/Application Support/obs-studio/plugins/` (nel Finder: Vai → Vai alla cartella…). Il pacchetto non è notarizzato da Apple: se macOS lo blocca, in **Impostazioni di Sistema → Privacy e sicurezza** scegli **Apri comunque**, oppure nel Terminale `xattr -cr ~/Library/Application\ Support/obs-studio/plugins/cue-player.plugin`.

**Windows**: estrai lo zip e copia la cartella `cue-player` in `C:\ProgramData\obs-studio\plugins\`. Deve esistere `C:\ProgramData\obs-studio\plugins\cue-player\bin\64bit\cue-player.dll`. Con OBS portable usa la cartella `plugins` nella radice di OBS.

Per aggiornare sostituisci il plugin con la nuova versione. La Scaletta è salvata nella collezione di scene e resta.

Riavvia OBS: in **Pannelli → CuePlayer** trovi il pannello. Il pulsante **i** mostra la versione.

## 3. Il primo cue in due minuti

1. Nella scena dove il video deve comparire aggiungi la sorgente **CuePlayer** (Fonti → + → CuePlayer). È grande quanto la tela ed è trasparente quando niente è in onda: mettila sopra le fonti che deve coprire.
2. Trascina un video dal Finder o da Esplora risorse nel pannello CuePlayer. Diventa un cue, con il nome del file, ed è **pronto** (pallino arancione).
3. Premi **TAKE**: il video entra con la transizione di OBS e parte; il pallino diventa rosso (**in onda**). Accanto al nome vedi il tempo che manca.
4. Alla fine il video esce da solo (fine del cue **Stop**). Per toglierlo prima premi **Clear**.

Perché si senta, la scena con la sorgente CuePlayer deve essere in Program (sezione 6).

## 4. Il pannello

Il pannello resta aperto durante tutto lo spettacolo.

- **In alto a sinistra**: **<** e **>** spostano il cue pronto al cue precedente o successivo della Scaletta, senza mandare in onda niente; **↺** fa ripartire il cue in onda dal suo In.
- **In alto a destra**: **i** (Informazioni) e **Scaletta** (i cue in una tabella, sezione 5).
- **L'elenco dei cue**: pallino rosso sul cue in onda, arancione su quello pronto. A destra, in grigio, la fine del cue (Stop, Hold, Loop, Next); sul cue in onda anche un triangolo verde se suona, due barre arancioni se è in pausa, e il tempo che manca all'Out. Un cue con il nome in rosso ha perso il suo file (sezione 8).
  - Clic: il cue diventa pronto.
  - Doppio clic: la sua riga nella Scaletta.
  - Trascina per riordinare; trascina dei file nell'elenco per aggiungerli come cue.
  - Clic destro: **Modifica…**, **Ricollega file…** (se il file manca), **Duplica**, **Nuovo elemento…**, **Sposta su**, **Sposta giù**, **Apri nella Scaletta**, poi **Elimina**. Eliminare un cue non cancella il file.
- **La riga del TAKE**, l'ultima, serve solo a mandare in onda, ed è uguale in tutti i plugin YearNorth:
  - la **transizione del TAKE** (sezione 7);
  - **TAKE** (anche ⌘+Invio su Mac, Ctrl+Invio su Windows) manda in onda il cue pronto; poi il pronto passa al cue successivo. È grigio quando non c'è niente da mandare in onda: nessun cue pronto, il cue pronto già in onda o il suo file mancante;
  - **Play / Pausa**, subito a destra del TAKE: mette in pausa o riprende il cue **in onda**; se niente è in onda fa un TAKE;
  - **Clear** (la croce) toglie il cue dall'onda con la transizione del TAKE;
  - sotto, una barra rossa sottile segue la transizione in corso.

**Pronto e in onda.** Scegliere un altro cue non cambia ciò che è in onda: prepari il prossimo mentre l'altro suona, e lo mandi in onda con TAKE. Il cue pronto è già caricato e fermo sul suo In, così parte senza attese.

**TAKE con un cue già in onda.** Il nuovo cue sostituisce quello in onda con la transizione del TAKE: il video passa dall'uno all'altro e l'audio fa il crossfade, con la stessa curva che OBS usa per quella transizione.

## 5. I cue e la Scaletta

**Un cue** è un file con le sue impostazioni: un video, un file audio o un'immagine. I formati sono quelli che apre OBS: video e audio come nella Sorgente multimediale (mp4, mov, mkv, webm, mxf, mp3, wav, aiff, m4a, flac, ogg…), immagini come nella sorgente Immagine (png, jpg, gif, bmp, tga, webp, psd). Le impostazioni non toccano mai il file.

**La Scaletta** (icona dell'elenco nel pannello) è la tabella dei cue, una riga per cue, come la Scaletta di QuickOverlay e TimeManager. Resta sopra OBS e si può tenere aperta durante lo spettacolo.

- La **posizione** si trascina per riordinare le righe. È rossa sul cue in onda, arancione sul pronto.
- La **casella** seleziona la riga; quella nel titolo della colonna seleziona tutte le righe, o nessuna. Un valore dato a una riga selezionata vale per tutte le selezionate, tranne numero e nome.
- Le celle si modificano sul posto: doppio clic e scrivi. I tempi si scrivono in secondi (2,5) o in minuti e secondi (1:30). Un valore non valido viene rifiutato e la cella torna com'era.
- In alto: **aggiungi cue** dopo la riga scelta ed **elimina** le righe selezionate (con conferma; il cue in onda non si elimina).

Le modifiche valgono subito, anche per il cue in onda: per questo TAKE resta grigio sul cue in onda.

Le stesse impostazioni sono anche in una finestra, con il clic destro su un cue nel pannello → **Modifica…**:

- **Numero**: libero (1, 1.5, 2A). Si vede solo nella Scaletta; i cue nuovi prendono il numero dopo il più alto.
- **Nome**: all'inizio il nome del file.
- **File**: il file del cue. Cambiarlo qui è come ricollegarlo.
- **In**: da dove parte il cue nel file.
- **Out**: dove finisce. Vuoto vuol dire alla fine del file, e la Scaletta mostra la sua durata in grigio («fine»).
- **Fade in audio** e **Fade out audio**: l'audio sale da zero all'inizio del cue e scende a zero prima dell'Out, in questo tempo. Il video entra ed esce con la transizione del TAKE.
- **Gain**: il volume del cue, da −60 a +12 dB. Il volume della sorgente CuePlayer resta quello del mixer di OBS.
- **Alla fine**, la fine del cue:
  - **Stop**: esce con la transizione del TAKE, come Clear;
  - **Hold**: resta in onda fermo sull'ultimo fotogramma, finché non premi TAKE o Clear;
  - **Loop**: riparte dall'In, finché non premi TAKE o Clear;
  - **Next**: va in onda il cue successivo della Scaletta, con la transizione del TAKE. Dopo l'ultimo cue, esce come Stop.

**Le immagini** non hanno In né audio. Un'immagine resta in onda fino al TAKE successivo o al Clear («resta» nella colonna Out). Se scrivi un tempo nell'Out, esce dopo quel tempo con la sua fine del cue: per esempio un logo per 10 secondi e poi **Next**.

## 6. La sorgente CuePlayer e l'audio

C'è un solo tipo di sorgente, **CuePlayer**: mostra il cue in onda, con la sua transizione. Non ha proprietà da scegliere. Mettila in tutte le scene dove serve: tutte mostrano lo stesso cue, nello stesso punto, senza ripartire.

**L'audio** passa dalla sorgente: CuePlayer ha il suo canale nel **mixer audio** di OBS, con volume, muto, monitoraggio e filtri, come una Sorgente multimediale. Come ogni sorgente di OBS, si sente quando è nel mix, cioè in una scena in **Program** (anche dentro una scena annidata).

- Per una musica che deve suonare in tutte le scene, metti la sorgente CuePlayer in una scena annidata in tutte, oppure in ogni scena.
- Il modo migliore per avere lo stesso Player in più scene è la **stessa** sorgente, con **Aggiungi esistente**: un solo canale nel mixer. Una seconda sorgente CuePlayer è un secondo canale con lo stesso suono, come due Sorgenti multimediali dello stesso file: se servono tutte e due, silenziane una nel mixer.

**Fuori dal Program.** Il cue in onda continua anche quando nessuna scena in Program mostra la sorgente CuePlayer, come un playback server: il tempo corre e la fine del cue arriva comunque. Non si vede e non si sente nel programma finché la scena non torna in Program.

**Dimensione.** La sorgente è grande quanto la tela di OBS. Un video con un'altra proporzione è adattato alla tela, senza deformarlo.

## 7. Transizioni, FlyingLayers ed EasyMatrix

La transizione di TAKE e Clear si sceglie nell'elenco a sinistra del TAKE, come in QuickOverlay, TimeManager ed EasyMatrix:

- **Follow Program** (il valore iniziale): la stessa del Program, quella scelta nelle transizioni di OBS; se in OBS ne scegli un'altra, CuePlayer la segue;
- oppure una delle **transizioni di OBS** (Dissolvenza, Taglio, FlyingLayers…), solo per CuePlayer: il Program resta con la sua. Per esempio le scene in taglio e i video in dissolvenza.

Si sceglie solo il tipo: la **durata** è sempre quella delle transizioni di OBS. Se una transizione non si può copiare, CuePlayer usa una Dissolvenza. L'audio tra due cue segue la transizione come fa OBS tra due scene: incrociato con Dissolvenza e FlyingLayers, con le curve di OBS per Scorrimento, Swipe, Dissolvenza a colore e Stinger.

Con **FlyingLayers** come transizione del TAKE, il cue che esce e quello che entra usano i suoi effetti di uscita e di entrata.

Con **EasyMatrix** la sorgente CuePlayer si mette in una scena o in una scena custom come le altre fonti, e il video va sulle uscite che la mostrano. EasyMatrix porta solo il video: perché il cue si senta, la stessa sorgente CuePlayer deve essere anche nella scena in Program di OBS. CuePlayer offre a EasyMatrix anche un'interfaccia per includere un cue nei suoi preset e mandarlo in onda con il TAKE delle uscite ([INTEGRATION.md](INTEGRATION.md)): la usa EasyMatrix 2.4.0 o successivo. Senza EasyMatrix, CuePlayer funziona da solo.

## 8. File mancanti

Se un file è stato spostato o rinominato, il suo cue è **rosso** nel pannello e nella Scaletta, e non va in onda: TAKE resta grigio, e un cue con **Next** che arriva a lui esce come Stop.

- **Con la finestra di OBS**: all'apertura della collezione di scene, o da **Strumenti → File mancanti**, i file dei cue compaiono insieme agli altri file mancanti di OBS. **Cerca nella cartella** li ritrova per nome. Serve almeno una sorgente CuePlayer nella collezione.
- **Dal pannello**: clic destro sul cue → **Ricollega file…** e scegli il file. Gli altri cue i cui file mancano e che erano nella stessa cartella si ricollegano da soli, se trovano un file con lo stesso nome nella nuova cartella.

## 9. Hotkey e comandi da remoto

In **Impostazioni → Tasti di scelta rapida** trovi «CuePlayer: TAKE», «Clear», «Stop», «play / pausa», «cue successivo» e «cue precedente». **Stop** toglie subito il cue dall'onda, senza transizione. «Cue successivo» e «cue precedente» spostano il pronto, come **>** e **<**. Con uno Stream Deck si usano attraverso le hotkey di OBS.

**Comandi da remoto (obs-websocket).** Bitfocus Companion (con il modulo RemoteControl), uno script o un pannello di controllo possono comandare CuePlayer attraverso **obs-websocket**, che arriva con OBS (Strumenti → Impostazioni del server WebSocket): rendere pronto un cue, TAKE, Clear, Stop, play e pausa, ripartenza, cue successivo e precedente, gain e loop del cue in onda, e leggere che cosa è pronto e in onda con il suo tempo. Le richieste e l'evento sono in [INTEGRATION.md](INTEGRATION.md). **Chi ha la password di obs-websocket può mandare in onda i cue**: custodisci la password e usa obs-websocket solo su una rete fidata. Con il server WebSocket spento non arriva niente dall'esterno.

## 10. Dove sono i dati

La Scaletta, il cue pronto e la transizione del TAKE sono salvati **nella collezione di scene di OBS**. I cue tengono il percorso dei file, non una copia: se sposti la collezione su un altro computer, porta anche i file e ricollegali (sezione 8). Per fare un backup esporta la collezione (Collezione di scene → Esporta).

Dopo un riavvio di OBS niente è in onda; il cue che era in onda è pronto.

Le azioni (TAKE, Clear, file ricollegati) sono scritte nel log di OBS con il prefisso `[cue-player]`.

## 11. Disinstallazione

Chiudi OBS e cancella `cue-player.plugin` (macOS) o la cartella `cue-player` in `plugins` (Windows). La Scaletta resta nella collezione di scene e torna se reinstalli il plugin.

## 12. Limiti della versione 0.1.1

- Un solo Player: un cue in onda alla volta.
- Nessun seek: un cue parte dal suo In, e si ferma o riparte con i comandi del pannello.
- Un In lontano da un keyframe del video: OBS ci arriva decodificando dal keyframe precedente, e intanto l'immagine resta ferma, alla partenza del cue e a ogni giro di Loop. Per In precisi usa file con keyframe frequenti, per esempio uno al secondo.
- Niente waveform, niente gruppi di cue lanciati insieme, niente uscite audio separate dal mixer di OBS.
- I cue nei preset di EasyMatrix richiedono EasyMatrix 2.4.0 o successivo (sezione 7). Nessun collegamento con MultiMonitor.
- Windows non è ancora provato su un PC (vedi [COMPATIBILITY.md](COMPATIBILITY.md)).

## 13. Supporto

Scrivi a info@yearnorth.com, allegando il log di OBS (Aiuto → File di log → Carica il file di log attuale) e la versione di CuePlayer.

YearNorth non è affiliato a OBS Studio. OBS e i relativi marchi appartengono ai rispettivi titolari.
