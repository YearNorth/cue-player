// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The one entry point for every command, on the Qt thread: panel and hotkeys, the other plugins
// (obs/integration.hpp) and the remote commands (obs/remote.hpp). It keeps the Rundown (what is ready, what is on air) and tells
// the Player what to show; so a command behaves the same wherever it comes from.
//
// Prototype: one Player.
#pragma once

#include "model/integration.hpp"
#include "model/rundown.hpp"

#include <QHash>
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
	// The files of the cues that are not there (each once).
	QStringList missingFiles() const;
	// Every cue with the file `from` now has `to` (OBS's Missing Files window, or Relink in the panel).
	// Its length is read again.
	void relinkFile(const QString &from, const QString &to);
	// A file chosen for the cue's missing one; then every other missing file found by name in the
	// same folder too, as OBS's "Search Directory". Returns how many cues it relinked.
	int relinkCue(const QString &id, const QString &to);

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

	// For the other plugins and the remote commands (docs/INTEGRATION.md): what the panel's clicks
	// do, with what came of it.
	enum class Outcome { Ok, UnknownId, NotAvailable };
	// The cue becomes ready, as a click on it in the list.
	Outcome prepareCue(const QString &id);
	// That cue goes on air as with TAKE, whichever cue is ready; then the ready one is the next.
	// On air already: nothing to do. Empty: the panel's TAKE.
	Outcome takeCue(const QString &id);
	// The gain of the cue on air, in dB (relative: added to it), within the Scaletta's -60 to +12.
	Outcome setGainOnAir(double db, bool relative);
	// Loop on: the cue on air starts again from its In point at its end. Off: back to the end it had
	// before (Stop if it had Loop already).
	Outcome setLoopOnAir(bool loop);
	// Where the cue on air is now, for the state.
	integration::OnAirTime onAirTime() const;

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
	QHash<QString, EndAction> endBeforeLoop_; // By cue id: what SetLoop off puts back.
};

} // namespace cueplayer
