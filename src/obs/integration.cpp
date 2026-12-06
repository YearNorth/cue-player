// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// From TimeManager's obs/integration.cpp: the same calls, for cues.
#include "obs/integration.hpp"
#include "controller/player-controller.hpp"
#include "model/integration.hpp"

#include <obs.h>

#include <QMetaObject>
#include <QPointer>
#include <QThread>

namespace cueplayer::integration {

namespace {

QPointer<PlayerController> target;
QByteArray lastState; // The last state announced, so the signal goes only when it changed.
bool registered = false;

// The cues live on the Qt thread; a call may come from any thread, and waits for its answer.
template<class F> void onCuesThread(F &&f)
{
	PlayerController *controller = target;
	if (!controller)
		return;
	if (QThread::currentThread() == controller->thread())
		f(controller);
	else
		QMetaObject::invokeMethod(
			controller, [controller, &f] { f(controller); }, Qt::BlockingQueuedConnection);
}

void apiCall(void *, calldata_t *call)
{
	calldata_set_int(call, "version", target ? apiVersion : 0);
}

void stateCall(void *, calldata_t *call)
{
	QByteArray json;
	onCuesThread([&json](PlayerController *c) {
		const OnAirTime time = c->onAirTime();
		json = stateJson(c->rundown(), time, time.nowWallMs);
	});
	calldata_set_string(call, "json", json.constData());
}

void prepareCall(void *, calldata_t *call)
{
	const QString id = QString::fromUtf8(calldata_string(call, "id"));
	bool ok = false;
	onCuesThread([&](PlayerController *c) { ok = c->prepareCue(id) == PlayerController::Outcome::Ok; });
	calldata_set_bool(call, "ok", ok);
}

void takeCall(void *, calldata_t *call)
{
	const QString id = QString::fromUtf8(calldata_string(call, "id"));
	bool ok = false;
	onCuesThread([&](PlayerController *c) { ok = c->takeCue(id) == PlayerController::Outcome::Ok; });
	calldata_set_bool(call, "ok", ok);
}

void clearCall(void *, calldata_t *)
{
	// "player": one Player for now, so any or none is it.
	onCuesThread([](PlayerController *c) { c->clear(); });
}

void announce()
{
	if (!target)
		return;
	// Coarse and without OBS's clock: only a real change is announced.
	const QByteArray state = stateJson(target->rundown(), target->onAirTime(), 0, true);
	if (state == lastState)
		return;
	lastState = state;
	calldata_t call = {};
	calldata_set_int(&call, "api", apiVersion);
	signal_handler_signal(obs_get_signal_handler(), "cue_player_changed", &call);
	calldata_free(&call);
}

} // namespace

void install(PlayerController *controller)
{
	target = controller;
	lastState.clear();
	if (!registered) {
		proc_handler_t *procs = obs_get_proc_handler();
		proc_handler_add(procs, "void cue_player_api(out int version)", apiCall, nullptr);
		proc_handler_add(procs, "void cue_player_state(out string json)", stateCall, nullptr);
		proc_handler_add(procs, "void cue_player_prepare(in string id, out bool ok)", prepareCall, nullptr);
		proc_handler_add(procs, "void cue_player_take(in string id, out bool ok)", takeCall, nullptr);
		proc_handler_add(procs, "void cue_player_clear(in string player)", clearCall, nullptr);
		signal_handler_add(obs_get_signal_handler(), "void cue_player_changed(int api)");
		registered = true;
	}
	// Ready, TAKE, Clear, stop, pause, restart, the end of a cue, edited cues: the others hear of it,
	// once per change.
	QObject::connect(controller, &PlayerController::stateChanged, controller, &announce);
}

void uninstall()
{
	target = nullptr;
	lastState.clear();
}

} // namespace cueplayer::integration
