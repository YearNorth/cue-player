// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#pragma once

#include <QPointer>
#include <QWidget>

class QComboBox;
class QPushButton;
class QTimer;

namespace cueplayer {

class CueTable;
class Player;
class PlayerController;
class RundownList;
class TakeBar;

// The panel, as TimeManager's and QuickOverlay's: EasyMatrix's look, QuickOverlay's TAKE. At the
// top, on the left, the cue before and after the one ready and back to the start of the cue on air;
// on the right
// information and the Scaletta (the cues as a table, their properties in the columns). In the
// middle the cues: a red dot on the one on air, an orange one on the one ready; files dropped on
// it become cues, dragged to reorder, double click for its row in the Scaletta, right click for its
// commands. Last the suite's TAKE row, only for putting on air: the TAKE's transition (Follow
// Program or one of OBS's), TAKE, play/pause of the cue on air and Clear, one gap between them,
// and a thin red bar following the transition.
class PlayerDock : public QWidget {
	Q_OBJECT

public:
	explicit PlayerDock(PlayerController *controller, QWidget *parent = nullptr);

	// The Player: the times in the list and the transition bar follow it.
	void setPlayer(Player *player);
	// OBS's transitions or its chosen one changed: the transition list follows.
	void refreshTransition();
	// OBS is closing: the Scaletta goes at once, before libobs.
	void shutdown();

private:
	void refresh();
	void tick();
	void rebuildList();
	void showMenu(const QPoint &at);
	void showAbout();
	void addFiles();
	void editCue(const QString &id);
	void removeCue(const QString &id);
	CueTable *showTable(); // The Scaletta, opened or brought to the front.

	QPointer<PlayerController> controller_;
	QPointer<Player> player_;
	QPointer<CueTable> table_;
	RundownList *list_ = nullptr;
	QPushButton *previous_ = nullptr;
	QPushButton *next_ = nullptr;
	QPushButton *restart_ = nullptr;
	QPushButton *play_ = nullptr;
	QPushButton *take_ = nullptr;
	QPushButton *clear_ = nullptr;
	QComboBox *transition_ = nullptr; // Follow Program, or one of OBS's transitions.
	TakeBar *progress_ = nullptr;
	QTimer *progressTimer_ = nullptr;
	QTimer *clock_ = nullptr;
	QByteArray shownList_; // Ids, numbers and names the list shows, to rebuild it only when they change.
};

} // namespace cueplayer
