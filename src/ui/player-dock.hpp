// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The CuePlayer panel, prototype: the Rundown (files dropped from the Finder or Explorer, reordered
// by dragging; a click makes a cue ready), the cue on air with its time, an Inspector for the cue
// ready, and the suite's TAKE row: transition (Follow Program or one of OBS's), TAKE, play/pause,
// Clear, with the thin bar under TAKE that follows the transition; Stop beside it.
#pragma once

#include <QPointer>
#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTimer;

namespace cueplayer {

class PlayerController;
class Player;
class RundownList;

class PlayerDock : public QWidget {
	Q_OBJECT

public:
	explicit PlayerDock(PlayerController *controller, QWidget *parent = nullptr);

	void setPlayer(Player *player);
	// OBS's transitions changed: the list under TAKE is filled again.
	void refreshTransition();
	void shutdown();

private:
	void rebuild();
	void refreshInspector();
	void refreshClock();
	void commitInspector();
	void addFiles();

	QPointer<PlayerController> controller_;
	QPointer<Player> player_;
	RundownList *list_ = nullptr;
	QLabel *onAirName_ = nullptr;
	QLabel *onAirTime_ = nullptr;
	QLineEdit *number_ = nullptr;
	QLineEdit *name_ = nullptr;
	QDoubleSpinBox *in_ = nullptr;
	QDoubleSpinBox *out_ = nullptr;
	QDoubleSpinBox *fadeIn_ = nullptr;
	QDoubleSpinBox *fadeOut_ = nullptr;
	QDoubleSpinBox *gain_ = nullptr;
	QComboBox *end_ = nullptr;
	QComboBox *transition_ = nullptr;
	QPushButton *take_ = nullptr;
	QPushButton *pause_ = nullptr;
	QPushButton *clear_ = nullptr;
	QPushButton *stop_ = nullptr;
	QProgressBar *bar_ = nullptr;
	QTimer *clock_ = nullptr;
	bool filling_ = false;
};

} // namespace cueplayer
