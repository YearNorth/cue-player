// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The one entry point for every command, on the Qt thread: panel and hotkeys now, the other
// plugins and remote commands later. It keeps the Rundown (what is ready, what is on air) and tells
// the Player what to show; so a command behaves the same wherever it comes from.
//
// Prototype: one Player.
#pragma once

#include "model/rundown.hpp"

#include <QObject>
#include <QPointer>

#include <functional>

namespace cueplayer {

class Player;

class PlayerController : public QObject {
	Q_OBJECT

public:
	explicit PlayerController(QObject *parent = nullptr);

	void setPlayer(Player *player);
	const Rundown &rundown() const { return rundown_; }
	void loadRundown(const Rundown &rundown);

	// The Rundown.
	void addFiles(const QStringList &paths);
	void removeCue(const QString &id);
	void moveCue(const QString &id, int index);
	// A cue's edits (the Inspector): the same cue, by its id.
	void editCue(const Cue &cue);
	// The same change to several cues (the Scaletta's selection).
	void editCues(const QStringList &ids, const std::function<void(Cue &)> &change);
	void setTransition(const QString &name);
	// A file's length, read by the probe or by the deck: saved with the cue, for the Scaletta.
	void setDuration(const QString &id, qint64 ms);
	// Another cue with the same file and the same edits, after it.
	void duplicateCue(const QString &id);

	// On air.
	void select(const QString &id); // Ready for TAKE: a click in the Rundown.
	void selectNext();
	void selectPrevious();
	void take();
	// Whether TAKE has something to put on air: a cue ready that is not the one on air already (the
	// cue on air takes its changes at once). Greyed otherwise, as QuickOverlay's and TimeManager's.
	bool canTake() const;
	void clear();
	void stop();
	void togglePause();
	void restart();

Q_SIGNALS:
	// Ready, on air or the Rundown changed: the panel redraws.
	void stateChanged();
	// Something to save with the scene collection.
	void configurationChanged();

private:
	void cueEnded(const QString &id);
	void prepareReady();
	// The lengths not known yet are read away from the UI thread.
	void probeDurations();

	Rundown rundown_;
	QPointer<Player> player_;
};

} // namespace cueplayer
