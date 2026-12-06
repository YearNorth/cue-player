// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The Scaletta, as TimeManager's and QuickOverlay's: the cues as a table, one row per cue, their
// properties in the columns: a box to select the row, then number, name, file, In, Out, audio fade
// in and out, gain and what happens at the end, all edited in place.
//
// Rows are selected with their box; the box in the column's title selects every row, or none when
// they all are. A value given to a selected row goes to every selected row (number, name and file
// excepted). Rows are dragged by their position to reorder.
//
// The panel puts on air; this window decides what and in which order.
#pragma once

#include <QDialog>
#include <QPointer>
#include <QSet>

class QPushButton;
class QTableWidget;

namespace cueplayer {

class PlayerController;

class CueTable final : public QDialog {
	Q_OBJECT

public:
	explicit CueTable(PlayerController *controller, QWidget *parent = nullptr);
	// Shows the row of this cue, current (the panel's double click).
	void focusCue(const QString &cueId);

private:
	void rebuild();
	void refreshSelection();
	QString cueAt(int row) const;
	QStringList checkedCues() const;
	QStringList targetsFor(const QString &cueId) const; // The selection when the row is in it.
	void addFiles();
	void removeRows(const QStringList &ids);
	void showCellMenu(const QPoint &at);

	QPointer<PlayerController> controller_;
	QTableWidget *table_ = nullptr;
	QPushButton *removeRows_ = nullptr;
	QSet<QString> checked_; // Selected cues, kept through rebuilds.
	QByteArray shown_;      // What the table shows: rebuilt only when the cues say otherwise.
	bool updating_ = false;
};

} // namespace cueplayer
