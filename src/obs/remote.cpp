// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/remote.hpp"
#include "controller/player-controller.hpp"
#include "model/integration.hpp"

#include <obs-module.h>

#include <algorithm>
// The only file that includes it: it defines a static proc handler of its own.
#include <obs-websocket-api.h>

#include <QByteArray>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QTimer>

#include <cmath>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>

namespace cueplayer::remote {

namespace {

constexpr const char *kVendor = "CuePlayer";
// Longest wait for OBS's UI thread; then the answer is busy. Short enough for obs-websocket's
// pool to finish at OBS's exit, long enough for a TAKE while OBS loads a scene.
constexpr int kWaitMs = 2000;
// Events: at most one every so often, the last state of a burst of changes.
constexpr int kEventGapMs = 100;

QPointer<PlayerController> target;
obs_websocket_vendor vendor = nullptr;
std::atomic<bool> closing{false};
QPointer<QTimer> eventTimer;
QElapsedTimer lastEvent;
QByteArray lastEventState; // Without OBS's clock: the same state is not sent twice.

// What a request answers: ok, the error code when not, and its own fields.
struct Reply {
	bool ok = true;
	const char *error = nullptr;
	QJsonObject data;
};

Reply fail(const char *error)
{
	Reply r;
	r.ok = false;
	r.error = error;
	return r;
}

// A request on its way to the UI thread. Shared, so a reply that comes after the wait has ended
// writes into memory still alive and nobody reads it.
struct Pending {
	std::mutex mutex;
	std::condition_variable done;
	bool finished = false;
	bool abandoned = false; // The wait ended first: the work must not run any more.
	Reply reply;
};

using Work = std::function<Reply(PlayerController *)>;

// Runs work on the controller's thread and waits for it: never longer than kWaitMs, and not at
// all once OBS is closing.
Reply onCuesThread(Work work)
{
	if (closing)
		return fail("not-available");
	PlayerController *controller = target;
	if (!controller)
		return fail("not-available");
	if (QThread::currentThread() == controller->thread())
		return work(controller);
	auto pending = std::make_shared<Pending>();
	QPointer<PlayerController> guard = controller;
	const bool posted = QMetaObject::invokeMethod(
		controller,
		[pending, guard, work] {
			// The work runs holding the lock: the wait cannot end halfway through it.
			std::lock_guard<std::mutex> lock(pending->mutex);
			if (pending->abandoned)
				return; // Already answered busy or not-available: nothing may be done now.
			pending->reply = guard && !closing ? work(guard) : fail("not-available");
			pending->finished = true;
			pending->done.notify_all();
		},
		Qt::QueuedConnection);
	if (!posted)
		return fail("busy");
	std::unique_lock<std::mutex> lock(pending->mutex);
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kWaitMs);
	// In short steps, so OBS closing ends the wait at once.
	while (!pending->finished && !closing && std::chrono::steady_clock::now() < deadline)
		pending->done.wait_for(lock, std::chrono::milliseconds(50));
	if (pending->finished)
		return pending->reply;
	// Under the lock, so the work has not started: it never will, as the answer says.
	pending->abandoned = true;
	return fail(closing ? "not-available" : "busy");
}

// ---- Reading a request's data (obs-websocket turns its JSON into obs_data) ----

bool has(obs_data_t *data, const char *name, obs_data_type type)
{
	obs_data_item_t *item = obs_data_item_byname(data, name);
	const bool found = item && obs_data_item_gettype(item) == type;
	obs_data_item_release(&item);
	return found;
}

QString idOf(obs_data_t *data)
{
	return has(data, "id", OBS_DATA_STRING) ? QString::fromUtf8(obs_data_get_string(data, "id")) : QString();
}

// ---- Answering ----

void answer(obs_data_t *response, const Reply &reply)
{
	if (!reply.data.isEmpty()) {
		const QByteArray json = QJsonDocument(reply.data).toJson(QJsonDocument::Compact);
		obs_data_t *fields = obs_data_create_from_json(json.constData());
		if (fields) {
			obs_data_apply(response, fields);
			obs_data_release(fields);
		}
	}
	obs_data_set_bool(response, "ok", reply.ok);
	if (!reply.ok)
		obs_data_set_string(response, "error", reply.error);
}

QJsonObject stateObject(const PlayerController *c)
{
	const integration::OnAirTime time = c->onAirTime();
	return QJsonDocument::fromJson(integration::stateJson(c->rundown(), time, time.nowWallMs)).object();
}

Reply outcome(PlayerController::Outcome o)
{
	switch (o) {
	case PlayerController::Outcome::Ok:
		return Reply();
	case PlayerController::Outcome::UnknownId:
		return fail("unknown-id");
	case PlayerController::Outcome::NotAvailable:
		break;
	}
	return fail("not-available");
}

// "player": one Player for now. Absent or its id: that Player; any other: unknown-id.
bool playerOk(obs_data_t *data)
{
	if (!has(data, "player", OBS_DATA_STRING))
		return true;
	const QString player = QString::fromUtf8(obs_data_get_string(data, "player"));
	return player.isEmpty() || player == QLatin1String(integration::playerId);
}

// ---- The requests ----

void getVersion(obs_data_t *, obs_data_t *response, void *)
{
	Reply r;
	r.data = QJsonObject{{"api", integration::apiVersion}, {"version", QStringLiteral(CUEPLAYER_VERSION)}};
	answer(response, r);
}

void getState(obs_data_t *, obs_data_t *response, void *)
{
	answer(response, onCuesThread([](PlayerController *c) {
		       Reply r;
		       r.data = stateObject(c);
		       return r;
	       }));
}

void prepare(obs_data_t *request, obs_data_t *response, void *)
{
	const QString id = idOf(request);
	if (id.isEmpty())
		return answer(response, fail("invalid-data"));
	answer(response, onCuesThread([id](PlayerController *c) { return outcome(c->prepareCue(id)); }));
}

void take(obs_data_t *request, obs_data_t *response, void *)
{
	// With an id: that cue, as EasyMatrix's TAKE. Without: the panel's TAKE, the cue ready.
	const QString id = idOf(request);
	if (has(request, "id", OBS_DATA_STRING) && id.isEmpty())
		return answer(response, fail("invalid-data"));
	answer(response, onCuesThread([id](PlayerController *c) { return outcome(c->takeCue(id)); }));
}

// A request on the Player's cue on air, as the panel's buttons.
void onPlayer(obs_data_t *request, obs_data_t *response, std::function<Reply(PlayerController *)> work)
{
	if (!playerOk(request))
		return answer(response, fail("unknown-id"));
	answer(response, onCuesThread(std::move(work)));
}

void clear(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		c->clear(); // Nothing on air: nothing to do.
		return Reply();
	});
}

void stop(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		c->stop(); // At once, without the transition.
		return Reply();
	});
}

void playPause(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		// As the play/pause button: nothing on air, it is TAKE.
		if (c->rundown().onAir.isEmpty() && !c->canTake())
			return fail("not-available");
		c->togglePause();
		return Reply();
	});
}

void restart(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		if (c->rundown().onAir.isEmpty())
			return fail("not-available");
		c->restart();
		return Reply();
	});
}

void next(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		c->selectNext(); // At the last cue: nothing to do.
		return Reply();
	});
}

void previous(obs_data_t *request, obs_data_t *response, void *)
{
	onPlayer(request, response, [](PlayerController *c) {
		c->selectPrevious();
		return Reply();
	});
}

void setGain(obs_data_t *request, obs_data_t *response, void *)
{
	// db: the gain of the cue on air; deltaDb: added to it. Within -60 to +12, as the Scaletta.
	const bool absolute = has(request, "db", OBS_DATA_NUMBER);
	const bool relative = has(request, "deltaDb", OBS_DATA_NUMBER);
	const double db = obs_data_get_double(request, absolute ? "db" : "deltaDb");
	if (absolute == relative || !std::isfinite(db) || (absolute && (db < -60.0 || db > 12.0)) ||
	    (relative && (db == 0.0 || std::fabs(db) > 72.0)))
		return answer(response, fail("invalid-data"));
	onPlayer(request, response, [db, relative](PlayerController *c) { return outcome(c->setGainOnAir(db, relative)); });
}

void setLoop(obs_data_t *request, obs_data_t *response, void *)
{
	if (!has(request, "loop", OBS_DATA_BOOLEAN))
		return answer(response, fail("invalid-data"));
	const bool loop = obs_data_get_bool(request, "loop");
	onPlayer(request, response, [loop](PlayerController *c) { return outcome(c->setLoopOnAir(loop)); });
}

struct Request {
	const char *name;
	obs_websocket_request_callback_function callback;
};

const Request requests[] = {
	{"GetVersion", getVersion}, {"GetState", getState}, {"Prepare", prepare},   {"Take", take},
	{"Clear", clear},           {"Stop", stop},         {"PlayPause", playPause}, {"Restart", restart},
	{"Next", next},             {"Previous", previous}, {"SetGain", setGain},   {"SetLoop", setLoop},
};

// ---- The event ----

void sendEvent()
{
	if (closing || !vendor || !target)
		return;
	// Coarse and without OBS's clock: the same state is not sent twice.
	const QByteArray state = integration::stateJson(target->rundown(), target->onAirTime(), 0, true);
	if (state == lastEventState)
		return;
	lastEventState = state;
	lastEvent.restart();
	obs_data_t *data = obs_data_create_from_json(QJsonDocument(stateObject(target)).toJson(QJsonDocument::Compact).constData());
	if (!data)
		return;
	obs_websocket_vendor_emit_event(vendor, "StateChanged", data);
	obs_data_release(data);
}

// A change: the event goes at once, or, after one sent less than kEventGapMs ago, with the
// state as it is at the end of the gap.
void scheduleEvent()
{
	if (closing || !vendor || !eventTimer || eventTimer->isActive())
		return;
	const qint64 since = lastEvent.isValid() ? lastEvent.elapsed() : kEventGapMs;
	eventTimer->start(int(std::max<qint64>(0, kEventGapMs - since)));
}

} // namespace

void install(PlayerController *controller)
{
	target = controller;
	closing = false;
	eventTimer = new QTimer(controller);
	eventTimer->setSingleShot(true);
	QObject::connect(eventTimer, &QTimer::timeout, controller, &sendEvent);
	QObject::connect(controller, &PlayerController::stateChanged, controller, &scheduleEvent);
}

void registerVendor()
{
	if (vendor || !target)
		return;
	const unsigned int api = obs_websocket_get_api_version();
	if (api == 0) {
		blog(LOG_INFO, "[cue-player] obs-websocket not available: no remote commands");
		return;
	}
	vendor = obs_websocket_register_vendor(kVendor);
	if (!vendor) {
		blog(LOG_WARNING, "[cue-player] obs-websocket did not register the vendor '%s'", kVendor);
		return;
	}
	int count = 0;
	for (const auto &r : requests)
		if (obs_websocket_vendor_register_request(vendor, r.name, r.callback, nullptr))
			++count;
		else
			blog(LOG_WARNING, "[cue-player] obs-websocket did not register the request '%s'", r.name);
	blog(LOG_INFO, "[cue-player] remote commands on obs-websocket (API %u): vendor '%s', %d requests", api,
	     kVendor, count);
}

void shutdown(bool unregister)
{
	closing = true;
	if (eventTimer)
		eventTimer->stop();
	if (vendor && unregister)
		for (const auto &r : requests)
			obs_websocket_vendor_unregister_request(vendor, r.name);
	// obs-websocket keeps the vendor itself (it has no call to remove it); nothing reaches it any more.
	if (unregister)
		vendor = nullptr;
	target = nullptr;
}

} // namespace cueplayer::remote
