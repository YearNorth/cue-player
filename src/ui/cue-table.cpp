// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The table's look and behaviour (position to drag, selection boxes, combos in cells) come from
// TimeManager's timer-table.cpp, itself from QuickOverlay's rundown-dialog.cpp.
#include "ui/cue-table.hpp"
#include "controller/player-controller.hpp"
#include "ui/cue-dialog.hpp"
#include "ui/look.hpp"

#include <obs-module.h>

#include <QApplication>
#include <QComboBox>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <functional>

namespace cueplayer {

namespace {
QString text(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

enum Column {
	OrderColumn,
	CheckColumn,
	NumberColumn,
	NameColumn,
	FileColumn,
	InColumn,
	OutColumn,
	FadeInColumn,
	FadeOutColumn,
	GainColumn,
	EndColumn,
	ColumnCount
};

// Rows move by dragging their position: the drop tells where, the table moves nothing itself, and
// the cues' order comes back with the rebuild.
class Table final : public QTableWidget {
public:
	std::function<void(int from, int to)> moved;

protected:
	void startDrag(Qt::DropActions actions) override
	{
		if (currentColumn() == OrderColumn)
			QTableWidget::startDrag(actions);
	}
	void dropEvent(QDropEvent *event) override
	{
		const int from = currentRow();
		const QModelIndex target = indexAt(event->position().toPoint());
		int insert = rowCount();
		if (target.isValid())
			insert = dropIndicatorPosition() == QAbstractItemView::BelowItem ? target.row() + 1 : target.row();
		const int to = insert > from ? insert - 1 : insert;
		event->setDropAction(Qt::IgnoreAction);
		event->accept();
		if (event->source() == this && from >= 0 && to >= 0 && to < rowCount() && from != to && moved)
			moved(from, to);
	}
};

// A box drawn the same in cells and in the column's title: empty, a filled square (some rows),
// a check mark.
void paintCheck(QPainter *p, const QRect &area, Qt::CheckState state, bool enabled = true)
{
	const qreal side = 14;
	const QRectF box(area.center().x() - side / 2 + 1, area.center().y() - side / 2 + 1, side, side);
	p->save();
	p->setRenderHint(QPainter::Antialiasing);
	if (state == Qt::Checked) {
		p->setPen(Qt::NoPen);
		p->setBrush(enabled ? look::accent : look::faint);
		p->drawRoundedRect(box, 3, 3);
		QPainterPath mark;
		mark.moveTo(box.left() + side * 0.24, box.top() + side * 0.52);
		mark.lineTo(box.left() + side * 0.43, box.top() + side * 0.71);
		mark.lineTo(box.left() + side * 0.77, box.top() + side * 0.31);
		p->setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p->setBrush(Qt::NoBrush);
		p->drawPath(mark);
	} else {
		p->setPen(QPen(enabled ? look::muted : look::faint, 1.2));
		p->setBrush(look::surfaceHigh);
		p->drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
		if (state == Qt::PartiallyChecked) {
			p->setPen(Qt::NoPen);
			p->setBrush(look::accent);
			p->drawRoundedRect(box.adjusted(3.5, 3.5, -3.5, -3.5), 1.5, 1.5);
		}
	}
	p->restore();
}

// Cells with a box: ticked with a click anywhere in the cell.
class CheckDelegate final : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		QStyleOptionViewItem opt(option);
		initStyleOption(&opt, index);
		opt.features &= ~QStyleOptionViewItem::HasCheckIndicator;
		opt.text.clear();
		const QWidget *w = option.widget;
		(w ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);
		if (index.data(Qt::CheckStateRole).isValid())
			paintCheck(p, option.rect, Qt::CheckState(index.data(Qt::CheckStateRole).toInt()),
				   index.flags() & Qt::ItemIsUserCheckable);
	}

protected:
	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &, const QModelIndex &index) override
	{
		if (!(index.flags() & Qt::ItemIsUserCheckable))
			return false;
		bool toggle = false;
		if (event->type() == QEvent::MouseButtonRelease)
			toggle = static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton;
		else if (event->type() == QEvent::KeyPress)
			toggle = static_cast<QKeyEvent *>(event)->key() == Qt::Key_Space;
		else if (event->type() == QEvent::MouseButtonDblClick)
			return true;
		if (!toggle)
			return false;
		const auto state = Qt::CheckState(index.data(Qt::CheckStateRole).toInt());
		return model->setData(index, state == Qt::Checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
	}
};

// The column titles, with the selection's box over the selection column.
class CheckHeader final : public QHeaderView {
public:
	CheckHeader() : QHeaderView(Qt::Horizontal) {}
	std::function<Qt::CheckState()> state;
	std::function<void()> clicked;

protected:
	void paintSection(QPainter *p, const QRect &rect, int logicalIndex) const override
	{
		p->save();
		QHeaderView::paintSection(p, rect, logicalIndex);
		p->restore();
		if (logicalIndex == CheckColumn && state)
			paintCheck(p, rect, state());
	}
	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton && logicalIndexAt(event->position().toPoint()) == CheckColumn) {
			if (clicked)
				clicked();
			return;
		}
		QHeaderView::mousePressEvent(event);
	}
	void mouseDoubleClickEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton && logicalIndexAt(event->position().toPoint()) == CheckColumn) {
			if (clicked)
				clicked();
			return;
		}
		QHeaderView::mouseDoubleClickEvent(event);
	}
};

// What the table shows: it is rebuilt only when it changes.
QByteArray signature(const Rundown &r)
{
	QByteArray s = r.onAir.toUtf8() + '\x1d' + r.ready.toUtf8();
	for (const Cue &c : r.cues)
		s += '\x1c' + c.id.toUtf8() + '\x1f' + c.number.toUtf8() + '\x1f' + c.name.toUtf8() + '\x1f' + c.path.toUtf8() +
		     '\x1f' + QByteArray::number(c.inMs) + '\x1f' + QByteArray::number(c.outMs) + '\x1f' +
		     QByteArray::number(c.fadeInMs) + '\x1f' + QByteArray::number(c.fadeOutMs) + '\x1f' +
		     QByteArray::number(c.gainDb) + '\x1f' + endActionKey(c.end).toUtf8() + '\x1f' +
		     QByteArray::number(c.durationMs);
	return s;
}

// A point in the file or a length: m:ss.cc, or h:mm:ss.cc from an hour.
QString timeText(qint64 ms)
{
	const qint64 cs = (qMax<qint64>(0, ms) + 5) / 10;
	const qint64 s = cs / 100;
	const qint64 h = s / 3600;
	const QString rest = QStringLiteral("%1.%2").arg(s % 60, 2, 10, QLatin1Char('0')).arg(cs % 100, 2, 10, QLatin1Char('0'));
	if (h)
		return QStringLiteral("%1:%2:%3").arg(h).arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(rest);
	return QStringLiteral("%1:%2").arg(s / 60).arg(rest);
}

// Seconds ("2.5", "2,5"), m:ss or h:mm:ss, with decimals: -1 when it is none of them. Empty: 0.
qint64 parseTime(const QString &value)
{
	QString v = value.trimmed();
	v.replace(QLatin1Char(','), QLatin1Char('.'));
	if (v.isEmpty())
		return 0;
	static const QRegularExpression form(QStringLiteral("^(?:(?:(\\d+):)?(\\d+):)?(\\d+(?:\\.\\d*)?)$"));
	const auto m = form.match(v);
	if (!m.hasMatch())
		return -1;
	const double seconds = m.captured(1).toDouble() * 3600.0 + m.captured(2).toDouble() * 60.0 + m.captured(3).toDouble();
	return qint64(std::llround(seconds * 1000.0));
}

QString gainText(double db)
{
	return QStringLiteral("%1 dB").arg(db, 0, 'f', 1);
}

// "-3", "-3.5 dB", "+2": -999 when it is not a number.
double parseGain(const QString &value)
{
	QString v = value.trimmed();
	v.replace(QLatin1Char(','), QLatin1Char('.'));
	v.remove(QRegularExpression(QStringLiteral("\\s*dB$"), QRegularExpression::CaseInsensitiveOption));
	v.replace(QStringLiteral("−"), QStringLiteral("-"));
	bool ok = false;
	const double db = v.toDouble(&ok);
	return ok ? qBound(-60.0, db, 12.0) : -999.0;
}
} // namespace

CueTable::CueTable(PlayerController *controller, QWidget *parent) : QDialog(parent), controller_(controller)
{
	setWindowTitle(text("Table.Title"));
	setStyleSheet(look::styleSheet() + QStringLiteral(R"(
QTableWidget { background: #1c1d23; gridline-color: #2d2f37; border: 1px solid #3f424e; border-radius: 4px; selection-background-color: #383b45; selection-color: #e9eaf0; }
QTableWidget QComboBox { border: 0; border-radius: 0; background: transparent; padding: 0 4px; min-height: 0; }
QHeaderView { background: #1c1d23; border: 0; }
QHeaderView::section { background: #23242b; color: #a0a3b4; border: 0; border-right: 1px solid #2d2f37; border-bottom: 1px solid #3f424e; padding: 4px 6px; font-weight: 600; }
QPushButton:disabled { color: #6e7180; background: #292a31; border-color: #363842; }
)"));
	setModal(false);
	setWindowFlag(Qt::WindowContextHelpButtonHint, false);
	resize(1080, 420);

	// ---- Toolbar: rows
	auto *addRowButton = look::iconButton(look::icon::rowAdd, text("Table.AddRow.Tip"), QStringLiteral("+"));
	removeRows_ = look::iconButton(look::icon::rowRemove, text("Table.RemoveRows.Tip"), QStringLiteral("-"));
	auto *status = new QLabel;
	status->setObjectName("muted");
	auto *top = new QHBoxLayout;
	top->setSpacing(6);
	top->addWidget(addRowButton);
	top->addWidget(removeRows_);
	top->addSpacing(8);
	top->addWidget(status, 1);

	// ---- Table
	auto *table = new Table;
	table_ = table;
	auto *header = new CheckHeader;
	table_->setHorizontalHeader(header);
	header->state = [this] {
		const int count = int(checkedCues().size());
		if (count == 0)
			return Qt::Unchecked;
		return count >= table_->rowCount() ? Qt::Checked : Qt::PartiallyChecked;
	};
	header->clicked = [this] {
		const bool all = table_->rowCount() > 0 && checkedCues().size() >= table_->rowCount();
		checked_.clear();
		updating_ = true;
		for (int r = 0; r < table_->rowCount(); ++r) {
			if (!all)
				checked_.insert(cueAt(r));
			if (auto *check = table_->item(r, CheckColumn))
				check->setCheckState(all ? Qt::Unchecked : Qt::Checked);
		}
		updating_ = false;
		refreshSelection();
	};
	table_->setItemDelegateForColumn(CheckColumn, new CheckDelegate(table_));
	table_->verticalHeader()->hide();
	table_->setDragEnabled(true);
	table_->setDragDropMode(QAbstractItemView::InternalMove);
	table_->setDefaultDropAction(Qt::MoveAction);
	table_->setDragDropOverwriteMode(false);
	table_->setDropIndicatorShown(true);
	table->moved = [this](int from, int to) {
		const QString id = cueAt(from);
		QTimer::singleShot(0, controller_, [c = controller_, id, to] {
			if (c)
				c->moveCue(id, to);
		});
	};
	table_->setSelectionBehavior(QAbstractItemView::SelectItems);
	table_->setContextMenuPolicy(Qt::CustomContextMenu);
	table_->horizontalHeader()->setStretchLastSection(true);
	table_->horizontalHeader()->setHighlightSections(false);

	auto *hint = new QLabel(text("Table.Hint"));
	hint->setObjectName("muted");
	hint->setWordWrap(true);
	auto *close = new QPushButton(text("Table.Close"));
	close->setAutoDefault(false);
	auto *bottom = new QHBoxLayout;
	bottom->addWidget(hint, 1);
	bottom->addWidget(close);

	auto *column = new QVBoxLayout(this);
	column->setContentsMargins(10, 10, 10, 10);
	column->setSpacing(8);
	column->addLayout(top);
	column->addWidget(table_, 1);
	column->addLayout(bottom);

	connect(addRowButton, &QPushButton::clicked, this, &CueTable::addFiles);
	connect(removeRows_, &QPushButton::clicked, this, [this] {
		QStringList ids = checkedCues();
		if (ids.isEmpty() && !cueAt(table_->currentRow()).isEmpty())
			ids.append(cueAt(table_->currentRow()));
		removeRows(ids);
	});
	connect(close, &QPushButton::clicked, this, &QDialog::close);

	// A cell written or a box ticked.
	connect(table_, &QTableWidget::cellChanged, this, [this, status](int row, int column) {
		if (updating_ || !controller_)
			return;
		const QString id = cueAt(row);
		auto *cell = table_->item(row, column);
		if (!cell)
			return;
		if (column == CheckColumn) {
			if (cell->checkState() == Qt::Checked)
				checked_.insert(id);
			else
				checked_.remove(id);
			refreshSelection();
			return;
		}
		const QString value = cell->text();
		std::function<void(Cue &)> change;
		QString error;
		bool own = false; // Number and name are the row's own; other values go to the selection.
		switch (column) {
		case NumberColumn:
			own = true;
			change = [number = value.trimmed()](Cue &c) { c.number = number; };
			break;
		case NameColumn:
			own = true;
			if (!value.trimmed().isEmpty())
				change = [name = value.trimmed()](Cue &c) { c.name = name; };
			break;
		case InColumn:
		case OutColumn:
		case FadeInColumn:
		case FadeOutColumn: {
			// Out: empty, 0, the word for it or the file's length itself means the end of the file.
			const bool end = column == OutColumn && (value.trimmed() == text("Table.OutEnd") ||
								 value.trimmed() == text("Table.ImageHold"));
			qint64 ms = end ? 0 : parseTime(value);
			if (column == OutColumn && ms > 0) {
				const Cue *c = controller_->rundown().cue(id);
				if (c && c->durationMs > 0 && ms >= c->durationMs - 10)
					ms = 0;
			}
			if (ms < 0) {
				error = text("Table.Invalid.Time");
				break;
			}
			if (column == InColumn)
				change = [ms](Cue &c) { c.inMs = ms; };
			else if (column == OutColumn)
				change = [ms](Cue &c) { c.outMs = ms; };
			else if (column == FadeInColumn)
				change = [ms](Cue &c) { c.fadeInMs = ms; };
			else
				change = [ms](Cue &c) { c.fadeOutMs = ms; };
			break;
		}
		case GainColumn: {
			const double db = parseGain(value);
			if (db < -100.0)
				error = text("Table.Invalid.Gain");
			else
				change = [db](Cue &c) { c.gainDb = db; };
			break;
		}
		default:
			break;
		}
		status->setText(error);
		if (change) {
			const QStringList ids = own ? QStringList{id} : targetsFor(id);
			QTimer::singleShot(0, this, [this, ids, change] {
				if (controller_)
					controller_->editCues(ids, change);
			});
		} else {
			shown_.clear(); // Back to what the cue has.
			QTimer::singleShot(0, this, &CueTable::rebuild);
		}
	});
	connect(table_, &QTableWidget::currentCellChanged, this, [this] { refreshSelection(); });
	connect(table_, &QWidget::customContextMenuRequested, this, &CueTable::showCellMenu);
	connect(controller, &PlayerController::stateChanged, this, &CueTable::rebuild);
	rebuild();
}

QString CueTable::cueAt(int row) const
{
	const auto *order = table_->item(row, OrderColumn);
	return order ? order->data(Qt::UserRole).toString() : QString();
}

QStringList CueTable::checkedCues() const
{
	QStringList ids;
	if (controller_)
		for (const Cue &c : controller_->rundown().cues)
			if (checked_.contains(c.id))
				ids.append(c.id);
	return ids;
}

QStringList CueTable::targetsFor(const QString &cueId) const
{
	return checked_.contains(cueId) ? checkedCues() : QStringList{cueId};
}

void CueTable::refreshSelection()
{
	table_->horizontalHeader()->viewport()->update();
	removeRows_->setEnabled(controller_ && (!checkedCues().isEmpty() || !cueAt(table_->currentRow()).isEmpty()));
}

void CueTable::rebuild()
{
	if (!controller_)
		return;
	const Rundown &rundown = controller_->rundown();
	QSet<QString> alive;
	for (const Cue &c : rundown.cues)
		alive.insert(c.id);
	checked_ &= alive;
	const QByteArray now = signature(rundown);
	if (now == shown_) {
		refreshSelection();
		return;
	}
	shown_ = now;
	const QString current = cueAt(table_->currentRow());
	const int currentColumn = table_->currentColumn();
	updating_ = true;
	table_->setRowCount(0); // Also forgets a dragged order: the cues' is the order.
	table_->setColumnCount(ColumnCount);
	table_->setRowCount(int(rundown.cues.size()));
	table_->setHorizontalHeaderLabels({QStringLiteral("#"), QString(), text("Cue.Number"), text("Cue.Name"),
					   text("Cue.File"), text("Cue.In"), text("Cue.Out"), text("Cue.FadeIn"),
					   text("Cue.FadeOut"), text("Cue.Gain"), text("Cue.End")});
	table_->horizontalHeaderItem(CheckColumn)->setToolTip(text("Table.Check.Tip"));
	table_->horizontalHeaderItem(InColumn)->setToolTip(text("Cue.In.Tip"));
	table_->horizontalHeaderItem(OutColumn)->setToolTip(text("Cue.Out.Tip"));
	table_->horizontalHeaderItem(FadeInColumn)->setToolTip(text("Cue.FadeIn.Tip"));
	table_->horizontalHeaderItem(FadeOutColumn)->setToolTip(text("Cue.FadeOut.Tip"));
	table_->horizontalHeaderItem(GainColumn)->setToolTip(text("Cue.Gain.Tip"));
	table_->horizontalHeaderItem(EndColumn)->setToolTip(text("Cue.End.Tip"));

	for (int row = 0; row < rundown.cues.size(); ++row) {
		const Cue &c = rundown.cues[row];
		const QString id = c.id;
		auto *order = new QTableWidgetItem(QString::number(row + 1));
		order->setData(Qt::UserRole, id);
		order->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
		order->setTextAlignment(Qt::AlignCenter);
		// The cue on air and the cue ready, in the panel's colours.
		order->setForeground(id == rundown.onAir ? look::onAir : id == rundown.ready ? look::pending : look::muted);
		order->setToolTip(text("Table.Order.Tip"));
		table_->setItem(row, OrderColumn, order);

		auto *check = new QTableWidgetItem;
		check->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
		check->setCheckState(checked_.contains(id) ? Qt::Checked : Qt::Unchecked);
		table_->setItem(row, CheckColumn, check);

		table_->setItem(row, NumberColumn, new QTableWidgetItem(c.number));
		table_->setItem(row, NameColumn, new QTableWidgetItem(c.name));
		auto *file = new QTableWidgetItem(QFileInfo(c.path).fileName());
		file->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
		file->setForeground(QFileInfo::exists(c.path) ? look::muted : look::onAir);
		file->setToolTip(QFileInfo::exists(c.path) ? c.path : text("Table.Missing.Tip").arg(c.path));
		table_->setItem(row, FileColumn, file);
		// A picture: no In point, no sound; Out is how long it stays on air, if it is not until the
		// next TAKE.
		const bool image = c.isImage();
		auto cellFor = [image](const QString &value) {
			auto *cell = new QTableWidgetItem(image ? QStringLiteral("—") : value);
			if (image) {
				cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
				cell->setForeground(look::muted);
				cell->setToolTip(text("Table.Image.Tip"));
			}
			return cell;
		};
		table_->setItem(row, InColumn, cellFor(timeText(c.inMs)));
		// Out: its time in the file; at the end of the file, the file's length (as soon as it is read).
		auto *out = new QTableWidgetItem(c.outMs > 0     ? timeText(c.outMs)
						 : image	   ? text("Table.ImageHold")
						 : c.durationMs > 0 ? timeText(c.durationMs)
								    : text("Table.OutEnd"));
		if (c.outMs <= 0)
			out->setToolTip(text(image ? "Table.ImageHold.Tip" : "Table.OutEnd.Tip"));
		table_->setItem(row, OutColumn, out);
		table_->setItem(row, FadeInColumn, cellFor(timeText(c.fadeInMs)));
		table_->setItem(row, FadeOutColumn, cellFor(timeText(c.fadeOutMs)));
		table_->setItem(row, GainColumn, cellFor(gainText(c.gainDb)));

		auto *end = new QComboBox;
		end->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		end->setMinimumContentsLength(6);
		end->addItem(text("End.Stop"), int(EndAction::Stop));
		end->addItem(text("End.Hold"), int(EndAction::Hold));
		end->addItem(text("End.Loop"), int(EndAction::Loop));
		end->addItem(text("End.Next"), int(EndAction::Next));
		end->setCurrentIndex(end->findData(int(c.end)));
		table_->setCellWidget(row, EndColumn, end);
		connect(end, &QComboBox::activated, this, [this, end, id](int index) {
			const auto value = EndAction(end->itemData(index).toInt());
			const QStringList ids = targetsFor(id);
			// After the combo's signal: the rebuild replaces the combo.
			QTimer::singleShot(0, this, [this, ids, value] {
				if (controller_)
					controller_->editCues(ids, [value](Cue &x) { x.end = value; });
			});
		});
	}
	// Wide enough for the values and for the titles, which are not cut.
	table_->setColumnWidth(OrderColumn, 36);
	table_->setColumnWidth(CheckColumn, 32);
	table_->setColumnWidth(NumberColumn, 60);
	table_->setColumnWidth(NameColumn, 180);
	table_->setColumnWidth(FileColumn, 180);
	for (int c = InColumn; c < EndColumn; ++c) {
		table_->resizeColumnToContents(c);
		const int title = table_->horizontalHeader()->fontMetrics().horizontalAdvance(table_->horizontalHeaderItem(c)->text()) +
				  24; // The title's padding.
		table_->setColumnWidth(c, qMax(qMax(table_->columnWidth(c), title), 80));
	}
	updating_ = false;
	for (int r = 0; r < table_->rowCount(); ++r)
		if (cueAt(r) == current)
			table_->setCurrentCell(r, qMax(0, currentColumn));
	refreshSelection();
}

void CueTable::focusCue(const QString &cueId)
{
	rebuild();
	for (int r = 0; r < table_->rowCount(); ++r)
		if (cueAt(r) == cueId) {
			table_->setCurrentCell(r, NameColumn);
			table_->scrollToItem(table_->item(r, NameColumn));
			return;
		}
}

void CueTable::addFiles()
{
	if (!controller_)
		return;
	// After the current row: it becomes ready, and new cues go after the cue ready.
	const QString after = cueAt(table_->currentRow());
	const QStringList paths = QFileDialog::getOpenFileNames(this, text("Dock.AddTitle"), QString(), text("Dock.MediaFilter"));
	if (paths.isEmpty() || !controller_)
		return;
	if (!after.isEmpty())
		controller_->select(after);
	controller_->addFiles(paths);
}

void CueTable::removeRows(const QStringList &requested)
{
	if (!controller_)
		return;
	// The cue on air stays until it is off air.
	QStringList ids;
	for (const QString &id : requested)
		if (id != controller_->rundown().onAir)
			ids.append(id);
	if (ids.isEmpty())
		return;
	QString question = text("Table.RemoveRows.Confirm").arg(ids.size());
	if (ids.size() == 1)
		if (const Cue *c = controller_->rundown().cue(ids.first()))
			question = text("Remove.Text").arg(c->name);
	if (!look::confirm(this, text("Table.Title"), question, text("Common.Delete")) || !controller_)
		return;
	for (const auto &id : ids) {
		checked_.remove(id);
		controller_->removeCue(id);
	}
}

void CueTable::showCellMenu(const QPoint &at)
{
	if (!controller_)
		return;
	const int row = table_->rowAt(at.y());
	const QString id = cueAt(row);
	QMenu menu(this);
	menu.setStyleSheet(look::styleSheet());
	// As TimeManager's Scaletta: new cues, the row's commands, Delete apart.
	connect(menu.addAction(text("Menu.Add")), &QAction::triggered, this, &CueTable::addFiles);
	if (!id.isEmpty()) {
		if (const Cue *c = controller_->rundown().cue(id); c && !QFileInfo::exists(c->path))
			connect(menu.addAction(text("Menu.Relink")), &QAction::triggered, this,
				[this, id] { relinkCue(this, controller_, id); });
		connect(menu.addAction(text("Menu.Duplicate")), &QAction::triggered, controller_,
			[c = controller_, id] { c->duplicateCue(id); });
		auto *up = menu.addAction(text("Menu.MoveUp"));
		up->setEnabled(row > 0);
		connect(up, &QAction::triggered, controller_, [c = controller_, id, row] { c->moveCue(id, row - 1); });
		auto *down = menu.addAction(text("Menu.MoveDown"));
		down->setEnabled(row + 1 < table_->rowCount());
		connect(down, &QAction::triggered, controller_, [c = controller_, id, row] { c->moveCue(id, row + 1); });
		menu.addSeparator();
		auto *remove = menu.addAction(text("Menu.Remove") + QStringLiteral("…")); // "…": it asks first.
		remove->setEnabled(id != controller_->rundown().onAir);
		connect(remove, &QAction::triggered, this, [this, id] { removeRows(targetsFor(id)); });
	}
	menu.exec(table_->viewport()->mapToGlobal(at));
}

} // namespace cueplayer
