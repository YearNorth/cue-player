// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The Player's audio, as a media source has it: the decks' sound, mixed, comes out of the
// "CuePlayer" source with obs_source_output_audio. So the source has its own channel in OBS's mixer
// as a Media Source or VLC source does: meter, volume, mute, monitoring, filters, sync offset.
//
// Each deck's envelope filter, the last on its media, hands the audio over here and gives nothing
// back to OBS: to libobs the decks have no sound, so they are never heard twice and never move
// OBS's audio timing (a media reloaded or sought would otherwise add audio buffering to everything).
// The two decks are summed on their own timestamps (both on OBS's clock): one deck alone goes out as
// it comes; during a crossfade the mix goes out as far as both have sent. A deck that sends nothing
// (paused, a picture, a file without sound) stops counting after a moment.
#pragma once

#include <obs.h>

namespace cueplayer::mixer {

// Deck 0 (A) or 1 (B): its audio, in OBS's format (float planar, OBS's rate and channels), on
// OBS's audio threads.
void push(int deck, uint8_t *const *data, uint32_t frames, uint64_t timestamp);
// Whether the deck is heard: on air, or leaving during a transition.
void setLive(int deck, bool live);
// At every tick of the UI thread: what waits for a deck that stopped sending goes out.
void pump();
// Nothing waiting, nothing live.
void reset();

} // namespace cueplayer::mixer
