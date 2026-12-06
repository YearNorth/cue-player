#!/usr/bin/env node
// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
//
// Release check of CuePlayer's remote commands: every request of the vendor "CuePlayer" and the
// StateChanged event, against a real OBS through obs-websocket (docs/INTEGRATION.md). TimeManager's
// script, for cues. Node 22 or later (its built-in WebSocket), no packages.
//
//   node scripts/remote-test.mjs [--host 127.0.0.1] [--port 4455]
//
// The obs-websocket password is asked for (hidden), or read from OBS_WS_PASSWORD; nothing is
// stored. The Scaletta needs two audio or video cues whose files are there: the test puts the
// first on air, pauses, restarts and changes it, and puts gain, loop, the cue ready and the cue on
// air back as they were at the end. Exit code 0 when every check passes.

import { createHash } from 'node:crypto';
import { stdin, stdout, env, argv, exit } from 'node:process';

const args = Object.fromEntries(argv.slice(2).reduce((pairs, a, i, all) => (a.startsWith('--') ? [...pairs, [a.slice(2), all[i + 1]]] : pairs), []));
const host = args.host || '127.0.0.1';
const port = args.port || '4455';

let failures = 0;
const check = (ok, what) => {
	console.log(`${ok ? 'PASS' : 'FAIL'} ${what}`);
	if (!ok) failures++;
};
const sleep = ms => new Promise(r => setTimeout(r, ms));
const sha256 = text => createHash('sha256').update(text).digest('base64');

function askPassword() {
	if (env.OBS_WS_PASSWORD !== undefined) return Promise.resolve(env.OBS_WS_PASSWORD);
	return new Promise(resolve => {
		stdout.write('obs-websocket password (empty if none): ');
		let typed = '';
		stdin.setRawMode?.(true);
		stdin.resume();
		stdin.setEncoding('utf8');
		const onData = chunk => {
			for (const ch of chunk) {
				if (ch === '\r' || ch === '\n') {
					stdin.setRawMode?.(false);
					stdin.pause();
					stdin.off('data', onData);
					stdout.write('\n');
					return resolve(typed);
				}
				if (ch === '\u0003') exit(130);
				if (ch === '\u007f') typed = typed.slice(0, -1);
				else typed += ch;
			}
		};
		stdin.on('data', onData);
	});
}

// ---- obs-websocket 5 protocol: Hello 0, Identify 1, Identified 2, Event 5, Request 6, RequestResponse 7.
const socket = new WebSocket(`ws://${host}:${port}`);
const pending = new Map();
const events = []; // {at, type, data} of CuePlayer's events
let nextId = 1;
let identified;
const ready = new Promise(r => (identified = r));

socket.addEventListener('message', async message => {
	const { op, d } = JSON.parse(message.data);
	if (op === 0) {
		const identify = { rpcVersion: 1, eventSubscriptions: 1 << 9 }; // Vendors only
		if (d.authentication) {
			const password = await askPassword();
			identify.authentication = sha256(sha256(password + d.authentication.salt) + d.authentication.challenge);
		}
		socket.send(JSON.stringify({ op: 1, d: identify }));
	} else if (op === 2) {
		identified();
	} else if (op === 5 && d.eventType === 'VendorEvent' && d.eventData.vendorName === 'CuePlayer') {
		events.push({ at: Date.now(), type: d.eventData.eventType, data: d.eventData.eventData });
	} else if (op === 7 && pending.has(d.requestId)) {
		pending.get(d.requestId)(d);
		pending.delete(d.requestId);
	}
});
socket.addEventListener('close', e => {
	if (!done) {
		console.log(`Connection closed (${e.code} ${e.reason || ''}): wrong password, or obs-websocket off?`);
		exit(2);
	}
});
socket.addEventListener('error', () => {
	console.log(`Cannot connect to ws://${host}:${port}: is OBS open with obs-websocket on?`);
	exit(2);
});

// A vendor request; resolves to CuePlayer's answer ({ok, error?, ...}), or to obs-websocket's own
// status when the request did not reach CuePlayer.
function call(requestType, requestData) {
	const requestId = String(nextId++);
	socket.send(JSON.stringify({ op: 6, d: { requestType: 'CallVendorRequest', requestId, requestData: { vendorName: 'CuePlayer', requestType, ...(requestData ? { requestData } : {}) } } }));
	return new Promise(resolve =>
		pending.set(requestId, d => resolve(d.requestStatus.result ? d.responseData.responseData : { status: d.requestStatus })));
}

async function eventAfter(since, test, timeoutMs = 2000) {
	const end = Date.now() + timeoutMs;
	while (Date.now() < end) {
		const e = events.find(e => e.at >= since && test(player(e.data)));
		if (e) return e;
		await sleep(20);
	}
	return null;
}

const player = state => state.players[0];
const cueIn = (state, id) => player(state).cues.find(c => c.id === id);
// Where the cue on air is, as docs/INTEGRATION.md says a client works it out.
const position = state => {
	const p = player(state);
	return p.positionMs + (p.playing ? state.nowMs - p.playingSinceMs : 0);
};

let done = false;
await ready;
console.log(`Connected to obs-websocket at ${host}:${port}`);

// ---- Version and state
const version = await call('GetVersion');
if (version.status) {
	console.log(`CuePlayer does not answer (${version.status.code} ${version.status.comment}): is the plugin loaded?`);
	exit(2);
}
check(version.ok === true && version.api === 1 && typeof version.version === 'string', `GetVersion: api ${version.api}, version ${version.version}`);
const before = await call('GetState');
check(before.ok === true && Array.isArray(before.players) && before.players.length === 1 && before.nowMs > 0,
	'GetState: ok, one Player, nowMs');
const p0 = player(before);
check(typeof p0.id === 'string' && Array.isArray(p0.cues) && 'ready' in p0 && 'onAir' in p0, 'GetState: the Player\'s id, cues, ready, onAir');
const usable = p0.cues.filter(c => c.kind === 'media' && !c.missing);
if (usable.length < 2) {
	console.log('The Scaletta needs two audio or video cues whose files are there.');
	socket.close();
	exit(2);
}
const [a, b] = usable;
console.log(`Test cues: "${a.name}" (${a.id}) and "${b.name}" (${b.id})`);

// ---- Ready, TAKE, events
if (p0.onAir === a.id) {
	await call('Stop'); // So that its TAKE is a change, with its event.
	await sleep(150);
}
if (p0.ready === a.id) {
	await call('Prepare', { id: b.id }); // So that Prepare of a is a change, with its event.
	await sleep(150);
}
let since = Date.now();
check((await call('Prepare', { id: a.id })).ok === true, 'Prepare: ok');
check(!!(await eventAfter(since, p => p.ready === a.id)), 'StateChanged: the first test cue is ready');
since = Date.now();
check((await call('Take', { id: a.id })).ok === true, 'Take with id: ok');
check(!!(await eventAfter(since, p => p.onAir === a.id && p.playing)), 'StateChanged: on air and playing');
check((await call('Take', { id: a.id })).ok === true, 'Take again on the cue on air: ok, nothing to do');
await sleep(800); // The transition, and the media under way.

// ---- The time a client works out
let s1 = await call('GetState');
await sleep(1000);
let s2 = await call('GetState');
const ran = position(s2) - position(s1);
check(Math.abs(ran - (s2.nowMs - s1.nowMs)) < 250, `Position: ${Math.round(ran)} ms played in ${s2.nowMs - s1.nowMs} ms`);
const out = player(s2).outMs;
check(out === 0 || out > player(s2).inMs, `outMs ${out}, after inMs ${player(s2).inMs}`);

// ---- Pause, play, restart
check((await call('PlayPause')).ok === true, 'PlayPause: ok');
s1 = await call('GetState');
check(player(s1).playing === false && !('playingSinceMs' in player(s1)), 'PlayPause: paused, no playingSinceMs');
await sleep(500);
s2 = await call('GetState');
check(Math.abs(position(s2) - position(s1)) < 100, 'Paused: the position stays');
check((await call('PlayPause')).ok === true, 'PlayPause again: ok');
check(player(await call('GetState')).playing === true, 'PlayPause again: playing');
await sleep(500);
check((await call('Restart')).ok === true, 'Restart: ok');
await sleep(300);
s1 = await call('GetState');
check(position(s1) - player(s1).inMs < 1000, `Restart: back near the In point (${Math.round(position(s1) - player(s1).inMs)} ms after it)`);

// ---- Gain and loop of the cue on air
const gain = a.gainDb;
check((await call('SetGain', { db: -6 })).ok === true, 'SetGain db -6: ok');
check(cueIn(await call('GetState'), a.id).gainDb === -6, 'SetGain: the cue has -6 dB');
check((await call('SetGain', { deltaDb: 3 })).ok === true, 'SetGain deltaDb +3: ok');
check(cueIn(await call('GetState'), a.id).gainDb === -3, 'SetGain: the cue has -3 dB');
await call('SetGain', { db: gain });
const end = a.end;
check((await call('SetLoop', { loop: true })).ok === true, 'SetLoop true: ok');
check(player(await call('GetState')).loop === true, 'SetLoop: loop on');
check((await call('SetLoop', { loop: false })).ok === true, 'SetLoop false: ok');
if (end === 'loop') {
	check(player(await call('GetState')).loop === false, 'SetLoop: loop off (the cue had Loop: now Stop)');
	await call('SetLoop', { loop: true });
} else {
	check(cueIn(await call('GetState'), a.id).end === end, `SetLoop false: back to its own end, ${end}`);
}

// ---- Next and previous, and a burst of events
const readyBefore = player(await call('GetState')).ready;
since = Date.now();
for (let i = 0; i < 3; i++) {
	await call('Next');
	await call('Previous');
}
await call('Next');
await sleep(400);
const burst = events.filter(e => e.at >= since && e.type === 'StateChanged');
const gaps = burst.slice(1).map((e, i) => e.at - burst[i].at);
check(burst.length >= 1 && burst.length <= 7, `StateChanged: ${burst.length} event(s) for 7 changes`);
check(gaps.every(g => g >= 80), `StateChanged: at least ~100 ms apart (${gaps.join(', ') || 'one event'})`);
check(player(burst[burst.length - 1].data).ready === player(await call('GetState')).ready, 'StateChanged: the last one carries the last state');
await call('Prepare', { id: readyBefore });

// ---- Errors
const error = async (type, data, code, what) => {
	const r = await call(type, data);
	check(r.ok === false && r.error === code, `${what}: ${r.error}`);
};
await error('Prepare', { id: 'no-such-cue' }, 'unknown-id', 'Prepare of an unknown id');
await error('Take', { id: 'no-such-cue' }, 'unknown-id', 'Take of an unknown id');
await error('Clear', { player: 'no-such-player' }, 'unknown-id', 'Clear of an unknown Player');
await error('Prepare', {}, 'invalid-data', 'Prepare without id');
await error('SetGain', {}, 'invalid-data', 'SetGain without db or deltaDb');
await error('SetGain', { db: 40 }, 'invalid-data', 'SetGain beyond +12 dB');
await error('SetLoop', {}, 'invalid-data', 'SetLoop without loop');
const unknown = await call('NoSuchRequest');
check(!!unknown.status && unknown.status.result === false, `An unknown request: obs-websocket answers ${unknown.status?.code}`);

// ---- Stop, Clear, nothing on air
check((await call('Stop')).ok === true, 'Stop: ok');
check(player(await call('GetState')).onAir === '', 'Stop: nothing on air');
check((await call('Clear')).ok === true, 'Clear with nothing on air: ok, nothing to do');
await error('Restart', {}, 'not-available', 'Restart with nothing on air');
await error('SetGain', { db: 0 }, 'not-available', 'SetGain with nothing on air');

// ---- Back to how it was
if (p0.onAir) await call('Take', { id: p0.onAir });
if (p0.ready) await call('Prepare', { id: p0.ready });
await sleep(300);
const after = player(await call('GetState'));
check(after.onAir === p0.onAir && after.ready === p0.ready && cueIn({ players: [after] }, a.id).gainDb === gain &&
	cueIn({ players: [after] }, a.id).end === end, 'Put back: cue on air, cue ready, gain and loop as they were');

done = true;
socket.close();
console.log(`${failures ? 'FAILED' : 'OK'}: ${failures} failure(s)`);
exit(failures ? 1 : 0);
