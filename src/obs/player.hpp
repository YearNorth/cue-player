// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// A Player on screen and in the mixer: the OBS side of the controller's commands. Everything here
// runs on the UI thread; the render and audio threads only see the transition, through the
// "CuePlayer" source (player-source.hpp).
//
// As QuickOverlay's channel (overlay-renderer) and TimeManager's (channel-renderer): three private
// scenes (A, B and an empty one) and a private copy of one of the user's transitions, chosen in the
// panel by name or, with Follow Program, the one chosen in OBS's transitions; the copy follows its
// settings. TAKE starts the transition to the scene of the cue ready, Clear to the empty one. The
// duration is OBS's, read at every TAKE. The audio follows it: the deck leaving fades out and the
// one coming in fades in over the same duration (none with Cut); both are heard through the
// CuePlayer source (deck-mixer.hpp).
//
// Each of A and B is a deck: one private media source (OBS's own ffmpeg_source) with the cue's file,
// sized by the scene item's bounds (so FlyingLayers sees a real layer), and a private envelope filter
// for the cue's gain and audio fades. The free deck preloads the cue ready: the media opens, starts,
// and is paused on its In point as soon as it plays ("armed"), as EasyMatrix cues the videos of a
// TAKE; the TAKE resumes it.
#pragma once

#include "model/rundown.hpp"
#include "obs/deck-mixer.hpp"

#include <obs.h>

#include <QObject>
#include <QTimer>

namespace cueplayer {

class Player : public QObject {
	Q_OBJECT

public:
	explicit Player(QObject *parent = nullptr);
	~Player() override;

	// The cue ready for the next TAKE: loaded into the free deck and armed. Asked during a
	// transition, it waits for its end: the free deck may still be leaving.
	void prepare(const Cue &cue);
	// The cue ready (prepared before) goes on air with the transition.
	void take(const Cue &cue);
	// The cue on air leaves with the transition, then stops.
	void clear();
	// Nothing on air at once, no transition.
	void stop();
	void togglePause();
	// Paused where it is, if it plays (Hold at the end of a cue).
	void hold();
	// Back to the In point of the cue on air (Loop and Restart).
	void restart();
	// The cue on air's edits changed: gain and fades from now on, Out point at the next tick.
	void updateOnAir(const Cue &cue);

	// The transition by name (empty: Follow Program). Taken at once, or at the end of the
	// transition running.
	void setTransitionName(const QString &name);
	void followTransition();
	// How far the transition running is, 0 to 1; -1 when none runs. For the panel's bar.
	float progress() const;

	// The cue on air: ms from its In point, and ms left to its Out point (-1: unknown).
	qint64 elapsedMs() const;
	qint64 remainingMs() const;
	bool paused() const;
	// The file's length of a loaded cue, -1 when not loaded (yet).
	qint64 durationMs(const QString &cueId) const;

	// A new scene collection: nothing on screen, the transition kept.
	void reset();
	// OBS is closing: everything released before libobs goes.
	void shutdown();

Q_SIGNALS:
	// The cue on air reached its Out point, or the end of its file.
	void cueEnded(const QString &cueId);
	// A loaded cue's file length, as OBS reads it.
	void durationKnown(const QString &cueId, qint64 ms);
	void transitionStarted();
	// The cue on air paused or played again, as OBS applies it: in its next video frame, after
	// togglePause() has returned (libobs queues media actions), so the state read then is old.
	void pausedChanged();

private:
	struct Deck {
		obs_scene_t *scene = nullptr;
		obs_source_t *media = nullptr;
		obs_source_t *filter = nullptr;
		obs_sceneitem_t *item = nullptr; // Owned by the scene.
		Cue cue;
		bool loaded = false;
		bool armed = false;   // Paused on its In point.
		bool playOnArm = false; // TAKE before it was armed: plays from the In point once it starts.
		bool ended = false;   // cueEnded already sent.
		bool repaused = false; // Paused again after its arming: logged once.
		// Sent back to its In point (Loop, Restart): OBS applies the seek later, and until then its
		// time is still the old one, past the Out point. Its end is not checked meanwhile.
		bool seeking = false;
		uint64_t armedAt = 0;  // os_gettime_ns() when it was armed.
		// While it is ready: its media's time at the last check, and when (os_gettime_ns()); -1: none.
		int64_t stillAt = -1;
		uint64_t stillSince = 0;
		QString path;          // The file its media has open.
		bool durationSent = false;
		bool image = false;          // A picture: OBS's Image source, its own clock.
		uint64_t clockStart = 0;     // A picture's clock: os_gettime_ns() at its TAKE; 0: not on air.
		uint64_t clockPausedAt = 0;  // When its clock was stopped; 0: running.
	};

	bool ensure();
	obs_source_t *wantedOrigin() const;
	obs_source_t *makeTransition();
	void unwatchOrigin();
	void mirrorOrigin();
	static void originUpdated(void *data, calldata_t *call);
	Deck *deckOf(obs_source_t *sceneSource);
	Deck *onAirDeck();
	Deck &freeDeck();
	void load(Deck &deck, const Cue &cue);
	void unload(Deck &deck);
	// The deck's source goes (to be made again of another kind).
	void dropMedia(Deck &deck);
	// How long a picture has been on air, its pauses left out.
	static uint64_t clockMs(const Deck &deck);
	void fit(Deck &deck);
	void startEnvelope(Deck &deck, qint64 fromMs);
	int indexOf(const Deck &deck) const;
	// Which decks the CuePlayer source is heard from: the one on air, and the one leaving.
	void updateLive();
	// The deck mixer's crossfade for a transition from `leaving` to `coming` started at `startNs`.
	mixer::Crossfade crossfadeFor(Deck *leaving, Deck *coming, uint64_t startNs, uint32_t ms) const;
	void transitionTo(obs_source_t *destination);
	void tick();

	QString transitionName_;
	uint64_t transitionStart_ = 0; // os_gettime_ns() at the TAKE's obs_transition_start.
	bool durationMeasured_ = true; // A fixed-length transition's duration, once known.
	obs_scene_t *empty_ = nullptr;
	Deck a_;
	Deck b_;
	obs_source_t *transition_ = nullptr;
	obs_source_t *destination_ = nullptr; // Where the transition is going: one of our scenes.
	bool transitioning_ = false;
	bool lastPaused_ = false; // paused() at the last tick, for pausedChanged().
	bool swapPending_ = false;
	Deck *leaving_ = nullptr; // The deck the transition running takes out: it stops at its end.
	obs_weak_source_t *origin_ = nullptr;
	QTimer tick_;
	bool hasPending_ = false;
	Cue pending_;
};

} // namespace cueplayer
