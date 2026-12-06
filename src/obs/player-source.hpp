// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The "CuePlayer" source: what the operator adds to the scenes (Sources → + → CuePlayer), as
// QuickOverlay's and TimeManager's. It draws the Player's private transition, so the cue on air goes
// wherever the scene goes: OBS's Program, and with EasyMatrix the outputs whose scene contains it.
//
// Unlike those two it carries audio, as a Media Source does: the decks' sound comes out of it
// (deck-mixer.hpp), so it has its own channel in OBS's audio mixer (meter, volume, mute,
// monitoring) and is heard when it is in OBS's mix. The same source in more scenes (Add Existing)
// is one channel; a second CuePlayer source is a second channel with the same sound, as two Media
// Sources of the same file.
//
// It does not declare OBS_SOURCE_CONTROLLABLE_MEDIA: EasyMatrix's TAKE and OBS's media controls
// must not pause or restart the Player behind CuePlayer's back.
#pragma once

#include <obs.h>

#include <functional>
#include <string>
#include <vector>

namespace cueplayer::playersource {

inline constexpr const char *id = "cue_player_source";

void registerSource();
// The transition the sources draw, or null. Held weakly: a source never keeps it alive; the render
// thread may read it while the UI thread changes it. The sources that are shown get the new one as
// an active child, so it is shown and active as a scene's would be.
void setTransition(obs_source_t *transition);
// The Player's size: what the sources report as their own.
void setSize(uint32_t width, uint32_t height);
// The Player's audio, out of every CuePlayer source. From the mixer, on OBS's audio threads.
void outputAudio(const obs_source_audio *audio);

// The cues' files that are missing, for OBS's own Missing Files window (shown when a scene
// collection opens, and from Tools → Missing Files): the first CuePlayer source reports them as a
// Media Source reports its file, and a path chosen there (by hand, or found by "Search Directory")
// comes back through `relink` (old path, new path), on the UI thread.
void setMissingFiles(std::function<std::vector<std::string>()> list,
		     std::function<void(const std::string &, const std::string &)> relink);

} // namespace cueplayer::playersource
