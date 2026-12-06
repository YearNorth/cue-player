// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The layout of TimeManager's timer-dialog.cpp.
#include "ui/cue-dialog.hpp"
#include "ui/look.hpp"
#include "controller/player-controller.hpp"

#include <obs-module.h>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace cueplayer {

namespace {
QString text(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

// A point in the file, to the millisecond.
QTimeEdit *pointEdit(qint64 ms)
{
	auto *edit = new QTimeEdit;
	edit->setDisplayFormat(QStringLiteral("H:mm:ss.zzz"));
	edit->setTime(QTime(0, 0).addMSecs(int(qBound(qint64(0), ms, qint64(86399999)))));
	return edit;
}

qint64 msOf(const QTimeEdit *edit)
{
	return edit->time().msecsSinceStartOfDay();
}

QDoubleSpinBox *secondsEdit(qint64 ms)
{
	auto *box = new QDoubleSpinBox;
	box->setRange(0.0, 60.0);
	box->setDecimals(2);
	box->setSingleStep(0.1);
	box->setSuffix(QStringLiteral(" s"));
	box->setValue(double(ms) / 1000.0);
	return box;
}
} // namespace

CueDialog::CueDialog(const Cue &cue, const QString &title, QWidget *parent) : QDialog(parent), cue_(cue)
{
	setWindowTitle(title);
	setStyleSheet(look::styleSheet());
	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(10, 10, 10, 10); // The suite's dialog: 10 px margins, 8 between blocks.
	column->setSpacing(8);
	auto *form = new QFormLayout;
	form->setHorizontalSpacing(8);
	form->setVerticalSpacing(4);
	form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

	number_ = new QLineEdit(cue.number);
	name_ = new QLineEdit(cue.name);
	auto *file = new QLabel(QFileInfo(cue.path).fileName());
	file->setObjectName("muted");
	file->setToolTip(cue.path);
	in_ = pointEdit(cue.inMs);
	in_->setToolTip(text("Cue.In.Tip"));
	// At the end of the file: its length, when known.
	out_ = pointEdit(cue.outMs > 0 ? cue.outMs : cue.durationMs);
	out_->setToolTip(text("Cue.Out.Tip"));
	fadeIn_ = secondsEdit(cue.fadeInMs);
	fadeIn_->setToolTip(text("Cue.FadeIn.Tip"));
	fadeOut_ = secondsEdit(cue.fadeOutMs);
	fadeOut_->setToolTip(text("Cue.FadeOut.Tip"));
	gain_ = new QDoubleSpinBox;
	gain_->setRange(-60.0, 12.0);
	gain_->setDecimals(1);
	gain_->setSingleStep(0.5);
	gain_->setSuffix(QStringLiteral(" dB"));
	gain_->setValue(cue.gainDb);
	gain_->setToolTip(text("Cue.Gain.Tip"));
	end_ = new QComboBox;
	end_->addItem(text("End.Stop"), int(EndAction::Stop));
	end_->addItem(text("End.Hold"), int(EndAction::Hold));
	end_->addItem(text("End.Loop"), int(EndAction::Loop));
	end_->addItem(text("End.Next"), int(EndAction::Next));
	end_->setCurrentIndex(end_->findData(int(cue.end)));
	end_->setToolTip(text("Cue.End.Tip"));

	form->addRow(text("Cue.Number"), number_);
	form->addRow(text("Cue.Name"), name_);
	form->addRow(text("Cue.File"), file);
	form->addRow(text("Cue.In"), in_);
	form->addRow(text("Cue.Out"), out_);
	form->addRow(text("Cue.FadeIn"), fadeIn_);
	form->addRow(text("Cue.FadeOut"), fadeOut_);
	form->addRow(text("Cue.Gain"), gain_);
	form->addRow(text("Cue.End"), end_);
	if (cue.isImage()) { // A picture: no In point, no sound; Out is how long it stays.
		form->setRowVisible(in_, false);
		form->setRowVisible(fadeIn_, false);
		form->setRowVisible(fadeOut_, false);
		form->setRowVisible(gain_, false);
		out_->setToolTip(text("Table.ImageHold.Tip"));
	}
	column->addLayout(form);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	column->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	setMinimumWidth(340);
	name_->setFocus();
	name_->selectAll();
}

Cue CueDialog::cue() const
{
	Cue c = cue_;
	c.number = number_->text().trimmed();
	c.name = name_->text().trimmed().isEmpty() ? cue_.name : name_->text().trimmed();
	c.inMs = msOf(in_);
	const qint64 out = msOf(out_);
	// The file's length, or nothing: the end of the file, whatever its length.
	c.outMs = out <= 0 || (cue_.durationMs > 0 && out >= cue_.durationMs - 10) ? 0 : out;
	c.fadeInMs = qint64(fadeIn_->value() * 1000.0 + 0.5);
	c.fadeOutMs = qint64(fadeOut_->value() * 1000.0 + 0.5);
	c.gainDb = gain_->value();
	c.end = EndAction(end_->currentData().toInt());
	return c;
}

void relinkCue(QWidget *parent, PlayerController *controller, const QString &id)
{
	if (!controller)
		return;
	const Cue *cue = controller->rundown().cue(id);
	if (!cue)
		return;
	// From the folder it was in, or the nearest one still there.
	QDir from = QFileInfo(cue->path).dir();
	while (!from.exists() && from.cdUp()) {
	}
	const QString name = QFileInfo(cue->path).fileName();
	const QString path = QFileDialog::getOpenFileName(parent, text("Relink.Title").arg(name),
							  from.exists() ? from.filePath(name) : QDir::homePath(),
							  text("Dock.MediaFilter"));
	if (!path.isEmpty())
		controller->relinkCue(id, path);
}

} // namespace cueplayer
