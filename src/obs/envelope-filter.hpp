// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The cue's gain and audio fades, sample-accurate: a private audio filter on each deck's media
// source. It counts the samples that went through since the cue started (or was sought), so a fade
// has no steps, as obs_source_set_volume at every tick would have.
//
// The UI thread sets the envelope with set(); OBS's audio thread reads it in filter_audio. A paused
// media sends no audio, so the count stops with it.
#pragma once

#include <obs.h>

#include <cstdint>

namespace cueplayer::envelope {

inline constexpr const char *id = "cue_player_envelope";

struct Envelope {
	double gain = 1.0;        // Linear.
	int64_t startMs = 0;      // Where in the cue (from its In point) the count starts.
	int64_t lengthMs = 0;     // From In to Out; 0: unknown, no fade out.
	int64_t fadeInMs = 0;
	int64_t fadeOutMs = 0;
	int64_t takeMs = 0;       // The TAKE's crossfade: in over this long from the start of the count.
};

void registerFilter();
// A new private filter, added last to `media`, for deck 0 or 1. The filtered audio goes to the
// Player's mixer (deck-mixer.hpp) and not on to OBS. The caller keeps the reference.
obs_source_t *attach(obs_source_t *media, int deck);
// The envelope from now on: the count starts again at `startMs`.
void set(obs_source_t *filter, const Envelope &envelope);
// The TAKE's crossfade on the deck leaving: down to silence over `ms` from now (0: at once).
void fadeAway(obs_source_t *filter, int64_t ms);

} // namespace cueplayer::envelope
