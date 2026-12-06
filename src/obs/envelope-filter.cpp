// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/envelope-filter.hpp"
#include "obs/deck-mixer.hpp"

#include <obs-module.h>
#include <media-io/audio-io.h>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace cueplayer::envelope {

namespace {

struct Filter {
	std::mutex mutex;
	Envelope envelope;
	uint64_t samples = 0; // Since the count started.
	bool restart = true;
	int deck = 0;
};

const char *getName(void *)
{
	return "CuePlayer envelope";
}

void *create(obs_data_t *, obs_source_t *)
{
	return new Filter;
}

void destroy(void *data)
{
	delete static_cast<Filter *>(data);
}

// 0 to 1 over `length`, as an equal power curve: no dip in loudness in the middle of a crossfade.
float ramp(double at, double length)
{
	if (length <= 0.0 || at >= length)
		return 1.0f;
	if (at <= 0.0)
		return 0.0f;
	const double x = at / length;
	return float(std::sin(x * 1.5707963267948966));
}

obs_audio_data *filterAudio(void *data, obs_audio_data *audio)
{
	auto *f = static_cast<Filter *>(data);
	const double rate = double(audio_output_get_sample_rate(obs_get_audio()));
	Envelope e;
	uint64_t first;
	int deck;
	{
		std::lock_guard<std::mutex> lock(f->mutex);
		if (f->restart) {
			f->samples = 0;
			f->restart = false;
		}
		e = f->envelope;
		deck = f->deck;
		first = f->samples;
		f->samples += audio->frames;
	}
	const size_t channels = audio_output_get_channels(obs_get_audio());
	const double startS = double(e.startMs) / 1000.0;
	const double fadeIn = double(e.fadeInMs) / 1000.0;
	const double fadeOut = double(e.fadeOutMs) / 1000.0;
	const double length = double(e.lengthMs) / 1000.0;
	const double blockEnd = double(first + audio->frames) / rate; // Since the count started.
	const bool constant = (fadeIn <= 0.0 || startS + blockEnd >= fadeIn) &&
			      (fadeOut <= 0.0 || length <= 0.0 || startS + blockEnd < length - fadeOut);
	for (size_t ch = 0; ch < channels && ch < MAX_AV_PLANES; ++ch) {
		auto *samples = reinterpret_cast<float *>(audio->data[ch]);
		if (!samples)
			continue;
		if (constant) {
			if (e.gain != 1.0)
				for (uint32_t i = 0; i < audio->frames; ++i)
					samples[i] *= float(e.gain);
			continue;
		}
		for (uint32_t i = 0; i < audio->frames; ++i) {
			const uint64_t n = first + i;
			const double counted = double(n) / rate;
			const double t = startS + counted;
			float g = float(e.gain) * ramp(t, fadeIn);
			if (fadeOut > 0.0 && length > 0.0)
				g *= ramp(length - t, fadeOut);
			samples[i] *= g;
		}
	}
	// To the CuePlayer source, and nothing on to OBS.
	mixer::push(deck, audio->data, audio->frames, audio->timestamp);
	return nullptr;
}

} // namespace

void registerFilter()
{
	obs_source_info info{};
	info.id = id;
	info.type = OBS_SOURCE_TYPE_FILTER;
	// Private to CuePlayer: never offered in OBS's filter list.
	info.output_flags = OBS_SOURCE_AUDIO | OBS_SOURCE_CAP_DISABLED;
	info.get_name = getName;
	info.create = create;
	info.destroy = destroy;
	info.filter_audio = filterAudio;
	obs_register_source(&info);
}

obs_source_t *attach(obs_source_t *media, int deck)
{
	obs_source_t *filter = obs_source_create_private(id, "CuePlayer envelope", nullptr);
	if (!filter)
		return nullptr;
	if (auto *f = static_cast<Filter *>(obs_obj_get_data(filter))) {
		std::lock_guard<std::mutex> lock(f->mutex);
		f->deck = deck;
	}
	if (media)
		obs_source_filter_add(media, filter);
	return filter;
}

void set(obs_source_t *filter, const Envelope &envelope)
{
	if (!filter)
		return;
	auto *f = static_cast<Filter *>(obs_obj_get_data(filter));
	if (!f)
		return;
	std::lock_guard<std::mutex> lock(f->mutex);
	f->envelope = envelope;
	f->restart = true;
}

} // namespace cueplayer::envelope
