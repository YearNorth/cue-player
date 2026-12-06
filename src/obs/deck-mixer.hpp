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

// The TAKE's audio, mixed as OBS's transitions mix theirs (obs_transition_audio_render): every sample
// of the deck leaving times mix_a(t), of the deck coming times mix_b(t), where t is how far the
// transition is at that sample's time, (sample time − start) / duration, 0 before, 1 after. The
// curves are those of OBS's own transitions (plugins/obs-transitions).
enum class Curve {
	Linear,      // Fade, Cut, Luma Wipe, Stinger in cross fade; any other transition.
	CubicEase,   // Slide, Swipe.
	FadeToColor, // Fade to Color: out to its switch point, in after it.
	StingerFadeOutIn, // Stinger in fade out / fade in: out to its transition point, in after it.
};
struct Crossfade {
	int incoming = -1; // Deck 0 or 1; -1: none (Clear).
	int leaving = -1;  // Deck 0 or 1; -1: none.
	uint64_t startNs = 0; // os_gettime_ns(), as obs_transition_start keeps it.
	uint64_t durationNs = 0; // 0: at once (Cut).
	Curve curve = Curve::Linear;
	float switchPoint = 0.5f;   // FadeToColor: 0 to 1.
	uint64_t pointNs = 0;       // StingerFadeOutIn: its transition point.
};
void setCrossfade(const Crossfade &crossfade);
// A transition with a duration of its own (a Stinger): measured once it runs.
void setCrossfadeDuration(uint64_t durationNs);
// The transition is over: every deck at its full level.
void clearCrossfade();

} // namespace cueplayer::mixer
