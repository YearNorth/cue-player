// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// What CuePlayer tells the other plugins of the suite and the remote controls, EasyMatrix's presets
// and RemoteControl first: the cues by stable id, which one is ready and which one is on air, and
// where the cue on air is. Without OBS, so it is tested on its own; obs/integration.hpp and
// obs/remote.hpp put it behind OBS's proc handler and obs-websocket. See docs/INTEGRATION.md. The
// same shape as TimeManager's.
#pragma once

#include "model/rundown.hpp"

#include <QByteArray>

namespace cueplayer::integration {

// Raised only when a call or a field changes meaning; new fields keep the version.
constexpr int apiVersion = 1;

// The one Player's id and name in the state: one Player for now, a list so more can come.
inline constexpr const char *playerId = "player";

// Where the cue on air is, from the Player, at the moment the state is read.
struct OnAirTime {
	bool playing = false;     // On air and not paused.
	qint64 positionMs = 0;    // Its time in the file (a picture: how long it has been on air).
	qint64 nowWallMs = 0;     // OBS's wall clock when positionMs was read.
	qint64 outMs = 0;         // Where it ends in the file: its Out point or the file's length; 0: not known, or a picture that stays.
};

// {"api":1,"players":[{"id","name","ready","onAir","playing","positionMs","playingSinceMs",
// "inMs","outMs","loop","cues":[{"id","number","name","kind","durationMs","end","gainDb","missing"}…]}]}.
// While the cue plays, positionMs is its In point and playingSinceMs the wall time it would have
// started from it: position now = positionMs + (now − playingSinceMs). Paused, positionMs is where
// it is and there is no playingSinceMs. nowWallMs, when not 0, adds "nowMs", OBS's wall clock then,
// for a client whose clock differs. coarse rounds the times to a quarter of a second: two states
// read moments apart compare equal unless something changed.
QByteArray stateJson(const Rundown &rundown, const OnAirTime &time, qint64 nowWallMs = 0, bool coarse = false);

} // namespace cueplayer::integration
