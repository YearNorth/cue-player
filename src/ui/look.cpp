// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// Style sheet, palette and icons adapted from the EasyMatrix panel (matrix-dock.cpp), through
// QuickOverlay's look.cpp. The start button is green as EasyMatrix's Preview, the message on
// screen red as what is on air.
#include "ui/look.hpp"

#include <obs-module.h>

#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QVariant>

namespace cueplayer::look {

const QColor surface(0x2D, 0x2F, 0x37);
const QColor surfaceHigh(0x38, 0x3B, 0x45);
const QColor line(0x3F, 0x42, 0x4E);
const QColor text(0xE9, 0xEA, 0xF0);
const QColor muted(0xA0, 0xA3, 0xB4);
const QColor accent(0x4C, 0x7F, 0xE0);
const QColor faint(0x6E, 0x71, 0x80);
const QColor live(0x2F, 0xAE, 0x3C);
const QColor onAir(0xE0, 0x39, 0x3A);
const QColor pending(0xE8, 0x93, 0x0F);
const QColor warning(0xFF, 0xB0, 0x20);

QString styleSheet()
{
	return QStringLiteral(R"(
#cuePlayer, QDialog, QMenu, QMessageBox { background: #23242b; color: #e9eaf0; }
#cuePlayer { font-size: 12px; }
QLabel { color: #e9eaf0; background: transparent; }
QPushButton, QToolButton { background: #2d2f37; color: #e9eaf0; border: 1px solid #3f424e; border-radius: 4px; padding: 3px 9px; min-height: 18px; }
QPushButton:hover, QToolButton:hover { background: #383b45; }
QPushButton:disabled, QToolButton:disabled { color: #6e7180; background: #292a31; border-color: #363842; }
QPushButton:checked, QToolButton:checked { background: #383b45; border-color: #4c7fe0; }
QPushButton:focus, QToolButton:focus { border-color: #3f424e; } /* OBS's themes mark the focused button: in the suite every button looks the same. */
QPushButton:checked:focus, QToolButton:checked:focus { border-color: #4c7fe0; }
QComboBox, QLineEdit, QSpinBox { background: #2d2f37; color: #e9eaf0; border: 1px solid #3f424e; border-radius: 4px; padding: 3px 6px; min-height: 18px; selection-background-color: #4c7fe0; }
QComboBox:hover, QLineEdit:hover, QSpinBox:hover { border-color: #4b4f5d; }
QComboBox:focus, QLineEdit:focus, QSpinBox:focus { border-color: #4c7fe0; }
QComboBox::drop-down { border: 0; width: 18px; }
QComboBox QAbstractItemView { background: #2d2f37; color: #e9eaf0; border: 1px solid #3f424e; selection-background-color: #4c7fe0; outline: 0; }
QCheckBox { color: #e9eaf0; }
QMenu { border: 1px solid #3f424e; padding: 4px; }
QMenu::item { padding: 4px 18px 4px 10px; border-radius: 3px; }
QMenu::item:selected { background: #4c7fe0; color: white; }
QMenu::item:disabled { color: #6e7180; }
QMenu::separator { height: 1px; background: #3f424e; margin: 4px 6px; }
QToolTip { background: #1a1b21; color: #e9eaf0; border: 1px solid #3f424e; }
QListWidget { background: #1c1d23; color: #e9eaf0; border: 1px solid #3f424e; border-radius: 4px; outline: 0; }
QListWidget::item { padding: 3px 6px; border-left: 3px solid transparent; }
QListWidget::item:selected { background: #383b45; color: #e9eaf0; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: #3f424e; border-radius: 4px; min-height: 24px; }
QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; }
QScrollBar::handle:horizontal { background: #3f424e; border-radius: 4px; min-width: 24px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QPushButton[iconOnly="true"] { padding: 0; min-width: 24px; max-width: 24px; min-height: 24px; max-height: 24px; }
#take { font-weight: 700; }
#take:enabled { background: #e0393a; border-color: #e0393a; color: white; }
#take:enabled:hover { background: #ef4a4b; }
#showMessage:checked { background: #e0393a; border-color: #e0393a; }
#showMessage:checked:hover { background: #ef4a4b; }
#sectionTitle { font-weight: 600; }
QTabWidget::pane { border: 1px solid #3f424e; border-radius: 4px; top: -1px; }
QTabBar::tab { background: transparent; color: #a0a3b4; border: 1px solid #3f424e; padding: 4px 12px; min-height: 18px; }
QTabBar::tab:first { border-top-left-radius: 5px; }
QTabBar::tab:last { border-top-right-radius: 5px; border-left: 0; }
QTabBar::tab:selected { background: #383b45; color: #e9eaf0; }
QDoubleSpinBox, QFontComboBox { background: #2d2f37; color: #e9eaf0; border: 1px solid #3f424e; border-radius: 4px; padding: 3px 6px; min-height: 18px; }
QDoubleSpinBox:focus { border-color: #4c7fe0; }
QWidget:disabled QLabel { color: #6e7180; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }
#notice, #muted { color: #a0a3b4; font-size: 11px; }
)");
}

namespace icon {
#define LINE(body) \
	"<g fill=\"none\" stroke=\"COLOR\" stroke-width=\"1.5\" stroke-linecap=\"round\" stroke-linejoin=\"round\">" body "</g>"
// EasyMatrix's information sign, plus and trash.
const char *info = LINE(R"(<circle cx="8" cy="8" r="6.2"/><path d="M8 7.2v4.2"/><circle cx="8" cy="4.9" r=".45"/>)");
const char *plus = LINE(R"(<path d="M8 3v10M3 8h10"/>)");
const char *previous = LINE(R"(<path d="M10 3.5L5.5 8l4.5 4.5"/>)");
const char *next = LINE(R"(<path d="M6 3.5l4.5 4.5L6 12.5"/>)");
// A speech bubble: the Push Message.
const char *message = LINE(
	R"(<path d="M2.5 3.2h11a.8.8 0 0 1 .8.8v6.4a.8.8 0 0 1-.8.8H7.6L4.6 13.6v-2.4H2.5a.8.8 0 0 1-.8-.8V4a.8.8 0 0 1 .8-.8z"/>)");
const char *minus = LINE(R"(<path d="M3 8h10"/>)");
const char *clear = LINE(R"(<path d="M4 4l8 8M12 4l-8 8"/>)");
// Three rows with bullets: the Scaletta, as in QuickOverlay.
const char *lists = LINE(
	R"(<path d="M6 4h8M6 8h8M6 12h8"/><circle cx="2.8" cy="4" r=".6"/><circle cx="2.8" cy="8" r=".6"/><circle cx="2.8" cy="12" r=".6"/>)");
// A table with a row marked, and a plus or a minus: rows of the Scaletta.
const char *rowAdd =
	LINE(R"(<rect x="1.8" y="2.8" width="9" height="10.4" rx="1"/><path d="M1.8 8h9M13.2 6v4M11.2 8h4"/>)");
const char *rowRemove = LINE(R"(<rect x="1.8" y="2.8" width="9" height="10.4" rx="1"/><path d="M1.8 8h9M11.2 8h4"/>)");
const char *editor = LINE(R"(<path d="M8 2.2l6 3.1-6 3.1-6-3.1z"/><path d="M2 8.2l6 3.1 6-3.1M2 11l6 3.1 6-3.1"/>)");
const char *trash =
	LINE(R"(<path d="M2.5 4.2h11M6.2 4.2V2.6h3.6v1.6M3.8 4.2l.7 9.2h7l.7-9.2M6.6 6.8v4.2M9.4 6.8v4.2"/>)");
// A circular arrow back to the start: reset.
const char *reset = LINE(R"(<path d="M3 8a5 5 0 1 0 1.5-3.6"/><path d="M4.2 1.8v2.8H7"/>)");
// A triangle and two bars, filled like the eye: start and pause.
const char *play = R"(<path fill="COLOR" d="M4.5 2.6v10.8a.6.6 0 0 0 .92.5l8.3-5.4a.6.6 0 0 0 0-1L5.42 2.1a.6.6 0 0 0-.92.5z"/>)";
const char *pause = R"(<rect fill="COLOR" x="3.6" y="2.5" width="3" height="11" rx=".6"/><rect fill="COLOR" x="9.4" y="2.5" width="3" height="11" rx=".6"/>)";
// The shape of OBS's visible.svg: an almond with an open centre and the pupil.
const char *eye =
	R"(<path fill="COLOR" fill-rule="evenodd" d="M8 2a8 8 0 0 0-7.74 6.01A8 8 0 0 0 8 14a8 8 0 0 0 7.74-6.01A8 8 0 0 0 8 2zm0 2a4 4 0 1 1 0 8 4 4 0 0 1 0-8z"/><circle fill="COLOR" cx="8" cy="8" r="2"/>)";
#undef LINE
} // namespace icon

namespace {
// Rendered through Qt's SVG image plugin, which OBS ships. A null pixmap means it is missing.
QPixmap svgPixmap(const char *body, const QColor &color, int points = 16)
{
	const int side = points * 2; // Drawn at 2x; Qt scales it down on standard screens.
	const QByteArray svg = QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\" width=\"") +
			       QByteArray::number(side) + "\" height=\"" + QByteArray::number(side) + "\">" +
			       QByteArray(body).replace("COLOR", color.name().toLatin1()) + "</svg>";
	QPixmap pixmap;
	if (!pixmap.loadFromData(svg, "SVG"))
		return {};
	pixmap.setDevicePixelRatio(2.0);
	return pixmap;
}
} // namespace

QIcon lineIcon(const char *body)
{
	QIcon result;
	const auto normal = svgPixmap(body, text);
	if (normal.isNull())
		return result;
	result.addPixmap(normal, QIcon::Normal);
	result.addPixmap(svgPixmap(body, faint), QIcon::Disabled);
	return result;
}

QIcon toggleIcon(const char *body)
{
	QIcon result;
	const auto off = svgPixmap(body, muted);
	if (off.isNull())
		return result;
	result.addPixmap(off, QIcon::Normal, QIcon::Off);
	result.addPixmap(svgPixmap(body, Qt::white), QIcon::Normal, QIcon::On);
	result.addPixmap(svgPixmap(body, faint), QIcon::Disabled, QIcon::Off);
	return result;
}

QPushButton *iconButton(const char *body, const QString &description, const QString &fallbackText)
{
	auto *button = new QPushButton;
	button->setProperty("iconOnly", true);
	button->setIcon(lineIcon(body));
	if (button->icon().isNull()) // Without the SVG plugin: a letter rather than a blank button.
		button->setText(fallbackText);
	button->setToolTip(description);
	button->setAccessibleName(description);
	button->setIconSize(QSize(14, 14));
	button->setFixedSize(26, 26);
	return button;
}

void setStyleProperty(QWidget *widget, const char *name, const QString &value)
{
	if (widget->property(name).toString() == value)
		return;
	widget->setProperty(name, value);
	widget->style()->unpolish(widget);
	widget->style()->polish(widget);
}

bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &action)
{
	QMessageBox box(parent);
	box.setStyleSheet(styleSheet());
	box.setIcon(QMessageBox::Warning);
	box.setWindowTitle(title);
	box.setTextFormat(Qt::PlainText); // Names are data, never markup.
	box.setText(question);
	auto *accept = box.addButton(action, QMessageBox::AcceptRole);
	auto *cancel = box.addButton(QString::fromUtf8(obs_module_text("Common.Cancel")), QMessageBox::RejectRole);
	box.setDefaultButton(cancel);
	box.exec();
	return box.clickedButton() == accept;
}

} // namespace cueplayer::look
