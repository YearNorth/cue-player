// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The "CuePlayer" source: what the operator adds to the scenes (Sources → + → CuePlayer), as
// QuickOverlay's and TimeManager's. It draws the Player's private transition, so the cue on air goes
// wherever the scene goes: OBS's Program, and with EasyMatrix the outputs whose scene contains it.
//
// Unlike those two it carries audio: the transition's, which mixes the two decks. So the source has
// its own channel in OBS's audio mixer, as a media source, and is heard when it is in OBS's mix.
// The same source in more scenes (Add Existing) is one player and one audio.
//
// It does not declare OBS_SOURCE_CONTROLLABLE_MEDIA: EasyMatrix's TAKE and OBS's media controls
// must not pause or restart the Player behind CuePlayer's back.
//
// Prototype: one Player, so no Player to choose in the properties yet.
#pragma once

#include <obs.h>

namespace cueplayer::playersource {

inline constexpr const char *id = "cue_player_source";
// The source's setting: whether it gives the Player's audio (on by default).
inline constexpr const char *audioSetting = "audio";

void registerSource();
// The transition the sources draw and play, or null. Held weakly: a source never keeps it alive;
// the render and audio threads may read it while the UI thread changes it.
void setTransition(obs_source_t *transition);
// The Player's size: what the sources report as their own.
void setSize(uint32_t width, uint32_t height);

} // namespace cueplayer::playersource
