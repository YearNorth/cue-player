// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "ui/player-dock.hpp"
#include "controller/player-controller.hpp"
#include "obs/player.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <functional>

namespace cueplayer {

namespace {
// The suite's colours (brand-tokens.json): on air, ready and its text.
const QColor kOnAir(0xe0, 0x39, 0x3a);
const QColor kReady(0xe8, 0x93, 0x0f);
const QColor kReadyText(0x1b, 0x13, 0x05);
constexpr int kIdRole = Qt::UserRole;

QString text(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

QString clock(qint64 ms)
{
	if (ms < 0)
		return QStringLiteral("--:--");
	const qint64 s = ms / 1000;
	const qint64 h = s / 3600;
	const QString mmss = QStringLiteral("%1:%2").arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
	return h > 0 ? QStringLiteral("%1:%2").arg(h).arg(mmss) : mmss;
}
} // namespace

// The Rundown: files dropped on it become cues; a cue dragged to another row moves there.
class RundownList : public QListWidget {
public:
	std::function<void(const QStringList &)> filesDropped;
	std::function<void(const QString &, int)> moved;

	explicit RundownList(QWidget *parent) : QListWidget(parent)
	{
		setDragDropMode(QAbstractItemView::InternalMove);
		setDefaultDropAction(Qt::MoveAction);
		setAcceptDrops(true);
		setSelectionMode(QAbstractItemView::SingleSelection);
	}

protected:
	void dragEnterEvent(QDragEnterEvent *event) override
	{
		if (event->mimeData()->hasUrls())
			event->acceptProposedAction();
		else
			QListWidget::dragEnterEvent(event);
	}
	void dragMoveEvent(QDragMoveEvent *event) override
	{
		if (event->mimeData()->hasUrls())
			event->acceptProposedAction();
		else
			QListWidget::dragMoveEvent(event);
	}
	void dropEvent(QDropEvent *event) override
	{
		if (event->mimeData()->hasUrls()) {
			QStringList paths;
			for (const QUrl &url : event->mimeData()->urls())
				if (url.isLocalFile())
					paths.append(url.toLocalFile());
			event->acceptProposedAction();
			if (filesDropped)
				filesDropped(paths);
			return;
		}
		QListWidgetItem *dragged = currentItem();
		const QString id = dragged ? dragged->data(kIdRole).toString() : QString();
		QListWidget::dropEvent(event);
		if (dragged && moved)
			moved(id, row(dragged));
	}
};

PlayerDock::PlayerDock(PlayerController *controller, QWidget *parent) : QWidget(parent), controller_(controller)
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(6, 6, 6, 6);
	layout->setSpacing(6);

	auto *top = new QHBoxLayout;
	auto *add = new QPushButton(text("Dock.Add"), this);
	auto *remove = new QPushButton(text("Dock.Remove"), this);
	top->addWidget(add);
	top->addWidget(remove);
	top->addStretch(1);
	layout->addLayout(top);

	auto *onAir = new QHBoxLayout;
	onAirName_ = new QLabel(this);
	onAirTime_ = new QLabel(this);
	QFont big = onAirTime_->font();
	big.setPointSizeF(big.pointSizeF() * 1.6);
	big.setBold(true);
	onAirTime_->setFont(big);
	onAir->addWidget(onAirName_, 1);
	onAir->addWidget(onAirTime_);
	layout->addLayout(onAir);

	list_ = new RundownList(this);
	layout->addWidget(list_, 1);

	auto *inspector = new QGroupBox(text("Inspector.Title"), this);
	auto *form = new QFormLayout(inspector);
	number_ = new QLineEdit(inspector);
	name_ = new QLineEdit(inspector);
	auto seconds = [inspector](double max) {
		auto *box = new QDoubleSpinBox(inspector);
		box->setRange(0.0, max);
		box->setDecimals(2);
		box->setSingleStep(0.1);
		box->setSuffix(QStringLiteral(" s"));
		return box;
	};
	in_ = seconds(24 * 3600.0);
	out_ = seconds(24 * 3600.0);
	out_->setSpecialValueText(text("Inspector.OutEnd"));
	fadeIn_ = seconds(10.0);
	fadeOut_ = seconds(10.0);
	gain_ = new QDoubleSpinBox(inspector);
	gain_->setRange(-60.0, 12.0);
	gain_->setDecimals(1);
	gain_->setSuffix(QStringLiteral(" dB"));
	end_ = new QComboBox(inspector);
	end_->addItem(text("End.Stop"), int(EndAction::Stop));
	end_->addItem(text("End.Hold"), int(EndAction::Hold));
	end_->addItem(text("End.Loop"), int(EndAction::Loop));
	end_->addItem(text("End.Next"), int(EndAction::Next));
	form->addRow(text("Inspector.Number"), number_);
	form->addRow(text("Inspector.Name"), name_);
	form->addRow(text("Inspector.In"), in_);
	form->addRow(text("Inspector.Out"), out_);
	form->addRow(text("Inspector.FadeIn"), fadeIn_);
	form->addRow(text("Inspector.FadeOut"), fadeOut_);
	form->addRow(text("Inspector.Gain"), gain_);
	form->addRow(text("Inspector.End"), end_);
	layout->addWidget(inspector);

	// The suite's TAKE row: transition, TAKE, play/pause, Clear; Stop beside it.
	auto *row = new QHBoxLayout;
	transition_ = new QComboBox(this);
	transition_->setMinimumContentsLength(8);
	take_ = new QPushButton(QStringLiteral("TAKE"), this);
	take_->setMinimumHeight(36);
	take_->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: white; font-weight: bold; }").arg(kOnAir.name()));
	pause_ = new QPushButton(QStringLiteral("▶ ❚❚"), this);
	clear_ = new QPushButton(QStringLiteral("Clear"), this);
	stop_ = new QPushButton(text("Dock.Stop"), this);
	row->addWidget(transition_, 1);
	row->addWidget(take_, 1);
	row->addWidget(pause_);
	row->addWidget(clear_);
	row->addWidget(stop_);
	layout->addLayout(row);
	bar_ = new QProgressBar(this);
	bar_->setRange(0, 1000);
	bar_->setTextVisible(false);
	bar_->setFixedHeight(3);
	bar_->setStyleSheet(QStringLiteral("QProgressBar { border: none; background: transparent; } QProgressBar::chunk { background: %1; }").arg(kOnAir.name()));
	layout->addWidget(bar_);

	connect(add, &QPushButton::clicked, this, &PlayerDock::addFiles);
	connect(remove, &QPushButton::clicked, this, [this] {
		if (controller_)
			controller_->removeCue(controller_->rundown().ready);
	});
	list_->filesDropped = [this](const QStringList &paths) {
		if (controller_)
			controller_->addFiles(paths);
	};
	list_->moved = [this](const QString &id, int index) {
		if (controller_)
			controller_->moveCue(id, index);
	};
	connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
		if (controller_ && item)
			controller_->select(item->data(kIdRole).toString());
	});
	connect(take_, &QPushButton::clicked, this, [this] {
		if (controller_)
			controller_->take();
	});
	connect(pause_, &QPushButton::clicked, this, [this] {
		if (controller_)
			controller_->togglePause();
	});
	connect(clear_, &QPushButton::clicked, this, [this] {
		if (controller_)
			controller_->clear();
	});
	connect(stop_, &QPushButton::clicked, this, [this] {
		if (controller_)
			controller_->stop();
	});
	connect(transition_, &QComboBox::activated, this, [this](int index) {
		if (controller_ && !filling_)
			controller_->setTransition(transition_->itemData(index).toString());
	});
	for (QLineEdit *edit : {number_, name_})
		connect(edit, &QLineEdit::editingFinished, this, &PlayerDock::commitInspector);
	for (QDoubleSpinBox *box : {in_, out_, fadeIn_, fadeOut_, gain_})
		connect(box, &QDoubleSpinBox::editingFinished, this, &PlayerDock::commitInspector);
	connect(end_, &QComboBox::activated, this, &PlayerDock::commitInspector);
	connect(controller_, &PlayerController::stateChanged, this, &PlayerDock::rebuild);

	clock_ = new QTimer(this);
	clock_->setInterval(100);
	connect(clock_, &QTimer::timeout, this, &PlayerDock::refreshClock);
	clock_->start();

	refreshTransition();
	rebuild();
}

void PlayerDock::setPlayer(Player *player)
{
	player_ = player;
}

void PlayerDock::addFiles()
{
	const QStringList paths = QFileDialog::getOpenFileNames(this, text("Dock.AddTitle"), QString(),
								text("Dock.MediaFilter"));
	if (controller_)
		controller_->addFiles(paths);
}

void PlayerDock::rebuild()
{
	if (!controller_)
		return;
	const Rundown &r = controller_->rundown();
	filling_ = true;
	list_->clear();
	for (const Cue &c : r.cues) {
		QString end;
		switch (c.end) {
		case EndAction::Hold:
			end = text("End.Hold");
			break;
		case EndAction::Loop:
			end = text("End.Loop");
			break;
		case EndAction::Next:
			end = text("End.Next");
			break;
		case EndAction::Stop:
			end = text("End.Stop");
			break;
		}
		const qint64 duration = player_ ? player_->durationMs(c.id) : -1;
		const qint64 out = c.outMs > 0 ? c.outMs : duration;
		const QString length = out > 0 ? clock(out - c.inMs) : QString();
		auto *item = new QListWidgetItem(QStringLiteral("%1   %2   %3   %4").arg(c.number, c.name, length, end), list_);
		item->setData(kIdRole, c.id);
		if (c.id == r.onAir) {
			item->setBackground(kOnAir);
			item->setForeground(Qt::white);
		} else if (c.id == r.ready) {
			item->setBackground(kReady);
			item->setForeground(kReadyText);
		}
		if (c.id == r.ready)
			list_->setCurrentItem(item);
	}
	filling_ = false;
	refreshTransition();
	refreshInspector();
	refreshClock();
}

void PlayerDock::refreshInspector()
{
	const Cue *c = controller_ ? controller_->rundown().cue(controller_->rundown().ready) : nullptr;
	filling_ = true;
	for (QWidget *w : std::initializer_list<QWidget *>{number_, name_, in_, out_, fadeIn_, fadeOut_, gain_, end_})
		w->setEnabled(c != nullptr);
	if (c) {
		number_->setText(c->number);
		name_->setText(c->name);
		in_->setValue(double(c->inMs) / 1000.0);
		out_->setValue(double(c->outMs) / 1000.0);
		fadeIn_->setValue(double(c->fadeInMs) / 1000.0);
		fadeOut_->setValue(double(c->fadeOutMs) / 1000.0);
		gain_->setValue(c->gainDb);
		end_->setCurrentIndex(end_->findData(int(c->end)));
	}
	filling_ = false;
}

void PlayerDock::commitInspector()
{
	if (filling_ || !controller_)
		return;
	const Cue *current = controller_->rundown().cue(controller_->rundown().ready);
	if (!current)
		return;
	Cue c = *current;
	c.number = number_->text().trimmed();
	c.name = name_->text().trimmed();
	c.inMs = qint64(in_->value() * 1000.0 + 0.5);
	c.outMs = qint64(out_->value() * 1000.0 + 0.5);
	c.fadeInMs = qint64(fadeIn_->value() * 1000.0 + 0.5);
	c.fadeOutMs = qint64(fadeOut_->value() * 1000.0 + 0.5);
	c.gainDb = gain_->value();
	c.end = EndAction(end_->currentData().toInt());
	controller_->editCue(c);
}

void PlayerDock::refreshClock()
{
	if (!controller_)
		return;
	const Rundown &r = controller_->rundown();
	const Cue *on = r.cue(r.onAir);
	if (!on || !player_) {
		onAirName_->setText(text("Dock.NothingOnAir"));
		onAirTime_->clear();
	} else {
		onAirName_->setText(QStringLiteral("%1  %2%3").arg(on->number, on->name,
								   player_->paused() ? QStringLiteral("  ❚❚") : QString()));
		onAirTime_->setText(QStringLiteral("%1  -%2").arg(clock(player_->elapsedMs()), clock(player_->remainingMs())));
	}
	const float p = player_ ? player_->progress() : -1.0f;
	bar_->setValue(p < 0.0f ? 0 : int(p * 1000.0f));
	take_->setEnabled(r.cue(r.ready) != nullptr);
}

void PlayerDock::refreshTransition()
{
	if (!controller_)
		return;
	filling_ = true;
	transition_->clear();
	transition_->addItem(QStringLiteral("Follow Program"), QString());
	obs_frontend_source_list list = {};
	obs_frontend_get_transitions(&list);
	for (size_t i = 0; i < list.sources.num; ++i) {
		const QString name = QString::fromUtf8(obs_source_get_name(list.sources.array[i]));
		transition_->addItem(name, name);
	}
	obs_frontend_source_list_free(&list);
	const int at = transition_->findData(controller_->rundown().transition);
	transition_->setCurrentIndex(at < 0 ? 0 : at);
	filling_ = false;
}

void PlayerDock::shutdown()
{
	if (clock_)
		clock_->stop();
	player_ = nullptr;
}

} // namespace cueplayer
