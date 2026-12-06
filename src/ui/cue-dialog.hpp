// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// A cue's properties in a small window, as TimeManager's timer and QuickOverlay's item: number,
// name, In and Out, audio fades, gain and what happens at the end. The file is shown, not changed.
#pragma once

#include "model/rundown.hpp"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QTimeEdit;

namespace cueplayer {

class PlayerController;

// A missing file: a file chosen in its place for the cue (and every cue with the same file), then
// the other missing files found by name in the same folder, as OBS's Missing Files window does.
void relinkCue(QWidget *parent, PlayerController *controller, const QString &id);

class CueDialog : public QDialog {
	Q_OBJECT

public:
	CueDialog(const Cue &cue, const QString &title, QWidget *parent = nullptr);
	Cue cue() const;

private:
	Cue cue_;
	QLineEdit *number_ = nullptr;
	QLineEdit *name_ = nullptr;
	QTimeEdit *in_ = nullptr;
	QTimeEdit *out_ = nullptr;
	QDoubleSpinBox *fadeIn_ = nullptr;
	QDoubleSpinBox *fadeOut_ = nullptr;
	QDoubleSpinBox *gain_ = nullptr;
	QComboBox *end_ = nullptr;
};

} // namespace cueplayer
