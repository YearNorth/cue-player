# CuePlayer · interface for the other plugins

CuePlayer offers a few calls to the other plugins of the YearNorth suite, EasyMatrix first: an EasyMatrix preset can make a cue ready when it is recalled and put it on air with its TAKE, together with the outputs, the title and the timer. Without EasyMatrix nothing calls them and CuePlayer works on its own.

The calls go through OBS's own global proc handler and signal handler, as QuickOverlay's and TimeManager's: no shared library and nothing to link. Any plugin, script or obs-websocket client running inside OBS can use them.

## Version

`cue_player_api` returns the interface version, now **1**. It is raised only when a call or a field changes meaning; new fields and calls keep it. A caller checks it first: 0 or a missing call means CuePlayer is not loaded.

## Calls

All of them run on OBS's UI thread. A caller on another thread waits for the answer; do not call them from the render or audio thread.

| Call | Does |
| --- | --- |
| `void cue_player_api(out int version)` | The interface version. |
| `void cue_player_state(out string json)` | The Player: its cues, the one ready, the one on air and where it is (below). |
| `void cue_player_prepare(in string id, out bool ok)` | Makes the cue ready, as a click on it in the panel (orange dot), and preloads it, paused on its In point. What is on air does not change. `ok` is false when the id is not a cue. |
| `void cue_player_take(in string id, out bool ok)` | Puts that cue on air as the panel's TAKE, with CuePlayer's TAKE transition and OBS's duration, even when the operator has made another cue ready meanwhile; then the cue after it is ready. On air already: nothing happens, `ok` true. Empty `id`: the panel's TAKE, the cue ready. `ok` is false when the id is not a cue, or when its file is missing. |
| `void cue_player_clear(in string player)` | The cue on air goes off air with the TAKE transition, as Clear. Nothing on air: nothing happens. `player`: empty, or the Player's id. |

Cues are named by their **stable id**: it stays the same when the operator renames, renumbers, edits or moves the cue. A preset keeps the id, not a copy of the cue.

## State

```json
{"api":1,"nowMs":1796302800000,
 "players":[{"id":"player","name":"CuePlayer","ready":"<cue id>","onAir":"<cue id>",
   "playing":true,"positionMs":2000,"playingSinceMs":1796302795000,"inMs":2000,"outMs":95000,"loop":false,
   "cues":[{"id":"<id>","number":"1","name":"Opening","kind":"media","durationMs":95000,"end":"stop","gainDb":0},
           {"id":"<id>","number":"2","name":"Logo","kind":"image","end":"hold","gainDb":0,"missing":true}]}]}
```

- `players`: one Player for now. It is a list so that more can come without changing the version; its `id` is `player`.
- `cues`: in the Scaletta's order. `kind` is `media` (audio or video) or `image`; `durationMs` the file's length, when known; `end` what the cue does at its end, one of `stop`, `hold`, `loop`, `next`; `gainDb` its gain; `missing` true when its file is not there (it cannot go on air).
- `ready`, `onAir`: cue ids, empty when nothing is ready or on air.
- **Where the cue on air is**, for a client that shows its time without asking again:
  - `inMs` and `outMs`: where it starts and ends in its file (`outMs` 0: not known yet; a picture: 0 when it stays until the next TAKE, else how long it stays).
  - `playing`: on air and not paused.
  - While it plays: `positionMs` is its In point and `playingSinceMs` OBS's wall clock (milliseconds since 1970) at which it would have started from it. Position now = `positionMs` + (now − `playingSinceMs`); time left = `outMs` − position. Paused: `positionMs` is where it is, and there is no `playingSinceMs`.
  - `loop`: its end is Loop.
  - With nothing on air these fields are absent and `playing` is false.
- `nowMs`: OBS's wall clock when the state was read, in `cue_player_state`, `GetState` and `StateChanged`. A client on another computer works out the difference with its own clock from it.

## Signal

`void cue_player_changed(int api)` on OBS's global signal handler, once per change of the state: ready, TAKE, Clear, stop, pause, restart, the end of a cue, an edited Scaletta. It carries no state: read it with `cue_player_state`.

## Example (C, from another plugin)

```c
proc_handler_t *ph = obs_get_proc_handler();
calldata_t cd = {0};
if (proc_handler_call(ph, "cue_player_api", &cd) && calldata_int(&cd, "version") >= 1) {
	calldata_set_string(&cd, "id", cueId);
	proc_handler_call(ph, "cue_player_prepare", &cd); /* at the preset's recall */
	/* … at the TAKE: */
	proc_handler_call(ph, "cue_player_take", &cd);
}
calldata_free(&cd);
```

## Remote control: obs-websocket

CuePlayer answers remote controls (RemoteControl in Bitfocus Companion, a script, a control panel) through **obs-websocket**, the one that comes with OBS (5.7.6 in OBS 33.0.1): requests of the vendor **`CuePlayer`** and the event **`StateChanged`**, as TimeManager's. No new port and no other connection: obs-websocket's own, with its password. Without obs-websocket, or with its server off, CuePlayer works as before.

Every request does what the matching click in the panel does, through the same code. Editing the Scaletta and the cues is not offered.

> **Security.** Whoever has the obs-websocket password can put cues on air and change their gain. Keep the password, and use obs-websocket on a trusted network only.

### Calling a request

A client connected and identified to obs-websocket sends `CallVendorRequest` (request opcode 6):

```json
{"op":6,"d":{"requestType":"CallVendorRequest","requestId":"1",
 "requestData":{"vendorName":"CuePlayer","requestType":"Take","requestData":{"id":"<cue id>"}}}}
```

and gets back (opcode 7) CuePlayer's answer in `responseData.responseData`:

```json
{"op":7,"d":{"requestType":"CallVendorRequest","requestId":"1","requestStatus":{"result":true,"code":100},
 "responseData":{"vendorName":"CuePlayer","requestType":"Take","responseData":{"ok":true}}}}
```

A request CuePlayer does not have, or CuePlayer not loaded, is answered by obs-websocket itself with `requestStatus.result` false (code 600, resource not found).

### Requests

`player`, where a request takes it, is optional: empty or absent is the one Player, its id (`player`) too; any other is `unknown-id`.

| Request | Data | Answer, besides `ok` |
| --- | --- | --- |
| `GetVersion` | — | `api` (1), `version` (CuePlayer's) |
| `GetState` | — | the state, the same as `cue_player_state` (above) |
| `Prepare` | `id` | — The cue becomes ready, as a click on it in the panel. |
| `Take` | `id`, optional | — With `id`: that cue goes on air, as `cue_player_take`. Without: the panel's TAKE, the cue ready. On air already: nothing to do, `ok` true. |
| `Clear` | `player`, optional | — The cue on air goes off air with the TAKE transition. Nothing on air: nothing to do, `ok` true. |
| `Stop` | `player`, optional | — Off air at once, without the transition. |
| `PlayPause` | `player`, optional | — Pauses or plays the cue on air, as the play/pause button; with nothing on air it is TAKE. |
| `Restart` | `player`, optional | — The cue on air starts again from its In point (↺). |
| `Next`, `Previous` | `player`, optional | — The cue after or before the ready one becomes ready (the panel's `>` and `<`). At either end: nothing to do. |
| `SetGain` | `db` or `deltaDb`, `player` optional | — The gain of the cue on air: `db` from −60 to +12, or `deltaDb` added to it (kept within those limits). Saved with the cue, as in the Scaletta. |
| `SetLoop` | `loop`, `player` optional | — `true`: the cue on air loops (its end becomes Loop). `false`: back to the end it had before; Stop if it had Loop of its own. |

`id` is the cue's stable id, from the state.

### Answers and errors

Every answer has `ok`. When it is false it also has `error`, one of these fixed codes:

| `error` | When |
| --- | --- |
| `unknown-id` | No cue has that id, or `player` is not the Player's id. |
| `invalid-data` | Data missing or wrong: no `id`, `SetGain` with neither or both of `db` and `deltaDb`, `db` beyond −60…+12 or `deltaDb` 0, `SetLoop` without `loop`. |
| `not-available` | It cannot be done: `Take` with nothing ready or with the cue's file missing, `PlayPause` with nothing on air or ready, `Restart`, `SetGain` or `SetLoop` with nothing on air, `SetGain` on a picture; or OBS is closing. |
| `busy` | OBS's interface did not answer within 2 seconds (for example while it loads a scene collection). Nothing was done; the request can be sent again. |

### Event

`StateChanged`, with the whole state (as `GetState`, without `ok`), arrives as obs-websocket's `VendorEvent` with `vendorName` `CuePlayer`. The client must subscribe to the **Vendors** events (`eventSubscriptions` includes `1 << 9`):

```json
{"op":5,"d":{"eventType":"VendorEvent","eventIntent":512,
 "eventData":{"vendorName":"CuePlayer","eventType":"StateChanged","eventData":{"api":1,"players":[…]}}}}
```

It is sent at every change (ready, TAKE, Clear, stop, pause, restart, the end of a cue, gain, loop, an edited Scaletta), at most once every 100 ms: the changes of a burst arrive as one event with the last state. There is no event for the time running: a client works it out from `positionMs`, `playingSinceMs` and `nowMs`.

### Threads

obs-websocket runs each request on a thread of its own pool. CuePlayer carries it to OBS's interface thread, where the panel lives, and waits for it, for 2 seconds at most (`busy` after that). At OBS's exit the requests are removed before the panel goes, and a request already on its way answers `not-available`: obs-websocket waits for its requests while OBS closes, so none may wait for the interface then.

### Release check

`node scripts/remote-test.mjs` (Node 22 or later) calls every request and checks the answers, the errors and the event against a real OBS. It asks for the obs-websocket password and needs two audio or video cues whose files are there; it puts the cue on air, the cue ready, gain and loop back as they were at the end.
