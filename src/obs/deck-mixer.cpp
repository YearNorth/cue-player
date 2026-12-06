// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/deck-mixer.hpp"
#include "obs/player-source.hpp"

#include <media-io/audio-io.h>
#include <util/platform.h>
#include <util/util_uint64.h>

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <vector>

namespace cueplayer::mixer {

namespace {

// A deck that sent nothing for this long no longer holds the mix back: short, as what waits for it
// reaches OBS late, and late audio makes OBS add audio buffering (a delay on the whole mix).
constexpr uint64_t kSilentAfterNs = 50'000'000;
// A media's timestamps wander by a few milliseconds from one piece of audio to the next. Within
// this much the piece is taken as following the last one, as OBS does (TS_SMOOTHING_THRESHOLD):
// placed exactly on its timestamp it would overlap the last piece (doubled samples, a crackle) or
// leave a hole (a click).
constexpr uint64_t kSmoothingNs = 70'000'000;
// Timestamps further than this from the mix start it again (a seek, a restart).
constexpr uint64_t kJumpNs = 1'000'000'000;

struct DeckState {
	bool live = false;
	uint64_t end = 0;      // Timestamp after the last sample it sent.
	uint64_t lastPush = 0; // os_gettime_ns() when it sent it.
	uint64_t nextTs = 0;   // Where the next piece goes when it follows on; 0: none yet.
};

std::mutex mutex;
DeckState decks[2];
std::vector<float> acc[MAX_AUDIO_CHANNELS];
size_t accFrames = 0;
uint64_t headTs = 0; // Timestamp of acc's first sample; 0: empty, no timeline yet.

uint32_t sampleRate()
{
	return audio_output_get_sample_rate(obs_get_audio());
}

size_t channelCount()
{
	return std::min<size_t>(audio_output_get_channels(obs_get_audio()), MAX_AUDIO_CHANNELS);
}

uint64_t framesToNs(uint64_t frames, uint32_t rate)
{
	return util_mul_div64(frames, 1000000000ULL, rate);
}

uint64_t nsToFrames(uint64_t ns, uint32_t rate)
{
	return util_mul_div64(ns, rate, 1000000000ULL);
}

// The first `frames` of the mix go out, at headTs.
void flush(size_t frames)
{
	frames = std::min(frames, accFrames);
	if (!frames)
		return;
	const uint32_t rate = sampleRate();
	const size_t channels = channelCount();
	obs_source_audio audio{};
	for (size_t ch = 0; ch < channels; ++ch)
		audio.data[ch] = reinterpret_cast<const uint8_t *>(acc[ch].data());
	audio.frames = uint32_t(frames);
	audio.speakers = audio_output_get_info(obs_get_audio())->speakers;
	audio.format = AUDIO_FORMAT_FLOAT_PLANAR;
	audio.samples_per_sec = rate;
	audio.timestamp = headTs;
	playersource::outputAudio(&audio);
	for (size_t ch = 0; ch < channels; ++ch)
		acc[ch].erase(acc[ch].begin(), acc[ch].begin() + ptrdiff_t(frames));
	accFrames -= frames;
	headTs += framesToNs(frames, rate);
}

void flushAll()
{
	flush(accFrames);
	if (!accFrames)
		headTs = 0;
}

// Out goes what every deck still sending has sent.
void flushReady(uint64_t now)
{
	if (!accFrames)
		return;
	uint64_t limit = UINT64_MAX;
	for (const DeckState &d : decks)
		if (d.live && d.end && now - d.lastPush < kSilentAfterNs)
			limit = std::min(limit, d.end);
	if (limit == UINT64_MAX) {
		flushAll();
		return;
	}
	if (limit > headTs)
		flush(size_t(nsToFrames(limit - headTs, sampleRate())));
}

} // namespace

void push(int index, uint8_t *const *data, uint32_t frames, uint64_t ts)
{
	if (!data || !frames || index < 0 || index > 1)
		return;
	std::lock_guard<std::mutex> lock(mutex);
	DeckState &deck = decks[index];
	if (!deck.live)
		return;
	const uint32_t rate = sampleRate();
	const size_t channels = channelCount();
	if (deck.nextTs && (ts > deck.nextTs ? ts - deck.nextTs : deck.nextTs - ts) < kSmoothingNs)
		ts = deck.nextTs;
	deck.nextTs = ts + framesToNs(frames, rate);
	const uint64_t accEnd = headTs + framesToNs(accFrames, rate);
	if (headTs && (ts + kJumpNs < headTs || ts > accEnd + kJumpNs))
		flushAll();
	if (!accFrames)
		headTs = ts;

	size_t offset = 0;
	size_t skip = 0;
	if (ts >= headTs)
		offset = size_t(nsToFrames(ts - headTs, rate));
	else
		skip = size_t(nsToFrames(headTs - ts, rate)); // Already gone out: the rest only.
	const uint64_t now = os_gettime_ns();
	deck.lastPush = now;
	deck.end = std::max(deck.end, ts + framesToNs(frames, rate));
	if (skip < frames) {
		const size_t count = frames - skip;
		if (offset + count > accFrames) {
			accFrames = offset + count;
			for (size_t ch = 0; ch < channels; ++ch)
				acc[ch].resize(accFrames, 0.0f);
		}
		for (size_t ch = 0; ch < channels; ++ch) {
			const auto *in = reinterpret_cast<const float *>(data[ch]);
			if (!in)
				continue;
			float *out = acc[ch].data() + offset;
			for (size_t i = 0; i < count; ++i)
				out[i] += in[skip + i];
		}
	}
	flushReady(now);
}

void setLive(int deck, bool live)
{
	std::lock_guard<std::mutex> lock(mutex);
	DeckState &d = decks[deck];
	if (d.live == live)
		return;
	d = DeckState();
	d.live = live;
	flushReady(os_gettime_ns());
}

void pump()
{
	std::lock_guard<std::mutex> lock(mutex);
	flushReady(os_gettime_ns());
}

void reset()
{
	std::lock_guard<std::mutex> lock(mutex);
	for (DeckState &d : decks)
		d = DeckState();
	for (auto &channel : acc)
		channel.clear();
	accFrames = 0;
	headTs = 0;
}

} // namespace cueplayer::mixer
