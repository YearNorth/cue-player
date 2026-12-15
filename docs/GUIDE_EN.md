# CuePlayer · user guide

CuePlayer puts a **Rundown of cues** inside OBS Studio: the opening video, the jingle, the walk-in music, the speaker's video, the closing logo. You prepare the cues once, and during the show you put them on air with **TAKE** and take them off with **Clear**, with OBS's transitions. Everything happens inside OBS: no separate playback computer, no external app, no connection needed.

CuePlayer is free and open source (GPL-2.0-or-later). Optional support at [yearnorth.com](https://yearnorth.com/en/cue-player#get-plugin) or [Buy Me a Coffee](https://buymeacoffee.com/yearnorth).

## 1. Requirements

- OBS Studio **33.0.1**.
- macOS 13 or later on **Apple Silicon**, with OBS arm64.
- Windows 10/11 **x64**, or Windows on ARM with native ARM64 OBS (`Windows-arm64` package) or with OBS x64 in emulation (`Windows-x64` package).

## 2. Install and update

Close OBS before installing or updating.

**macOS**: unzip `CuePlayer-<version>-macOS-arm64.zip` and copy `cue-player.plugin` into `~/Library/Application Support/obs-studio/plugins/` (in the Finder: Go → Go to Folder…). The package is not notarized by Apple: if macOS blocks it, open **System Settings → Privacy & Security** and choose **Open Anyway**, or in Terminal run `xattr -cr ~/Library/Application\ Support/obs-studio/plugins/cue-player.plugin`.

**Windows**: unzip and copy the `cue-player` folder into `C:\ProgramData\obs-studio\plugins\`. `C:\ProgramData\obs-studio\plugins\cue-player\bin\64bit\cue-player.dll` must exist. For portable OBS use the `plugins` folder in OBS's root.

To update, replace the plugin with the new version. The Rundown is saved in the scene collection and stays.

Restart OBS: the dock is in **Docks → CuePlayer**. The **i** button shows the version.

## 3. Your first cue in two minutes

1. In the scene where the video should appear, add the **CuePlayer** source (Sources → + → CuePlayer). It is as large as the canvas and transparent while nothing is on air: put it above the sources it should cover.
2. Drag a video from the Finder or Explorer onto the CuePlayer dock. It becomes a cue, named after the file, and it is **ready** (orange dot).
3. Press **TAKE**: the video comes in with OBS's transition and plays; the dot turns red (**on air**). Beside the name you see the time left.
4. At its end the video goes off air by itself (end action **Stop**). To take it off earlier press **Clear**.

To be heard, the scene with the CuePlayer source must be in Program (section 6).

## 4. The dock

The dock stays open for the whole show.

- **Top left**: **<** and **>** move the ready cue to the previous or next cue of the Rundown, without putting anything on air; **↺** starts the cue on air again from its In.
- **Top right**: **i** (About) and **Rundown** (the cues as a table, section 5).
- **The cue list**: red dot on the cue on air, orange on the ready one. On the right, in grey, the end action (Stop, Hold, Loop, Next); on the cue on air also a green triangle while it plays, two orange bars while it is paused, and the time left to its Out. A cue with its name in red has lost its file (section 8).
  - Click: the cue becomes ready.
  - Double click: its row in the Rundown.
  - Drag to reorder; drop files on the list to add them as cues.
  - Right click: **Edit…**, **Relink file…** (when the file is missing), **Duplicate**, **New item…**, **Move up**, **Move down**, **Open in the Rundown**, then **Delete**. Deleting a cue does not delete the file.
- **The TAKE row**, the last one, is only for going on air, and it is the same in every YearNorth plugin:
  - the **TAKE transition** (section 7);
  - **TAKE** (also ⌘+Return on Mac, Ctrl+Return on Windows) puts the ready cue on air; then the next cue becomes ready. It is grey when there is nothing to put on air: no cue ready, the ready cue already on air, or its file missing;
  - **Play / Pause**, right of TAKE: pauses or resumes the cue **on air**; with nothing on air it is a TAKE;
  - **Clear** (the cross) takes the cue off air with the TAKE transition;
  - below, a thin red bar follows the transition in progress.

**Ready and on air.** Choosing another cue does not change what is on air: you prepare the next one while the other plays, and put it on air with TAKE. The ready cue is already loaded and paused on its In, so it starts without waiting.

**TAKE with a cue already on air.** The new cue replaces the one on air with the TAKE transition: the picture goes from one to the other and the sound crossfades, with the same curve OBS uses for that transition.

## 5. Cues and the Rundown

**A cue** is a file with its settings: a video, a sound file or a picture. The formats are the ones OBS opens: video and sound as in the Media Source (mp4, mov, mkv, webm, mxf, mp3, wav, aiff, m4a, flac, ogg…), pictures as in the Image source (png, jpg, gif, bmp, tga, webp, psd). The settings never touch the file.

**The Rundown** (list icon in the dock) is the table of the cues, one row per cue, like the Rundown of QuickOverlay and TimeManager. It stays above OBS and can stay open during the show.

- Drag the **position** to reorder the rows. It is red on the cue on air, orange on the ready one.
- The **box** selects the row; the one in the column's title selects every row, or none. A value given to a selected row goes to every selected row, except number and name.
- Cells are edited in place: double click and type. Times are written in seconds (2.5) or minutes and seconds (1:30). A wrong value is refused and the cell goes back to what it was.
- At the top: **add cues** after the chosen row and **delete** the selected rows (with a confirmation; the cue on air is not deleted).

Changes apply at once, to the cue on air too: that is why TAKE stays grey on the cue on air.

The same settings are also in a window, with a right click on a cue in the dock → **Edit…**:

- **Number**: free (1, 1.5, 2A). It shows only in the Rundown; new cues take the number after the highest.
- **Name**: at first the file's name.
- **File**: the cue's file. Changing it here is the same as relinking it.
- **In**: where the cue starts in the file.
- **Out**: where it ends. Empty means at the end of the file, and the Rundown shows its length in grey ("end").
- **Audio fade in** and **Audio fade out**: the sound rises from silence at the start of the cue and falls to silence before the Out, over this time. The picture comes in and goes out with the TAKE transition.
- **Gain**: the cue's level, from −60 to +12 dB. The CuePlayer source's volume stays the one in OBS's mixer.
- **At the end**, the end action:
  - **Stop**: goes off air with the TAKE transition, as Clear;
  - **Hold**: stays on air, still on its last frame, until you press TAKE or Clear;
  - **Loop**: starts again from its In, until you press TAKE or Clear;
  - **Next**: the next cue of the Rundown goes on air, with the TAKE transition. After the last cue it goes off air as Stop.

**Pictures** have no In and no sound. A picture stays on air until the next TAKE or Clear ("stays" in the Out column). If you type a time in its Out, it goes off after that time with its end action: for example a logo for 10 seconds, then **Next**.

## 6. The CuePlayer source and the sound

There is one kind of source, **CuePlayer**: it shows the cue on air, with its transition. It has no properties to choose. Put it in every scene where it is needed: they all show the same cue, at the same point, without starting again.

**The sound** goes through the source: CuePlayer has its own channel in OBS's **audio mixer**, with volume, mute, monitoring and filters, like a Media Source. As any OBS source, it is heard when it is in the mix, that is in a scene in **Program** (nested scenes included).

- For music that should play in every scene, put the CuePlayer source in a scene nested in all of them, or in each scene.
- The best way to have the same Player in several scenes is the **same** source, with **Add Existing**: one channel in the mixer. A second CuePlayer source is a second channel with the same sound, like two Media Sources of the same file: if you need both, mute one in the mixer.

**Out of Program.** The cue on air keeps going when no scene in Program shows the CuePlayer source, like a playback server: time runs and the end action comes all the same. It is not seen or heard in the programme until the scene is back in Program.

**Size.** The source is as large as OBS's canvas. A video with another aspect ratio is fitted inside the canvas, without stretching it.

## 7. Transitions, FlyingLayers and EasyMatrix

The transition of TAKE and Clear is chosen in the list left of TAKE, as in QuickOverlay, TimeManager and EasyMatrix:

- **Follow Program** (the default): the Program's, the one chosen in OBS's transitions; if you choose another in OBS, CuePlayer follows it;
- or one of **OBS's transitions** (Fade, Cut, FlyingLayers…), for CuePlayer only: the Program keeps its own. For example cuts between scenes and videos with a fade.

Only the kind is chosen: the **duration** is always the one of OBS's transitions. If a transition cannot be copied, CuePlayer uses a Fade. The sound between two cues follows the transition as OBS does between two scenes: crossed with Fade and FlyingLayers, with OBS's curves for Slide, Swipe, Fade to Color and Stinger.

With **FlyingLayers** as the TAKE transition, the cue going out and the cue coming in use its out and in effects.

With **EasyMatrix** the CuePlayer source goes in a scene or a custom scene like any other source, and the video goes to the outputs that show it. EasyMatrix carries only the picture: for the cue to be heard, the same CuePlayer source must also be in OBS's scene in Program. CuePlayer also offers EasyMatrix an interface to include a cue in its presets and put it on air with the outputs' TAKE ([INTEGRATION.md](INTEGRATION.md)): EasyMatrix 2.4.0 or later uses it. Without EasyMatrix, CuePlayer works on its own.

## 8. Missing files

If a file was moved or renamed, its cue is **red** in the dock and in the Rundown, and it does not go on air: TAKE stays grey, and a cue with **Next** that gets to it goes off air as Stop.

- **With OBS's window**: when the scene collection opens, or from **Tools → Missing Files**, the cues' files show together with OBS's other missing files. **Search Directory** finds them by name. At least one CuePlayer source must be in the collection.
- **From the dock**: right click the cue → **Relink file…** and choose the file. The other cues whose files are missing and were in the same folder are relinked by themselves, when a file with the same name is in the new folder.

## 9. Hotkeys and remote commands

In **Settings → Hotkeys** you find "CuePlayer: TAKE", "Clear", "Stop", "play / pause", "next cue" and "previous cue". **Stop** takes the cue off air at once, without a transition. "Next cue" and "previous cue" move the ready cue, as **>** and **<**. With a Stream Deck they work through OBS's hotkeys.

**Remote commands (obs-websocket).** Bitfocus Companion (with the RemoteControl module), a script or a control panel can drive CuePlayer through **obs-websocket**, which comes with OBS (Tools → WebSocket Server Settings): make a cue ready, TAKE, Clear, Stop, play and pause, restart, next and previous cue, gain and loop of the cue on air, and read what is ready and on air with its time. The requests and the event are in [INTEGRATION.md](INTEGRATION.md). **Whoever has the obs-websocket password can put cues on air**: keep the password safe and use obs-websocket on a trusted network only. With the WebSocket server off nothing comes from outside.

## 10. Where the data is

The Rundown, the ready cue and the TAKE transition are saved **in OBS's scene collection**. Cues keep the files' paths, not a copy: if you move the collection to another computer, bring the files too and relink them (section 8). For a backup export the collection (Scene Collection → Export).

After OBS restarts nothing is on air; the cue that was on air is ready.

Actions (TAKE, Clear, relinked files) are written to OBS's log with the prefix `[cue-player]`.

## 11. Uninstall

Close OBS and delete `cue-player.plugin` (macOS) or the `cue-player` folder in `plugins` (Windows). The Rundown stays in the scene collection and comes back if you install the plugin again.

## 12. Limits of version 0.1.2

- One Player: one cue on air at a time.
- No seek: a cue starts from its In, and stops or starts again with the dock's commands.
- An In far from a keyframe of the video: OBS gets there by decoding from the keyframe before it, and the picture stays still meanwhile, when the cue starts and at every Loop. For precise In points use files with frequent keyframes, for example one per second.
- No waveform, no groups of cues started together, no audio outputs apart from OBS's mixer.
- Cues in EasyMatrix presets need EasyMatrix 2.4.0 or later (section 7). No link with MultiMonitor.
- Windows is not tried on a PC yet (see [COMPATIBILITY.md](COMPATIBILITY.md)).

## 13. Support

Write to info@yearnorth.com, with the OBS log (Help → Log Files → Upload Current Log File) and the CuePlayer version.

YearNorth is not affiliated with OBS Studio. OBS and related marks belong to their respective owners.
