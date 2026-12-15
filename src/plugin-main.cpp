/*
CuePlayer
Copyright (C) 2026 YearNorth

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <QMetaObject>
#include <QPointer>
#include <QFileInfo>
#include <QTimer>

#include <algorithm>
#include <string>
#include <vector>

#include "controller/player-controller.hpp"
#include "obs/envelope-filter.hpp"
#include "obs/integration.hpp"
#include "obs/player-source.hpp"
#include "obs/player.hpp"
#include "obs/remote.hpp"
#include "ui/player-dock.hpp"

OBS_DECLARE_MODULE()
// The locale functions are in obs/locale.cpp: the words are built into the plugin.

MODULE_EXPORT const char *obs_module_name(void)
{
	return "CuePlayer";
}

MODULE_EXPORT const char *obs_module_description(void)
{
	return obs_module_text("CuePlayer.Description");
}

namespace {

using cueplayer::PlayerController;

constexpr const char *kDockId = "yearnorth-cueplayer-dock";
QPointer<PlayerController> controller;
QPointer<cueplayer::Player> player;
QPointer<cueplayer::PlayerDock> dock;
QPointer<QTimer> saveSoon;
bool registered = false;
// Key of the Rundown in the scene collection: it belongs to the show.
constexpr const char *kConfigKey = "cue-player";
// Key of the hotkey bindings, saved with the collection like OBS's own frontend hotkeys.
constexpr const char *kHotkeysKey = "cue-player-hotkeys";

// The commands as OBS hotkeys: Settings → Hotkeys, and Stream Deck through OBS.
struct Command {
	const char *name; // Stable: the saved bindings refer to it.
	const char *textKey;
	void (PlayerController::*run)();
	obs_hotkey_id id = OBS_INVALID_HOTKEY_ID;
};
Command commands[] = {
	{"cue_player.take", "Hotkey.Take", &PlayerController::take},
	{"cue_player.clear", "Hotkey.Clear", &PlayerController::clear},
	{"cue_player.stop", "Hotkey.Stop", &PlayerController::stop},
	{"cue_player.toggle", "Hotkey.Toggle", &PlayerController::togglePause},
	{"cue_player.next", "Hotkey.Next", &PlayerController::selectNext},
	{"cue_player.previous", "Hotkey.Previous", &PlayerController::selectPrevious},
};

void on_hotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !controller)
		return;
	auto *command = static_cast<Command *>(data);
	// OBS calls hotkeys on its own thread: the Rundown lives on the Qt thread.
	QMetaObject::invokeMethod(controller, [command] {
		if (controller)
			(controller->*(command->run))();
	});
}

// The collection's cues as soon as OBS reads its file, before it loads its sources: the CuePlayer
// source tells OBS's Missing Files check about them while it loads, and the Rundown itself is
// loaded only afterwards (on_save_load).
cueplayer::Rundown preloaded;
bool hasPreloaded = false;

void on_preload(obs_data_t *data, bool saving, void *)
{
	if (saving)
		return;
	preloaded = cueplayer::Rundown::fromJson(QByteArray(obs_data_get_string(data, kConfigKey)));
	hasPreloaded = true;
}

std::vector<std::string> missing_files()
{
	std::vector<std::string> files;
	if (hasPreloaded) {
		for (const auto &c : preloaded.cues)
			if (!c.path.isEmpty() && !QFileInfo::exists(c.path)) {
				const std::string path = c.path.toStdString();
				if (std::find(files.begin(), files.end(), path) == files.end())
					files.push_back(path);
			}
	} else if (controller) {
		for (const QString &path : controller->missingFiles())
			files.push_back(path.toStdString());
	}
	return files;
}

void on_save_load(obs_data_t *data, bool saving, void *)
{
	if (!controller)
		return;
	if (saving) {
		obs_data_set_string(data, kConfigKey, controller->rundown().toJson().constData());
		obs_data_t *hotkeys = obs_data_create();
		for (const auto &c : commands) {
			obs_data_array_t *keys = obs_hotkey_save(c.id);
			obs_data_set_array(hotkeys, c.name, keys);
			obs_data_array_release(keys);
		}
		obs_data_set_obj(data, kHotkeysKey, hotkeys);
		obs_data_release(hotkeys);
		return;
	}
	controller->loadRundown(cueplayer::Rundown::fromJson(QByteArray(obs_data_get_string(data, kConfigKey))));
	hasPreloaded = false;
	preloaded = cueplayer::Rundown();
	obs_data_t *hotkeys = obs_data_get_obj(data, kHotkeysKey);
	for (const auto &c : commands) {
		obs_data_array_t *keys = hotkeys ? obs_data_get_array(hotkeys, c.name) : nullptr;
		obs_hotkey_load(c.id, keys);
		obs_data_array_release(keys);
	}
	obs_data_release(hotkeys);
}

void on_frontend_event(enum obs_frontend_event event, void *)
{
	// The outgoing collection's media are let go at CLEANUP, as QuickOverlay and TimeManager do, and
	// its Rundown and hotkeys too: it is saved already. A new collection is not loaded but saved at
	// once, and would otherwise get the outgoing one's cues; one with its own has them back at load.
	if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP) {
		if (saveSoon)
			saveSoon->stop(); // OBS has just saved it, changes included.
		if (controller)
			controller->loadRundown(cueplayer::Rundown()); // Nothing to save: no configurationChanged.
		else if (player)
			player->reset();
		for (const auto &c : commands)
			if (c.id != OBS_INVALID_HOTKEY_ID)
				obs_hotkey_load(c.id, nullptr);
	}
	// The panel's transition, or the Program's (chosen in OBS) with Follow Program.
	const bool transitions = event == OBS_FRONTEND_EVENT_TRANSITION_CHANGED ||
				 event == OBS_FRONTEND_EVENT_TRANSITION_LIST_CHANGED ||
				 event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED ||
				 event == OBS_FRONTEND_EVENT_FINISHED_LOADING;
	if (player && transitions)
		player->followTransition();
	if (dock && transitions)
		dock->refreshTransition();
	if (event == OBS_FRONTEND_EVENT_EXIT) {
		// First: no remote request may reach the panel from now on, while obs-websocket is
		// still loaded (it goes at module unload, maybe before this plugin).
		cueplayer::remote::shutdown(true);
		if (dock)
			dock->shutdown();
		if (player)
			player->shutdown();
		if (saveSoon)
			saveSoon->stop();
		obs_frontend_remove_preload_callback(on_preload, nullptr);
		obs_frontend_remove_save_callback(on_save_load, nullptr);
		obs_frontend_remove_event_callback(on_frontend_event, nullptr);
		registered = false;
	}
}

} // namespace

bool obs_module_load(void)
{
	cueplayer::envelope::registerFilter();
	cueplayer::playersource::registerSource();
	controller = new PlayerController;
	player = new cueplayer::Player(controller);
	controller->setPlayer(player);
	dock = new cueplayer::PlayerDock(controller);
	dock->setPlayer(player);
	if (!obs_frontend_add_dock_by_id(kDockId, obs_module_text("CuePlayer.DockTitle"), dock)) {
		blog(LOG_ERROR, "[cue-player] failed to register dock '%s'", kDockId);
		delete dock;
		delete controller;
		return false;
	}
	for (auto &c : commands)
		c.id = obs_hotkey_register_frontend(c.name, obs_module_text(c.textKey), on_hotkey, &c);
	// Every change is saved with the collection, a moment later so several clicks make one save.
	saveSoon = new QTimer(controller);
	saveSoon->setSingleShot(true);
	saveSoon->setInterval(250);
	QObject::connect(saveSoon, &QTimer::timeout, [] { obs_frontend_save(); });
	QObject::connect(controller, &PlayerController::configurationChanged, saveSoon, [] {
		if (saveSoon)
			saveSoon->start();
	});
	cueplayer::playersource::setMissingFiles(missing_files, [](const std::string &from, const std::string &to) {
		if (controller)
			controller->relinkFile(QString::fromStdString(from), QString::fromStdString(to));
	});
	// For EasyMatrix's presets (docs/INTEGRATION.md); without EasyMatrix no one calls it.
	cueplayer::integration::install(controller);
	// For remote controls on obs-websocket (docs/INTEGRATION.md); registered at post load.
	cueplayer::remote::install(controller);
	obs_frontend_add_preload_callback(on_preload, nullptr);
	obs_frontend_add_save_callback(on_save_load, nullptr);
	obs_frontend_add_event_callback(on_frontend_event, nullptr);
	registered = true;
	blog(LOG_INFO, "[cue-player] %s loaded (built for OBS %s)", CUEPLAYER_VERSION, CUEPLAYER_TESTED_OBS);
	return true;
}

// obs-websocket's vendors are registered only here, once every module is loaded (its header says so).
void obs_module_post_load(void)
{
	cueplayer::remote::registerVendor();
}

void obs_module_unload(void)
{
	cueplayer::remote::shutdown(false); // Normally done at EXIT, with obs-websocket still there.
	if (registered) {
		obs_frontend_remove_preload_callback(on_preload, nullptr);
		obs_frontend_remove_save_callback(on_save_load, nullptr);
		obs_frontend_remove_event_callback(on_frontend_event, nullptr);
		obs_frontend_remove_dock(kDockId);
		registered = false;
	}
	for (auto &c : commands)
		if (c.id != OBS_INVALID_HOTKEY_ID) {
			obs_hotkey_unregister(c.id);
			c.id = OBS_INVALID_HOTKEY_ID;
		}
	cueplayer::integration::uninstall();
	if (player)
		player->shutdown();
	delete dock;
	delete controller;
}
