// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The Rundown of a Player: its cues in order, the one ready for TAKE and the one on air, and their
// saved form (JSON with a version, in the scene collection). QtCore only, no OBS: tested on its own.
//
// A cue is a media file with its own non-destructive edits: In and Out points, audio fades and gain,
// and what happens at its end. It is named by a stable id that never changes when the cue is
// renamed, renumbered or moved, as QuickOverlay's items and TimeManager's timers.
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace cueplayer {

// What a cue does when it reaches its Out point (or the end of the file).
enum class EndAction {
	Stop, // Out as with Clear, with the TAKE transition.
	Hold, // Stays on its last frame, paused.
	Loop, // Back to the In point, for ever.
	Next, // The next cue goes on air, as with TAKE.
};

QString endActionKey(EndAction action);
EndAction endActionFromKey(const QString &key);

struct Cue {
	QString id;     // Stable.
	QString number; // Free text: 1, 1.5, 2A.
	QString name;   // The file's name at first.
	QString path;   // Absolute path of the media file.
	qint64 inMs = 0;
	qint64 outMs = 0; // 0: the end of the file.
	qint64 fadeInMs = 0;
	qint64 fadeOutMs = 0;
	double gainDb = 0.0;
	EndAction end = EndAction::Stop;
	qint64 durationMs = 0; // The file's length, once read; 0: not known yet.

	// A still picture (or an animated GIF): shown by OBS's Image source, no audio. It stays on air
	// until the next TAKE or Clear; with an Out point, that long, then its end action.
	bool isImage() const;

	bool operator==(const Cue &o) const;
	bool operator!=(const Cue &o) const { return !(*this == o); }
};

class Rundown {
public:
	QVector<Cue> cues;
	QString ready; // Cue id; empty: none.
	QString onAir; // Cue id; empty: none.
	// The panel's transition by name; empty: Follow Program.
	QString transition;
	// After a TAKE the next cue becomes ready, as the selection after QuickOverlay's TAKE.
	bool advance = true;

	const Cue *cue(const QString &id) const;
	Cue *cue(const QString &id);
	int indexOf(const QString &id) const;
	// The cue after `id` in the Rundown, or empty at the last one.
	QString after(const QString &id) const;
	QString before(const QString &id) const;

	// New cues from files, after the ready one (or at the end), numbered after the highest whole
	// number. Returns their ids. The first becomes ready when nothing is.
	QStringList addFiles(const QStringList &paths);
	void remove(const QString &id);
	// Moves the cue to `index` in the Rundown.
	void move(const QString &id, int index);

	QByteArray toJson() const;
	// An empty or unreadable document gives an empty Rundown. On air is not kept: after a reload
	// nothing plays, and the cue that was on air becomes ready.
	static Rundown fromJson(const QByteArray &json);
};

// The files OBS's Image source shows, by their extension.
bool isImageFile(const QString &path);

// A new id, unique enough for a show: time and a random part.
QString newCueId();

} // namespace cueplayer
