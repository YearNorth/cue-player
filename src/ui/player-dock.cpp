// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The structure and look of TimeManager's timer-dock.cpp: the same header, list row and TAKE row.
#include "ui/player-dock.hpp"
#include "controller/player-controller.hpp"
#include "obs/player.hpp"
#include "ui/about.hpp"
#include "ui/cue-dialog.hpp"
#include "ui/cue-table.hpp"
#include "ui/look.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <memory>

#include <QComboBox>
#include <QDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

#include <functional>

namespace cueplayer {

namespace {
constexpr int kIdRole = Qt::UserRole;

QString text(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

// TAKE from the keyboard, as in EasyMatrix, QuickOverlay and TimeManager: Ctrl+Return (⌘ on the Mac).
QKeySequence takeKeys()
{
	return QKeySequence(Qt::CTRL | Qt::Key_Return);
}

// OBS's transitions by name, in OBS's order.
QStringList obsTransitions()
{
	QStringList names;
	obs_frontend_source_list list = {};
	obs_frontend_get_transitions(&list);
	for (size_t i = 0; i < list.sources.num; ++i)
		names.append(QString::fromUtf8(obs_source_get_name(list.sources.array[i])));
	obs_frontend_source_list_free(&list);
	return names;
}

QString obsCurrentTransition()
{
	QString name;
	if (obs_source_t *t = obs_frontend_get_current_transition()) {
		name = QString::fromUtf8(obs_source_get_name(t));
		obs_source_release(t);
	}
	return name;
}

// m:ss, or h:mm:ss from an hour.
QString clockText(qint64 ms)
{
	const qint64 s = qMax<qint64>(0, ms) / 1000;
	const qint64 h = s / 3600;
	const QString mmss = QStringLiteral("%1:%2").arg(h ? (s / 60) % 60 : s / 60, h ? 2 : 1, 10, QLatin1Char('0'))
				     .arg(s % 60, 2, 10, QLatin1Char('0'));
	return h ? QStringLiteral("%1:%2").arg(h).arg(mmss) : mmss;
}

QString endText(EndAction end)
{
	switch (end) {
	case EndAction::Hold:
		return text("End.Hold");
	case EndAction::Loop:
		return text("End.Loop");
	case EndAction::Next:
		return text("End.Next");
	case EndAction::Stop:
		break;
	}
	return text("End.Stop");
}

// One row per cue, TimeManager's row: a dot (red on air, orange ready) and the name; on the
// right what the cue does at its end, and for the cue on air a play or pause mark and the time it
// has left. Painted from the controller at every refresh, so the list never holds old times.
class CueRowDelegate : public QStyledItemDelegate {
public:
	CueRowDelegate(PlayerController *controller, QObject *parent) : QStyledItemDelegate(parent), controller_(controller) {}

	void setPlayer(Player *player) { player_ = player; }

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		// The suite's list row, the same in every panel: 28 px; the selected row with the panel's
		// raised background and a 1 px accent border; a 6 px state dot 10 px from the edge; the text
		// 24 px from the edge.
		p->save();
		p->setRenderHint(QPainter::Antialiasing);
		if (option.state & QStyle::State_Selected) {
			p->setPen(QPen(look::accent, 1));
			p->setBrush(look::surfaceHigh);
			p->drawRoundedRect(QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5), 4, 4);
		}
		p->restore();
		const Rundown *rundown = controller_ ? &controller_->rundown() : nullptr;
		const Cue *c = rundown ? rundown->cue(index.data(kIdRole).toString()) : nullptr;
		if (!c)
			return;
		const QRect area = option.rect.adjusted(10, 0, -10, 0);
		p->save();
		p->setRenderHint(QPainter::Antialiasing);
		const bool onAir = c->id == rundown->onAir;
		const bool ready = !onAir && c->id == rundown->ready;
		if (onAir || ready) {
			p->setPen(Qt::NoPen);
			p->setBrush(onAir ? look::onAir : look::pending);
			p->drawEllipse(QRectF(area.left(), option.rect.center().y() - 2.5, 6, 6));
		}

		// On the right: the end action, muted; on air, the mark and the time left before it.
		QFont small = option.font;
		small.setPointSizeF(option.font.pointSizeF() * 0.9);
		const QFontMetrics smallMetrics(small);
		const QString end = endText(c->end);
		int right = area.right();
		p->setFont(small);
		p->setPen(look::muted);
		const int endWidth = smallMetrics.horizontalAdvance(end);
		p->drawText(QRect(right - endWidth, area.top(), endWidth, area.height()), Qt::AlignVCenter | Qt::AlignRight, end);
		right -= endWidth + 10;
		if (onAir && player_) {
			const qint64 left = player_->remainingMs();
			if (left >= 0) {
				QFont timeFont = option.font;
				timeFont.setBold(true);
				const QString time = QStringLiteral("−") + clockText(left);
				const int timeWidth = QFontMetrics(timeFont).horizontalAdvance(time);
				p->setFont(timeFont);
				p->setPen(look::text);
				p->drawText(QRect(right - timeWidth, area.top(), timeWidth, area.height()),
					    Qt::AlignVCenter | Qt::AlignRight, time);
				right -= timeWidth + 8;
			}
			// Playing: a green play mark; paused: two orange bars.
			const double cy = area.center().y(), x = right - 7;
			p->setPen(Qt::NoPen);
			if (player_->paused()) {
				p->setBrush(look::pending);
				p->drawRect(QRectF(x, cy - 4, 2.5, 8));
				p->drawRect(QRectF(x + 4.5, cy - 4, 2.5, 8));
			} else {
				p->setBrush(look::live);
				const QPointF tri[3] = {{x, cy - 4}, {x, cy + 4}, {x + 7, cy}};
				p->drawPolygon(tri, 3);
			}
			right -= 7 + 10;
		}

		const QRect nameRect(area.left() + 14, area.top(), qMax(0, right - area.left() - 14), area.height()); // At 24 px.
		p->setFont(option.font);
		p->setPen(QFileInfo::exists(c->path) ? look::text : look::onAir); // A missing file: red, as in the Scaletta.
		p->drawText(nameRect, Qt::AlignVCenter | Qt::AlignLeft,
			    QFontMetrics(option.font).elidedText(c->name, Qt::ElideRight, nameRect.width()));
		p->restore();
	}

	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		QSize size = QStyledItemDelegate::sizeHint(option, index);
		size.setHeight(28);
		return size;
	}

private:
	QPointer<PlayerController> controller_;
	QPointer<Player> player_;
};
} // namespace

// The cues: files dropped from the Finder or Explorer become cues; a cue dragged moves.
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
		if (dragged && moved) {
			const int to = row(dragged);
			// The controller moves the cue, and the list follows it.
			QTimer::singleShot(0, this, [this, id, to] {
				if (moved)
					moved(id, to);
			});
		}
	}
};

// The transition under way, red on the panel's track, as in QuickOverlay and TimeManager. Drawn
// here: macOS draws a QProgressBar natively, in the system's accent colour.
class TakeBar : public QWidget {
public:
	using QWidget::QWidget;
	void setValue(float value)
	{
		if (value == value_)
			return;
		value_ = value;
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(look::surfaceHigh);
		p.drawRoundedRect(QRectF(rect()), 1, 1);
		p.setBrush(look::onAir);
		p.drawRoundedRect(QRectF(0, 0, width() * value_, height()), 1, 1);
	}

private:
	float value_ = 0.0f;
};

PlayerDock::PlayerDock(PlayerController *controller, QWidget *parent) : QWidget(parent), controller_(controller)
{
	setObjectName("cuePlayer");
	setAttribute(Qt::WA_StyledBackground);
	setStyleSheet(look::styleSheet());

	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(8, 6, 8, 8);
	column->setSpacing(6);

	// The header, as QuickOverlay's: on the left the cursor of the list (the cue before and after the
	// one ready) and back to the start of the cue on air, on the right the panel's own commands:
	// information and the Scaletta.
	auto *header = new QHBoxLayout;
	header->setSpacing(6);
	previous_ = look::iconButton(look::icon::previous, text("Dock.Previous.Tip"), QStringLiteral("<"));
	next_ = look::iconButton(look::icon::next, text("Dock.Next.Tip"), QStringLiteral(">"));
	restart_ = look::iconButton(look::icon::reset, text("Dock.Restart.Tip"), QStringLiteral("R"));
	auto *about = look::iconButton(look::icon::info, text("About.Button.Tip"), QStringLiteral("i"));
	about->setObjectName("about");
	auto *table = look::iconButton(look::icon::lists, text("Dock.Table.Tip"), QStringLiteral("L"));
	header->addWidget(previous_);
	header->addWidget(next_);
	header->addWidget(restart_);
	header->addStretch(1);
	header->addWidget(about);
	header->addWidget(table);
	column->addLayout(header);

	list_ = new RundownList(this);
	auto *rows = new CueRowDelegate(controller, list_);
	list_->setItemDelegate(rows);
	list_->setUniformItemSizes(true);
	list_->setContextMenuPolicy(Qt::CustomContextMenu);
	list_->setToolTip(text("Dock.List.Tip"));
	column->addWidget(list_, 1);

	// The suite's TAKE row, last and only for putting on air: the TAKE's transition, which takes
	// the room left, TAKE, play/pause of the cue on air and Clear, one gap between them. A thin
	// bar under it follows the transition.
	auto *air = new QHBoxLayout;
	air->setSpacing(6);
	transition_ = new QComboBox(this);
	transition_->setObjectName("transition");
	transition_->setAccessibleName(text("Dock.Transition.Name"));
	transition_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	transition_->setMinimumContentsLength(3);
	connect(transition_, &QComboBox::activated, this, [this](int index) {
		if (controller_)
			controller_->setTransition(transition_->itemData(index).toString());
	});
	take_ = new QPushButton(text("Dock.Take"), this);
	take_->setObjectName("take");
	take_->setToolTip(text("Dock.Take.Tip").arg(takeKeys().toString(QKeySequence::NativeText)));
	take_->setMinimumSize(72, 26); // The suite's TAKE: never narrower, never the whole row.
	play_ = look::iconButton(look::icon::play, text("Dock.Play.Tip"), QStringLiteral(">"));
	play_->setObjectName("play");
	clear_ = look::iconButton(look::icon::clear, text("Dock.Clear.Tip"), QStringLiteral("X"));
	air->addWidget(transition_, 1);
	air->addWidget(take_);
	air->addWidget(play_);
	air->addWidget(clear_);
	auto *airColumn = new QVBoxLayout;
	airColumn->setContentsMargins(0, 0, 0, 0);
	airColumn->setSpacing(3);
	airColumn->addLayout(air);
	progress_ = new TakeBar(this);
	progress_->setFixedHeight(3);
	// Its room is kept when hidden, so the panel does not jump at every TAKE.
	auto policy = progress_->sizePolicy();
	policy.setRetainSizeWhenHidden(true);
	progress_->setSizePolicy(policy);
	progress_->hide();
	airColumn->addWidget(progress_);
	column->addLayout(airColumn);
	progressTimer_ = new QTimer(this);
	progressTimer_->setInterval(30);
	connect(progressTimer_, &QTimer::timeout, this, [this] {
		const float progress = player_ ? player_->progress() : -1.0f;
		progress_->setVisible(progress >= 0.0f);
		progress_->setValue(qMax(0.0f, progress));
		if (progress < 0.0f)
			progressTimer_->stop();
	});

	auto *shortcut = new QShortcut(takeKeys(), this);
	shortcut->setContext(Qt::WidgetWithChildrenShortcut);

	connect(previous_, &QPushButton::clicked, controller, &PlayerController::selectPrevious);
	connect(next_, &QPushButton::clicked, controller, &PlayerController::selectNext);
	connect(restart_, &QPushButton::clicked, controller, &PlayerController::restart);
	connect(about, &QPushButton::clicked, this, &PlayerDock::showAbout);
	connect(table, &QPushButton::clicked, this, [this] { showTable(); });
	connect(take_, &QPushButton::clicked, controller, &PlayerController::take);
	connect(play_, &QPushButton::clicked, controller, &PlayerController::togglePause);
	connect(clear_, &QPushButton::clicked, controller, &PlayerController::clear);
	connect(shortcut, &QShortcut::activated, controller, &PlayerController::take);
	connect(list_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *row) {
		if (controller_ && row)
			controller_->select(row->data(kIdRole).toString());
	});
	// A double click shows the cue's row in the Scaletta, as in QuickOverlay and TimeManager.
	connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *row) {
		if (auto *t = showTable())
			t->focusCue(row->data(kIdRole).toString());
	});
	connect(list_, &QWidget::customContextMenuRequested, this, &PlayerDock::showMenu);
	list_->filesDropped = [this](const QStringList &paths) {
		if (controller_)
			controller_->addFiles(paths);
	};
	list_->moved = [this](const QString &id, int index) {
		if (controller_)
			controller_->moveCue(id, index);
	};
	connect(controller, &PlayerController::stateChanged, this, &PlayerDock::refresh);

	// The time left moves on its own: repainted ten times a second.
	clock_ = new QTimer(this);
	clock_->setInterval(100);
	connect(clock_, &QTimer::timeout, this, &PlayerDock::tick);
	clock_->start();
	refresh();
	refreshTransition();
}

void PlayerDock::setPlayer(Player *player)
{
	player_ = player;
	if (auto *rows = dynamic_cast<CueRowDelegate *>(list_->itemDelegate()))
		rows->setPlayer(player);
	if (player)
		connect(player, &Player::transitionStarted, progressTimer_, [this] { progressTimer_->start(); });
}

void PlayerDock::rebuildList()
{
	const Rundown &rundown = controller_->rundown();
	QByteArray signature;
	for (const Cue &c : rundown.cues)
		signature += c.id.toUtf8() + '\x1f' + c.number.toUtf8() + '\x1f' + c.name.toUtf8() + '\x1e';
	if (signature == shownList_ && list_->count() == rundown.cues.size())
		return;
	shownList_ = signature;
	const QSignalBlocker block(list_);
	list_->clear();
	for (const Cue &c : rundown.cues) {
		auto *row = new QListWidgetItem(c.name, list_);
		row->setData(kIdRole, c.id);
	}
}

void PlayerDock::refresh()
{
	if (!controller_)
		return;
	rebuildList();
	const Rundown &rundown = controller_->rundown();
	{
		const QSignalBlocker block(list_);
		list_->setCurrentRow(rundown.indexOf(rundown.ready));
	}
	const bool onAir = !rundown.onAir.isEmpty();
	take_->setEnabled(controller_->canTake());
	clear_->setEnabled(onAir);
	restart_->setEnabled(onAir);
	const int ready = rundown.indexOf(rundown.ready);
	previous_->setEnabled(ready > 0);
	next_->setEnabled(!rundown.cues.isEmpty() && ready + 1 < rundown.cues.size());
	tick();
}

void PlayerDock::tick()
{
	if (!controller_)
		return;
	list_->viewport()->update();
	// Play/pause: the cue on air; with nothing on air it plays the cue ready, as TAKE.
	const Rundown &rundown = controller_->rundown();
	const bool onAir = !rundown.onAir.isEmpty();
	const bool playing = onAir && player_ && !player_->paused();
	play_->setEnabled(onAir || rundown.cue(rundown.ready));
	const char *icon = playing ? look::icon::pause : look::icon::play;
	if (play_->property("shown").toString() != QLatin1String(icon)) {
		play_->setProperty("shown", QLatin1String(icon));
		play_->setIcon(look::lineIcon(icon));
	}
	const Cue *target = rundown.cue(onAir ? rundown.onAir : rundown.ready);
	const QString tip = text(playing ? "Dock.Pause.Tip" : "Dock.Play.Tip").arg(target ? target->name : QString());
	play_->setToolTip(tip);
	play_->setAccessibleName(tip);
}

void PlayerDock::showMenu(const QPoint &at)
{
	if (!controller_)
		return;
	auto *row = list_->itemAt(at);
	const QString id = row ? row->data(kIdRole).toString() : QString();
	QMenu menu(this);
	menu.setStyleSheet(look::styleSheet());
	// As QuickOverlay's and TimeManager's: the cue's commands, new cues and the Scaletta; Delete
	// apart.
	if (!id.isEmpty()) {
		connect(menu.addAction(text("Menu.Edit")), &QAction::triggered, this, [this, id] { editCue(id); });
		if (const Cue *c = controller_->rundown().cue(id); c && !QFileInfo::exists(c->path))
			connect(menu.addAction(text("Menu.Relink")), &QAction::triggered, this,
				[this, id] { relinkCue(this, controller_, id); });
		connect(menu.addAction(text("Menu.Duplicate")), &QAction::triggered, controller_,
			[c = controller_, id] { c->duplicateCue(id); });
		const int index = list_->row(row);
		auto *up = menu.addAction(text("Menu.MoveUp"));
		up->setEnabled(index > 0);
		connect(up, &QAction::triggered, controller_, [c = controller_, id, index] { c->moveCue(id, index - 1); });
		auto *down = menu.addAction(text("Menu.MoveDown"));
		down->setEnabled(index + 1 < list_->count());
		connect(down, &QAction::triggered, controller_, [c = controller_, id, index] { c->moveCue(id, index + 1); });
	}
	connect(menu.addAction(text("Menu.Add")), &QAction::triggered, this, &PlayerDock::addFiles);
	connect(menu.addAction(text("Menu.Table")), &QAction::triggered, this, [this, id] {
		if (auto *t = showTable())
			t->focusCue(id);
	});
	if (!id.isEmpty()) {
		menu.addSeparator();
		auto *remove = menu.addAction(text("Menu.Remove") + QStringLiteral("…")); // "…": it asks first.
		remove->setEnabled(id != controller_->rundown().onAir); // The cue on air stays until it is off air.
		connect(remove, &QAction::triggered, this, [this, id] { removeCue(id); });
	}
	menu.exec(list_->viewport()->mapToGlobal(at));
}

void PlayerDock::editCue(const QString &id)
{
	if (!controller_)
		return;
	const Cue *c = controller_->rundown().cue(id);
	if (!c)
		return;
	CueDialog dialog(*c, text("Cue.Edit.Title"), this);
	if (dialog.exec() == QDialog::Accepted && controller_)
		controller_->editCue(dialog.cue());
}

void PlayerDock::addFiles()
{
	const QStringList paths = QFileDialog::getOpenFileNames(this, text("Dock.AddTitle"), QString(), text("Dock.MediaFilter"));
	if (controller_)
		controller_->addFiles(paths);
}

void PlayerDock::removeCue(const QString &id)
{
	if (!controller_)
		return;
	const Cue *c = controller_->rundown().cue(id);
	if (!c)
		return;
	if (look::confirm(this, text("Remove.Title"), text("Remove.Text").arg(c->name), text("Common.Delete")) && controller_)
		controller_->removeCue(id);
}

void PlayerDock::refreshTransition()
{
	if (!controller_)
		return;
	const QString own = controller_->rundown().transition;
	const QStringList names = obsTransitions();
	const QString current = obsCurrentTransition();
	// Its own one, while OBS has it; otherwise Follow Program, as the Player does.
	const bool hasOwn = !own.isEmpty() && names.contains(own);
	const QSignalBlocker block(transition_);
	transition_->clear();
	transition_->addItem(text("Dock.Transition.Follow"), QString());
	transition_->setItemData(0, text("Dock.Transition.Follow.Tip").arg(current), Qt::ToolTipRole);
	for (const auto &name : names)
		transition_->addItem(name, name);
	transition_->setCurrentIndex(hasOwn ? transition_->findData(own) : 0);
	transition_->setToolTip(hasOwn ? text("Dock.Transition.Own.Tip").arg(own) : text("Dock.Transition.Follow.Tip").arg(current));
}

CueTable *PlayerDock::showTable()
{
	if (!controller_)
		return nullptr;
	if (!table_) {
		// A utility window: it stays above OBS while the operator works in the panel.
		auto *dialog = new CueTable(controller_, window());
		dialog->setWindowFlags(Qt::Tool | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowMinMaxButtonsHint |
				       Qt::WindowCloseButtonHint);
		dialog->setAttribute(Qt::WA_DeleteOnClose);
		table_ = dialog;
	}
	table_->show();
	table_->raise();
	table_->activateWindow();
	return table_;
}

void PlayerDock::shutdown()
{
	progressTimer_->stop();
	clock_->stop();
	player_ = nullptr;
	if (auto *rows = dynamic_cast<CueRowDelegate *>(list_->itemDelegate()))
		rows->setPlayer(nullptr);
	delete table_.data();
}

void PlayerDock::showAbout()
{
	std::unique_ptr<QDialog> dialog(about::createDialog(
		this, {QStringLiteral("CuePlayer"), QStringLiteral(CUEPLAYER_VERSION), QStringLiteral(CUEPLAYER_TESTED_OBS),
		       QString::fromUtf8(obs_get_version_string()), QStringLiteral("https://github.com/YearNorth/cue-player"),
		       look::styleSheet()}));
	dialog->exec();
}

} // namespace cueplayer
