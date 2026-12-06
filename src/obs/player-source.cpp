// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/player-source.hpp"

#include <obs-module.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <vector>

namespace cueplayer::playersource {

namespace {

std::mutex mutex; // The transition and the list of sources.
obs_weak_source_t *transition = nullptr;
std::vector<obs_source_t *> sources; // Not owned: each is in the list from create to destroy.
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

void *create(obs_data_t *, obs_source_t *source)
{
	std::lock_guard<std::mutex> lock(mutex);
	sources.push_back(source);
	return source;
}

void destroy(void *data)
{
	std::lock_guard<std::mutex> lock(mutex);
	sources.erase(std::remove(sources.begin(), sources.end(), static_cast<obs_source_t *>(data)), sources.end());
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
// scene: so FlyingLayers and the like see the decks as layers on screen.
void enumActive(void *data, obs_source_enum_proc_t callback, void *param)
{
	auto *source = static_cast<obs_source_t *>(data);
	if (obs_source_t *t = currentTransition()) {
		callback(source, t, param);
		obs_source_release(t);
	}
}

} // namespace

void registerSource()
{
	obs_source_info info{};
	info.id = id;
	info.type = OBS_SOURCE_TYPE_INPUT;
	// An audio source fed with obs_source_output_audio, as a media source: libobs gives it a
	// channel in the mixer, with its meter, volume and monitoring (a source that renders its audio
	// itself has none of the last two). Not composite: libobs refuses composite audio sources.
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_AUDIO | OBS_SOURCE_CUSTOM_DRAW;
	info.get_name = getName;
	info.create = create;
	info.destroy = destroy;
	info.get_width = getWidth;
	info.get_height = getHeight;
	info.video_render = videoRender;
	info.enum_active_sources = enumActive;
	info.icon_type = OBS_ICON_TYPE_MEDIA;
	obs_register_source(&info);
}

void setTransition(obs_source_t *t)
{
	obs_weak_source_t *weak = t ? obs_source_get_weak_source(t) : nullptr;
	obs_source_t *old = nullptr;
	std::vector<obs_source_t *> shown;
	{
		std::lock_guard<std::mutex> lock(mutex);
		old = transition ? obs_weak_source_get_source(transition) : nullptr;
		obs_weak_source_release(transition);
		transition = weak;
		for (obs_source_t *s : sources)
			if (obs_source_t *ref = obs_source_get_ref(s))
				shown.push_back(ref);
	}
	// libobs read the active tree when a source was shown: the new transition takes the old one's
	// place in it, as a scene does with an item added or removed.
	for (obs_source_t *s : shown) {
		if (obs_source_active(s) || obs_source_showing(s)) {
			if (t)
				obs_source_add_active_child(s, t);
			if (old && old != t)
				obs_source_remove_active_child(s, old);
		}
		obs_source_release(s);
	}
	obs_source_release(old);
}

void setSize(uint32_t w, uint32_t h)
{
	width = w;
	height = h;
}

void outputAudio(const obs_source_audio *audio)
{
	std::lock_guard<std::mutex> lock(mutex);
	for (obs_source_t *s : sources)
		obs_source_output_audio(s, audio);
}

} // namespace cueplayer::playersource
