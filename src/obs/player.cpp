// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "obs/player.hpp"
#include "obs/deck-mixer.hpp"
#include "obs/envelope-filter.hpp"
#include "obs/player-source.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace cueplayer {

namespace {
constexpr const char *transitionName = "CuePlayer transition";

uint32_t canvasWidth()
{
	obs_video_info video{};
	return obs_get_video_info(&video) ? video.base_width : 1920;
}

uint32_t canvasHeight()
{
	obs_video_info video{};
	return obs_get_video_info(&video) ? video.base_height : 1080;
}
} // namespace

Player::Player(QObject *parent) : QObject(parent)
{
	// Arming, the end of a cue and the end of a private transition (which never ends by itself:
	// libobs waits for its audio) are read from OBS at every tick.
	tick_.setInterval(15);
	connect(&tick_, &QTimer::timeout, this, &Player::tick);
}

Player::~Player()
{
	shutdown();
}

bool Player::ensure()
{
	if (transition_)
		return true;
	transition_ = makeTransition();
	if (!transition_)
		return false;
	empty_ = obs_scene_create_private("CuePlayer (empty)");
	a_.scene = obs_scene_create_private("CuePlayer A");
	b_.scene = obs_scene_create_private("CuePlayer B");
	obs_transition_set_size(transition_, canvasWidth(), canvasHeight());
	destination_ = obs_scene_get_source(empty_);
	obs_transition_set(transition_, destination_);
	playersource::setTransition(transition_);
	tick_.start();
	return true;
}

obs_source_t *Player::wantedOrigin() const
{
	if (!transitionName_.isEmpty()) {
		obs_frontend_source_list list = {};
		obs_frontend_get_transitions(&list);
		obs_source_t *found = nullptr;
		for (size_t i = 0; i < list.sources.num; ++i)
			if (!found && QString::fromUtf8(obs_source_get_name(list.sources.array[i])) == transitionName_)
				found = obs_source_get_ref(list.sources.array[i]);
		obs_frontend_source_list_free(&list);
		if (found)
			return found;
		// Deleted in OBS: the Program's meanwhile, the choice kept for when it is back.
	}
	return obs_frontend_get_current_transition();
}

obs_source_t *Player::makeTransition()
{
	// As QuickOverlay and EasyMatrix: a private copy of the user's transition, settings included.
	unwatchOrigin();
	obs_source_t *t = nullptr;
	if (obs_source_t *user = wantedOrigin()) {
		t = obs_source_duplicate(user, transitionName, true);
		if (t == user) { // Not duplicable: it comes back as itself, and is OBS's own.
			obs_source_release(t);
			t = nullptr;
		}
		if (t) {
			origin_ = obs_source_get_weak_source(user);
			signal_handler_connect(obs_source_get_signal_handler(user), "update", originUpdated, this);
			blog(LOG_INFO, "[cue-player] transition: %s (%s)", obs_source_get_name(user), obs_source_get_id(user));
		}
		obs_source_release(user);
	}
	if (!t && obs_source_get_display_name("fade_transition")) {
		t = obs_source_create_private("fade_transition", transitionName, nullptr);
		blog(LOG_INFO, "[cue-player] transition: Fade");
	}
	if (t && obs_source_get_type(t) != OBS_SOURCE_TYPE_TRANSITION) {
		obs_source_release(t);
		t = nullptr;
	}
	if (!t)
		blog(LOG_WARNING, "[cue-player] no transition available");
	return t;
}

void Player::unwatchOrigin()
{
	if (!origin_)
		return;
	if (obs_source_t *user = obs_weak_source_get_source(origin_)) {
		signal_handler_disconnect(obs_source_get_signal_handler(user), "update", originUpdated, this);
		obs_source_release(user);
	}
	obs_weak_source_release(origin_);
	origin_ = nullptr;
}

void Player::originUpdated(void *data, calldata_t *)
{
	auto *self = static_cast<Player *>(data);
	QMetaObject::invokeMethod(self, [self] { self->mirrorOrigin(); }, Qt::QueuedConnection);
}

void Player::mirrorOrigin()
{
	if (!transition_ || !origin_)
		return;
	obs_source_t *user = obs_weak_source_get_source(origin_);
	if (!user)
		return;
	obs_data_t *settings = obs_source_get_settings(user);
	obs_source_reset_settings(transition_, settings);
	obs_data_release(settings);
	obs_source_release(user);
}

void Player::setTransitionName(const QString &name)
{
	transitionName_ = name;
	followTransition();
}

void Player::followTransition()
{
	if (!transition_)
		return;
	if (transitioning_) {
		swapPending_ = true;
		return;
	}
	swapPending_ = false;
	if (obs_source_t *wanted = wantedOrigin()) {
		obs_weak_source_t *weak = obs_source_get_weak_source(wanted);
		const bool same = origin_ && weak == origin_;
		obs_weak_source_release(weak);
		obs_source_release(wanted);
		if (same)
			return;
	}
	obs_source_t *t = makeTransition();
	if (!t)
		return;
	obs_transition_set_size(t, canvasWidth(), canvasHeight());
	obs_transition_set(t, destination_);
	obs_source_t *old = transition_;
	transition_ = t;
	playersource::setTransition(transition_);
	obs_transition_clear(old);
	obs_source_release(old);
}

Player::Deck *Player::deckOf(obs_source_t *sceneSource)
{
	if (a_.scene && obs_scene_get_source(a_.scene) == sceneSource)
		return &a_;
	if (b_.scene && obs_scene_get_source(b_.scene) == sceneSource)
		return &b_;
	return nullptr;
}

Player::Deck *Player::onAirDeck()
{
	return deckOf(destination_);
}

Player::Deck &Player::freeDeck()
{
	if (Deck *onAir = onAirDeck())
		return onAir == &a_ ? b_ : a_;
	// Nothing on air (after a Clear or Stop): the deck that holds the cue ready, preloaded while the
	// other one was on air, so its TAKE starts without waiting.
	const bool aHeld = a_.loaded && &a_ != leaving_;
	const bool bHeld = b_.loaded && &b_ != leaving_;
	return bHeld && !aHeld ? b_ : a_;
}

void Player::dropMedia(Deck &deck)
{
	if (deck.item)
		obs_sceneitem_remove(deck.item);
	deck.item = nullptr;
	if (deck.media && deck.filter)
		obs_source_filter_remove(deck.media, deck.filter);
	obs_source_release(deck.filter);
	obs_source_release(deck.media);
	deck.filter = nullptr;
	deck.media = nullptr;
	deck.path.clear();
}

uint64_t Player::clockMs(const Deck &deck)
{
	if (!deck.clockStart)
		return 0;
	const uint64_t end = deck.clockPausedAt ? deck.clockPausedAt : os_gettime_ns();
	return end > deck.clockStart ? (end - deck.clockStart) / 1000000 : 0;
}

void Player::load(Deck &deck, const Cue &cue)
{
	// A picture in OBS's Image source, anything else in its Media Source; the deck changes source
	// when the cue's kind does.
	const bool image = cue.isImage();
	const char *kind = image ? "image_source" : "ffmpeg_source";
	if (deck.media && std::strcmp(obs_source_get_id(deck.media), kind) != 0)
		dropMedia(deck);
	obs_data_t *settings = obs_data_create();
	if (image) {
		obs_data_set_string(settings, "file", cue.path.toUtf8().constData());
		obs_data_set_bool(settings, "unload", false);
	}
	obs_data_set_bool(settings, "is_local_file", true);
	obs_data_set_string(settings, "local_file", cue.path.toUtf8().constData());
	obs_data_set_bool(settings, "looping", false);
	// CuePlayer starts and stops the media itself: not OBS when the scene is shown or hidden.
	obs_data_set_bool(settings, "restart_on_activate", false);
	obs_data_set_bool(settings, "close_when_inactive", false);
	obs_data_set_bool(settings, "clear_on_media_end", false);
	obs_data_set_bool(settings, "hw_decode", true);
	if (!deck.media) {
		const QByteArray name = deck.scene == a_.scene ? "CuePlayer deck A" : "CuePlayer deck B";
		deck.media = obs_source_create_private(kind, name.constData(), settings);
		if (deck.media) {
			deck.item = obs_scene_add(deck.scene, deck.media);
			// Heard only through the CuePlayer source (deck-mixer.hpp), never on its own.
			if (!image) {
				deck.filter = envelope::attach(deck.media, indexOf(deck));
				obs_source_set_audio_mixers(deck.media, 0);
			}
		}
	} else if (!image && deck.path == cue.path) {
		// The same file: OBS keeps it as it is, stopped; it starts again from the top.
		obs_source_media_restart(deck.media);
	} else {
		obs_source_update(deck.media, settings);
	}
	deck.path = cue.path;
	obs_data_release(settings);
	deck.cue = cue;
	deck.loaded = deck.media != nullptr;
	deck.image = image;
	deck.armed = image; // A picture is ready at once.
	deck.clockStart = 0;
	deck.clockPausedAt = 0;
	deck.playOnArm = false;
	deck.ended = false;
	deck.repaused = false;
	deck.seeking = false;
	deck.stillAt = -1;
	deck.durationSent = false;
	fit(deck);
	blog(LOG_INFO, "[cue-player] loaded cue %s: %s", cue.number.toUtf8().constData(), cue.path.toUtf8().constData());
}

int Player::indexOf(const Deck &deck) const
{
	return &deck == &a_ ? 0 : 1;
}

void Player::updateLive()
{
	const Deck *onAir = const_cast<Player *>(this)->onAirDeck();
	for (const Deck *d : {&a_, &b_})
		mixer::setLive(indexOf(*d), d->loaded && (d == onAir || d == leaving_));
}

mixer::Crossfade Player::crossfadeFor(Deck *leaving, Deck *coming, uint64_t startNs, uint32_t ms) const
{
	mixer::Crossfade x;
	x.leaving = leaving ? indexOf(*leaving) : -1;
	x.incoming = coming ? indexOf(*coming) : -1;
	x.startNs = startNs;
	x.durationNs = uint64_t(ms) * 1000000ULL;
	// The curve of the transition's own audio_render (plugins/obs-transitions); linear, as Fade, for
	// any other.
	const char *kind = obs_source_get_id(transition_);
	obs_data_t *settings = obs_source_get_settings(transition_);
	if (std::strcmp(kind, "slide_transition") == 0 || std::strcmp(kind, "swipe_transition") == 0) {
		x.curve = mixer::Curve::CubicEase;
	} else if (std::strcmp(kind, "fade_to_color_transition") == 0) {
		x.curve = mixer::Curve::FadeToColor;
		x.switchPoint = float(obs_data_get_int(settings, "switch_point")) / 100.0f;
	} else if (std::strcmp(kind, "obs_stinger_transition") == 0 && obs_data_get_int(settings, "audio_fade_style") == 0) {
		x.curve = mixer::Curve::StingerFadeOutIn;
		const int64_t point = obs_data_get_int(settings, "transition_point");
		if (obs_data_get_int(settings, "tp_type") == 1) { // In frames of the stinger: at OBS's frame rate.
			obs_video_info ovi{};
			if (obs_get_video_info(&ovi) && ovi.fps_num)
				x.pointNs = uint64_t(point) * 1000000000ULL * ovi.fps_den / ovi.fps_num;
		} else {
			x.pointNs = uint64_t(point) * 1000000ULL;
		}
	}
	obs_data_release(settings);
	return x;
}

void Player::unload(Deck &deck)
{
	if (deck.media && deck.loaded)
		obs_source_media_stop(deck.media);
	mixer::setLive(indexOf(deck), false);
	deck.loaded = false;
	deck.armed = false;
	deck.playOnArm = false;
	deck.ended = false;
	deck.cue = Cue();
}

void Player::fit(Deck &deck)
{
	if (!deck.item)
		return;
	// Fit: the whole picture inside the Player, centred. As a scene item's bounds, so FlyingLayers
	// sees the layer as it is.
	vec2 pos;
	vec2_set(&pos, 0.0f, 0.0f);
	vec2 bounds;
	vec2_set(&bounds, float(canvasWidth()), float(canvasHeight()));
	obs_sceneitem_set_pos(deck.item, &pos);
	obs_sceneitem_set_bounds_type(deck.item, OBS_BOUNDS_SCALE_INNER);
	obs_sceneitem_set_bounds_alignment(deck.item, OBS_ALIGN_CENTER);
	obs_sceneitem_set_bounds(deck.item, &bounds);
}

void Player::startEnvelope(Deck &deck, qint64 fromMs)
{
	const qint64 duration = deck.media ? obs_source_media_get_duration(deck.media) : 0;
	const qint64 out = deck.cue.outMs > 0 ? deck.cue.outMs : duration;
	envelope::Envelope e;
	e.gain = std::pow(10.0, deck.cue.gainDb / 20.0);
	e.startMs = fromMs;
	e.lengthMs = out > deck.cue.inMs ? out - deck.cue.inMs : 0;
	e.fadeInMs = deck.cue.fadeInMs;
	e.fadeOutMs = deck.cue.fadeOutMs;
	envelope::set(deck.filter, e);
}

void Player::prepare(const Cue &cue)
{
	if (!ensure())
		return;
	if (transitioning_) {
		pending_ = cue;
		hasPending_ = true;
		return;
	}
	Deck &deck = freeDeck();
	if (deck.loaded && deck.cue.id == cue.id && deck.cue.path == cue.path) {
		const bool moved = deck.cue.inMs != cue.inMs;
		deck.cue = cue;
		if (moved && deck.armed) {
			obs_source_media_set_time(deck.media, cue.inMs);
			deck.armedAt = os_gettime_ns(); // Its time jumps: not a media playing on.
			deck.stillAt = -1;
		}
		return;
	}
	load(deck, cue);
}

void Player::take(const Cue &cue)
{
	if (!ensure())
		return;
	// A TAKE during a transition: the last one ends at once (libobs would do the same).
	if (transitioning_) {
		obs_transition_set(transition_, destination_);
		transitioning_ = false;
		if (leaving_)
			unload(*leaving_);
		leaving_ = nullptr;
		updateLive();
	}
	hasPending_ = false;
	if (Deck *now = onAirDeck(); now && now->cue.id == cue.id) {
		restart(); // The cue on air again: from its In point.
		return;
	}
	Deck &deck = freeDeck();
	if (!deck.loaded || deck.cue.id != cue.id)
		load(deck, cue);
	deck.cue = cue;
	deck.ended = false;
	if (deck.image) {
		deck.clockStart = os_gettime_ns();
		deck.clockPausedAt = 0;
	} else if (deck.armed) {
		startEnvelope(deck, 0);
		obs_source_media_play_pause(deck.media, false);
	} else {
		deck.playOnArm = true;
	}
	transitionTo(obs_scene_get_source(deck.scene));
}

void Player::clear()
{
	if (!transition_ || !onAirDeck())
		return;
	transitionTo(obs_scene_get_source(empty_));
}

void Player::stop()
{
	if (!transition_)
		return;
	Deck *now = onAirDeck();
	obs_transition_set(transition_, obs_scene_get_source(empty_));
	transitioning_ = false;
	if (now)
		unload(*now);
	if (leaving_)
		unload(*leaving_);
	leaving_ = nullptr;
	destination_ = obs_scene_get_source(empty_);
	if (hasPending_) {
		hasPending_ = false;
		prepare(pending_);
	}
}

void Player::togglePause()
{
	Deck *d = onAirDeck();
	if (!d || !d->loaded)
		return;
	if (d->image) { // Its clock stops and goes on: the time it stays on air.
		const uint64_t now = os_gettime_ns();
		if (d->clockPausedAt) {
			d->clockStart += now - d->clockPausedAt;
			d->clockPausedAt = 0;
		} else {
			d->clockPausedAt = now;
		}
		return;
	}
	const bool playing = obs_source_media_get_state(d->media) == OBS_MEDIA_STATE_PLAYING;
	obs_source_media_play_pause(d->media, playing);
}

void Player::hold()
{
	Deck *d = onAirDeck();
	if (d && d->loaded && d->image) {
		if (!d->clockPausedAt)
			d->clockPausedAt = os_gettime_ns();
		return;
	}
	if (d && d->loaded && obs_source_media_get_state(d->media) == OBS_MEDIA_STATE_PLAYING)
		obs_source_media_play_pause(d->media, true);
}

void Player::restart()
{
	Deck *d = onAirDeck();
	if (!d || !d->loaded)
		return;
	d->ended = false;
	if (d->image) {
		d->clockStart = os_gettime_ns();
		d->clockPausedAt = 0;
		return;
	}
	obs_source_media_set_time(d->media, d->cue.inMs);
	d->seeking = true;
	startEnvelope(*d, 0);
	const obs_media_state state = obs_source_media_get_state(d->media);
	if (state == OBS_MEDIA_STATE_ENDED || state == OBS_MEDIA_STATE_STOPPED) {
		// Ended: started again, and armed again on the In point as when it was loaded.
		d->armed = false;
		d->playOnArm = true;
		obs_source_media_restart(d->media);
	} else if (state != OBS_MEDIA_STATE_PLAYING) {
		obs_source_media_play_pause(d->media, false);
	}
}

void Player::updateOnAir(const Cue &cue)
{
	Deck *d = onAirDeck();
	if (!d || d->cue.id != cue.id)
		return;
	d->cue = cue;
	startEnvelope(*d, qMax<qint64>(0, elapsedMs()));
}

void Player::transitionTo(obs_source_t *destination)
{
	// OBS's transition duration, read at every TAKE, as the rest of the suite.
	const uint32_t ms = uint32_t(qMax(0, obs_frontend_get_transition_duration()));
	Deck *leaving = onAirDeck();
	leaving_ = leaving && deckOf(destination) != leaving ? leaving : nullptr;
	destination_ = destination;
	const uint64_t start = os_gettime_ns();
	if (ms == 0 || !obs_transition_start(transition_, OBS_TRANSITION_MODE_AUTO, ms, destination)) {
		obs_transition_set(transition_, destination);
		transitioning_ = false;
		mixer::clearCrossfade();
		if (leaving_)
			unload(*leaving_);
		leaving_ = nullptr;
		updateLive();
		return;
	}
	transitionStart_ = start;
	durationMeasured_ = !obs_transition_fixed(transition_);
	mixer::setCrossfade(crossfadeFor(leaving_, deckOf(destination), start, ms));
	transitioning_ = true;
	updateLive();
	Q_EMIT transitionStarted();
}

float Player::progress() const
{
	return transitioning_ && transition_ ? qBound(0.0f, obs_transition_get_time(transition_), 1.0f) : -1.0f;
}

qint64 Player::elapsedMs() const
{
	auto *self = const_cast<Player *>(this);
	Deck *d = self->onAirDeck();
	if (!d || !d->loaded)
		return -1;
	if (d->image)
		return qint64(clockMs(*d));
	return qMax<qint64>(0, obs_source_media_get_time(d->media) - d->cue.inMs);
}

qint64 Player::remainingMs() const
{
	auto *self = const_cast<Player *>(this);
	Deck *d = self->onAirDeck();
	if (!d || !d->loaded)
		return -1;
	if (d->image) // Only with an Out point: without, it stays.
		return d->cue.outMs > 0 ? qMax<qint64>(0, d->cue.outMs - qint64(clockMs(*d))) : -1;
	const qint64 duration = obs_source_media_get_duration(d->media);
	const qint64 out = d->cue.outMs > 0 ? d->cue.outMs : duration;
	if (out <= 0)
		return -1;
	return qMax<qint64>(0, out - obs_source_media_get_time(d->media));
}

bool Player::paused() const
{
	auto *self = const_cast<Player *>(this);
	Deck *d = self->onAirDeck();
	if (d && d->loaded && d->image)
		return d->clockPausedAt != 0;
	return d && d->loaded && obs_source_media_get_state(d->media) == OBS_MEDIA_STATE_PAUSED;
}

qint64 Player::durationMs(const QString &cueId) const
{
	for (const Deck *d : {&a_, &b_})
		if (d->loaded && !d->image && d->cue.id == cueId && d->media) {
			const qint64 ms = obs_source_media_get_duration(d->media);
			return ms > 0 ? ms : -1;
		}
	return -1;
}

void Player::tick()
{
	mixer::pump();

	// Only once armed: obs_source_update() changes the file at the next video tick, and until
	// then a reused deck still gives the length of the file it had.
	for (Deck *d : {&a_, &b_})
		if (d->loaded && d->armed && !d->image && !d->durationSent) {
			const int64_t ms = obs_source_media_get_duration(d->media);
			if (ms > 0) {
				d->durationSent = true;
				Q_EMIT durationKnown(d->cue.id, ms);
			}
		}

	// Arming: a media just loaded plays as soon as it opens; it is paused on its In point then.
	for (Deck *d : {&a_, &b_}) {
		if (!d->loaded || d->armed || d->image)
			continue;
		if (obs_source_media_get_state(d->media) != OBS_MEDIA_STATE_PLAYING)
			continue;
		if (d->cue.inMs > 0)
			obs_source_media_set_time(d->media, d->cue.inMs);
		const bool plays = d->playOnArm;
		if (d->playOnArm) {
			d->playOnArm = false;
			startEnvelope(*d, 0);
		} else {
			obs_source_media_play_pause(d->media, true);
		}
		d->armed = true;
		d->armedAt = os_gettime_ns();
		blog(LOG_INFO, "[cue-player] armed cue %s%s", d->cue.number.toUtf8().constData(),
		     plays ? " (on air)" : " (paused on its In point)");
	}
	// A ready deck stays still. ffmpeg_source can lose a pause asked just as its media starts: the
	// media thread, still opening the file, clears it (mp_media_reset in OBS's media-playback) while
	// the source's state already says paused, and the cue plays on unseen to the end of its file. So
	// its time is watched as well as its state: a ready media that plays, or whose time moves, is
	// paused again on its In point.
	for (Deck *d : {&a_, &b_}) {
		if (!d->loaded || !d->armed || d->image || d == onAirDeck() || d == leaving_) {
			d->stillAt = -1;
			continue;
		}
		const uint64_t now = os_gettime_ns();
		if (now - d->armedAt < 500'000'000) { // OBS's media state follows the pause a moment later.
			d->stillAt = -1;
			continue;
		}
		const bool playing = obs_source_media_get_state(d->media) == OBS_MEDIA_STATE_PLAYING;
		bool moving = false;
		if (d->stillAt < 0 || now - d->stillSince >= 300'000'000) {
			const int64_t at = obs_source_media_get_time(d->media);
			moving = d->stillAt >= 0 && std::llabs(at - d->stillAt) > 100;
			d->stillAt = at;
			d->stillSince = now;
		}
		if (!playing && !moving)
			continue;
		obs_source_media_play_pause(d->media, true);
		obs_source_media_set_time(d->media, d->cue.inMs);
		d->armedAt = now; // The pause and the seek are applied a moment later.
		d->stillAt = -1;
		if (!d->repaused)
			blog(LOG_INFO, "[cue-player] cue %s ready was playing: paused again on its In point",
			     d->cue.number.toUtf8().constData());
		d->repaused = true;
	}

	// A transition with a duration of its own (a Stinger): measured as soon as it runs, from how far
	// it is at OBS's video time, as obs_transition_get_time reckons it.
	if (transitioning_ && transition_ && !durationMeasured_) {
		const float t = obs_transition_get_time(transition_);
		const uint64_t now = obs_get_video_frame_time();
		if (t > 0.0f && t < 1.0f && now > transitionStart_) {
			mixer::setCrossfadeDuration(uint64_t(double(now - transitionStart_) / double(t)));
			durationMeasured_ = true;
		}
	}

	// The end of a transition: the destination alone, the deck that left is free again.
	if (transitioning_ && transition_ && obs_transition_get_time(transition_) >= 1.0f) {
		obs_transition_set(transition_, destination_);
		transitioning_ = false;
		mixer::clearCrossfade();
		if (leaving_)
			unload(*leaving_);
		leaving_ = nullptr;
		updateLive();
		if (hasPending_) {
			hasPending_ = false;
			prepare(pending_);
		}
		if (swapPending_)
			followTransition();
	}

	// Paused or playing, once OBS has applied it: the others hear of it then.
	if (const bool p = paused(); p != lastPaused_) {
		lastPaused_ = p;
		Q_EMIT pausedChanged();
	}

	// The end of the cue on air: its Out point or the end of its file.
	Deck *d = onAirDeck();
	if (d && d->loaded && d->image && !d->ended && d->cue.outMs > 0 && d->clockStart &&
	    clockMs(*d) >= uint64_t(d->cue.outMs)) {
		d->ended = true;
		Q_EMIT cueEnded(d->cue.id);
	} else if (d && d->loaded && !d->image && d->armed && !d->ended && !d->playOnArm) {
		const obs_media_state state = obs_source_media_get_state(d->media);
		const qint64 at = obs_source_media_get_time(d->media);
		if (d->seeking && (d->cue.outMs <= 0 || at < d->cue.outMs))
			d->seeking = false; // Back before its Out point: the seek is done.
		if (state == OBS_MEDIA_STATE_ENDED || (d->cue.outMs > 0 && !d->seeking && at >= d->cue.outMs)) {
			d->ended = true;
			Q_EMIT cueEnded(d->cue.id);
		}
	}
}

void Player::reset()
{
	if (!transition_)
		return;
	transitioning_ = false;
	leaving_ = nullptr;
	hasPending_ = false;
	destination_ = obs_scene_get_source(empty_);
	obs_transition_set(transition_, destination_);
	unload(a_);
	unload(b_);
}

void Player::shutdown()
{
	tick_.stop();
	playersource::setTransition(nullptr);
	unwatchOrigin();
	if (transition_) {
		obs_transition_clear(transition_);
		obs_source_release(transition_);
		transition_ = nullptr;
	}
	for (Deck *d : {&a_, &b_}) {
		unload(*d);
		if (d->media && d->filter)
			obs_source_filter_remove(d->media, d->filter);
		obs_source_release(d->filter);
		obs_source_release(d->media);
		d->filter = nullptr;
		d->media = nullptr;
		d->item = nullptr;
		if (d->scene) {
			obs_scene_release(d->scene);
			d->scene = nullptr;
		}
	}
	if (empty_) {
		obs_scene_release(empty_);
		empty_ = nullptr;
	}
	destination_ = nullptr;
	transitioning_ = false;
	mixer::reset();
}

} // namespace cueplayer
