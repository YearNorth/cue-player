// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/player-source.hpp"

#include <obs-module.h>

#include <atomic>
#include <cstring>
#include <mutex>

namespace cueplayer::playersource {

namespace {

struct Instance {
	obs_source_t *source = nullptr;
	std::atomic<bool> audio{true};
};

std::mutex mutex;
obs_weak_source_t *transition = nullptr;
std::atomic<uint32_t> width{0};
std::atomic<uint32_t> height{0};

// A strong reference to the transition, or null; the caller releases it.
obs_source_t *currentTransition()
{
	std::lock_guard<std::mutex> lock(mutex);
	return transition ? obs_weak_source_get_source(transition) : nullptr;
}

const char *getName(void *)
{
	return obs_module_text("Source.Name");
}

void *create(obs_data_t *settings, obs_source_t *source)
{
	auto *instance = new Instance;
	instance->source = source;
	instance->audio = obs_data_get_bool(settings, audioSetting);
	return instance;
}

void destroy(void *data)
{
	delete static_cast<Instance *>(data);
}

void update(void *data, obs_data_t *settings)
{
	static_cast<Instance *>(data)->audio = obs_data_get_bool(settings, audioSetting);
}

void getDefaults(obs_data_t *settings)
{
	obs_data_set_default_bool(settings, audioSetting, true);
}

obs_properties_t *getProperties(void *)
{
	obs_properties_t *props = obs_properties_create();
	obs_property_t *audio = obs_properties_add_bool(props, audioSetting, obs_module_text("Source.Audio"));
	obs_property_set_long_description(audio, obs_module_text("Source.Audio.Tip"));
	return props;
}

uint32_t canvasWidth()
{
	obs_video_info video{};
	return obs_get_video_info(&video) ? video.base_width : 0;
}

uint32_t canvasHeight()
{
	obs_video_info video{};
	return obs_get_video_info(&video) ? video.base_height : 0;
}

uint32_t getWidth(void *)
{
	const uint32_t w = width;
	return w ? w : canvasWidth();
}

uint32_t getHeight(void *)
{
	const uint32_t h = height;
	return h ? h : canvasHeight();
}

void videoRender(void *, gs_effect_t *)
{
	if (obs_source_t *t = currentTransition()) {
		obs_source_video_render(t);
		obs_source_release(t);
	}
}

// The transition, and through it the decks, is shown and active when this source is, as a nested
// scene: so the decks play, and their audio is in OBS's audio tree.
void enumActive(void *data, obs_source_enum_proc_t callback, void *param)
{
	auto *instance = static_cast<Instance *>(data);
	if (obs_source_t *t = currentTransition()) {
		callback(instance->source, t, param);
		obs_source_release(t);
	}
}

// The transition's audio as this source's, as a scene gives its only child's (libobs's
// scene_audio_render, without the offsets that several children need).
bool audioRender(void *data, uint64_t *tsOut, obs_source_audio_mix *out, uint32_t mixers, size_t channels,
		 size_t)
{
	auto *instance = static_cast<Instance *>(data);
	obs_source_t *t = currentTransition();
	if (!t)
		return false;
	bool ok = false;
	if (!obs_source_audio_pending(t)) {
		const uint64_t ts = obs_source_get_audio_timestamp(t);
		if (ts) {
			obs_source_audio_mix child{};
			obs_source_get_audio_mix(t, &child);
			const bool audible = instance->audio;
			for (size_t mix = 0; mix < MAX_AUDIO_MIXES; ++mix) {
				if (!(mixers & (1u << mix)))
					continue;
				for (size_t ch = 0; ch < channels; ++ch) {
					float *dst = out->output[mix].data[ch];
					if (!dst)
						continue;
					if (audible && child.output[mix].data[ch])
						std::memcpy(dst, child.output[mix].data[ch], AUDIO_OUTPUT_FRAMES * sizeof(float));
					else
						std::memset(dst, 0, AUDIO_OUTPUT_FRAMES * sizeof(float));
				}
			}
			*tsOut = ts;
			ok = true;
		}
	}
	obs_source_release(t);
	return ok;
}

} // namespace

void registerSource()
{
	obs_source_info info{};
	info.id = id;
	info.type = OBS_SOURCE_TYPE_INPUT;
	// An audio source with its own audio_render, not a composite one: libobs refuses composite
	// sources with OBS_SOURCE_AUDIO, and only audio sources get a channel in OBS's mixer (volume,
	// mute, monitoring). libobs applies the volume after audio_render, and mixes a source that is
	// in more scenes only once.
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_AUDIO | OBS_SOURCE_CUSTOM_DRAW;
	info.get_name = getName;
	info.create = create;
	info.destroy = destroy;
	info.update = update;
	info.get_defaults = getDefaults;
	info.get_properties = getProperties;
	info.get_width = getWidth;
	info.get_height = getHeight;
	info.video_render = videoRender;
	info.enum_active_sources = enumActive;
	info.audio_render = audioRender;
	info.icon_type = OBS_ICON_TYPE_MEDIA;
	obs_register_source(&info);
}

void setTransition(obs_source_t *t)
{
	obs_weak_source_t *weak = t ? obs_source_get_weak_source(t) : nullptr;
	std::lock_guard<std::mutex> lock(mutex);
	obs_weak_source_release(transition);
	transition = weak;
}

void setSize(uint32_t w, uint32_t h)
{
	width = w;
	height = h;
}

} // namespace cueplayer::playersource
