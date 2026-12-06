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
// A deck's timestamps are its media's own: each media on a timeline of its own. Before they are
// summed they are brought onto OBS's clock as libobs does for every source that outputs audio
// (source_output_audio_data in obs-source.c), with its thresholds:
// - TS_SMOOTHING_THRESHOLD: a piece within this much of where the last one ended follows it, no
//   overlap (doubled samples, a crackle) and no hole (a click);
// - MAX_TS_VAR: timestamps within this much of OBS's clock are taken as they are; a jump bigger than
//   this (a seek, a restart) sets the deck's timing again, as does its first piece.
constexpr uint64_t kSmoothingNs = 70'000'000;
constexpr uint64_t kMaxTsVarNs = 2'000'000'000;

struct DeckState {
	bool live = false;
	bool timingSet = false;
	uint64_t timingAdjust = 0; // Added to its timestamps: onto OBS's clock (wraps, as libobs's).
	uint64_t nextRawTs = 0;    // Its own timestamp after the last piece; 0: none yet.
	uint64_t end = 0;          // OBS's timestamp after the last sample it sent.
	uint64_t lastPush = 0;     // os_gettime_ns() when it sent it.
};

uint64_t diff(uint64_t a, uint64_t b)
{
	return a < b ? b - a : a - b;
}

std::mutex mutex;
DeckState decks[2];
std::vector<float> acc[MAX_AUDIO_CHANNELS];
size_t accFrames = 0;
Crossfade crossfade;
bool crossfading = false;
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

// To the nearest sample. Truncated, a piece's length in ns (1024 samples at 48 kHz: 21333333.3 ns,
// kept as 21333333) comes back one sample short (1023.99998): every piece would overlap the last one
// by a sample, a click at every piece, a crackle all along.
uint64_t nsToFrames(uint64_t ns, uint32_t rate)
{
	return (util_mul_div64(ns, uint64_t(rate) * 2, 1000000000ULL) + 1) / 2;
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

// t at a sample's time, as calc_time in obs-source-transition.c.
float transitionTime(uint64_t ts)
{
	if (ts <= crossfade.startNs)
		return 0.0f;
	const uint64_t at = ts - crossfade.startNs;
	if (at >= crossfade.durationNs || crossfade.durationNs == 0)
		return 1.0f;
	return float((long double)at / (long double)crossfade.durationNs);
}

float cubicEaseInOut(float t) // easings.h
{
	if (t < 0.5f)
		return 4.0f * t * t * t;
	const float temp = 2.0f * t - 2.0f;
	return (t - 1.0f) * temp * temp + 1.0f;
}

float lerp(float a, float b, float x)
{
	return (1.0f - x) * a + x * b;
}

float smoothstep(float min, float max, float x) // transition-fade-to-color.c
{
	x = std::clamp((x - min) / (max - min), 0.0f, 1.0f);
	return x * x * (3 - 2 * x);
}

float stingerFade(float t, float mul) // calc_fade in transition-stinger.c
{
	t *= mul;
	return t > 1.0f ? 1.0f : t;
}

// mix_a (the deck leaving) or mix_b (the deck coming) of the transition, at t.
float mixGain(bool coming, float t)
{
	switch (crossfade.curve) {
	case Curve::CubicEase:
		return coming ? cubicEaseInOut(t) : 1.0f - cubicEaseInOut(t);
	case Curve::FadeToColor: {
		const float sp = crossfade.switchPoint;
		return coming ? lerp(0.0f, t, smoothstep(sp, 1.0f, t)) : lerp(1.0f - t, 0.0f, smoothstep(0.0f, sp, t));
	}
	case Curve::StingerFadeOutIn: {
		float point = crossfade.durationNs ? float((long double)crossfade.pointNs / crossfade.durationNs) : 0.5f;
		point = std::clamp(point, 0.001f, 0.999f);
		return coming ? 1.0f - stingerFade(1.0f - t, 1.0f / (1.0f - point)) : 1.0f - stingerFade(t, 1.0f / point);
	}
	case Curve::Linear:
	default:
		return coming ? t : 1.0f - t;
	}
}

} // namespace

void setCrossfade(const Crossfade &x)
{
	std::lock_guard<std::mutex> lock(mutex);
	crossfade = x;
	crossfading = true;
}

void setCrossfadeDuration(uint64_t durationNs)
{
	std::lock_guard<std::mutex> lock(mutex);
	crossfade.durationNs = durationNs;
}

void clearCrossfade()
{
	std::lock_guard<std::mutex> lock(mutex);
	crossfading = false;
}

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
	const uint64_t now = os_gettime_ns();

	// Onto OBS's clock, as source_output_audio_data.
	bool direct = false;
	if (diff(ts, now) < kMaxTsVarNs) {
		deck.timingAdjust = 0;
		deck.timingSet = true;
		direct = true;
	}
	if (!deck.timingSet) {
		deck.timingAdjust = now - ts;
		deck.timingSet = true;
	} else if (deck.nextRawTs) {
		const uint64_t d = diff(deck.nextRawTs, ts);
		if (d > kMaxTsVarNs && !direct)
			deck.timingAdjust = now - ts;
		else if (d < kSmoothingNs)
			ts = deck.nextRawTs;
	}
	deck.nextRawTs = ts + framesToNs(frames, rate);
	ts += deck.timingAdjust;

	if (!accFrames)
		headTs = ts;

	size_t offset = 0;
	size_t skip = 0;
	if (ts >= headTs)
		offset = size_t(nsToFrames(ts - headTs, rate));
	else
		skip = size_t(nsToFrames(headTs - ts, rate)); // Already gone out: the rest only.
	deck.lastPush = now;
	deck.end = std::max(deck.end, ts + framesToNs(frames, rate));
	if (skip < frames) {
		const size_t count = frames - skip;
		const bool coming = crossfade.incoming == index;
		const bool fading = crossfading && (coming || crossfade.leaving == index);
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
			if (!fading) {
				for (size_t i = 0; i < count; ++i)
					out[i] += in[skip + i];
				continue;
			}
			// Sample by sample, as mix_child in obs-source-transition.c.
			for (size_t i = 0; i < count; ++i) {
				const uint64_t at = ts + util_mul_div64(skip + i, 1000000000ULL, rate);
				out[i] += in[skip + i] * mixGain(coming, transitionTime(at));
			}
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
	crossfading = false;
}

} // namespace cueplayer::mixer
