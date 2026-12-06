// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// The panel's look, from EasyMatrix (as QuickOverlay has it): its own style sheet on the panel and
// its dialogs only (the rest of OBS keeps its theme), and line icons drawn as SVG and recoloured
// on the fly.
#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

class QPushButton;
class QWidget;

namespace cueplayer::look {

extern const QColor surface;
extern const QColor surfaceHigh;
extern const QColor line;
extern const QColor text;
extern const QColor muted;
extern const QColor accent;
extern const QColor faint;
extern const QColor live;    // Preview green.
extern const QColor onAir;   // Program red: what is on air.
extern const QColor pending; // Orange: what waits for TAKE.
extern const QColor warning; // Amber of the YearNorth palette: a timer near its end.

// Applied with setStyleSheet() on the panel and on each dialog it opens.
QString styleSheet();

namespace icon {
extern const char *info;
extern const char *plus;
extern const char *previous;
extern const char *next;
extern const char *trash;
extern const char *reset;
extern const char *minus;
extern const char *editor; // EasyMatrix's layers: the styles' editor.
extern const char *clear;  // EasyMatrix's cross: Clear.
extern const char *lists;  // QuickOverlay's list: the Scaletta.
extern const char *rowAdd;
extern const char *rowRemove;
// OBS's eye (the visibility of a source in its Sources list), filled: the Push Message on air.
extern const char *eye;
// A speech bubble: the Push Message.
extern const char *message;
// Start and pause, as a media player's: the timer's time runs or stops.
extern const char *play;
extern const char *pause;
} // namespace icon

// Text colour, and a faint version for disabled buttons.
QIcon lineIcon(const char *body);
// For a checkable button: grey when off, white when on (on the button's red).
QIcon toggleIcon(const char *body);
// Square 26 x 26 icon button, fixed in the style sheet too, so no theme can stretch it.
QPushButton *iconButton(const char *body, const QString &description, const QString &fallbackText);
// Re-reads the style sheet after a property the sheet selects on has changed.
void setStyleProperty(QWidget *widget, const char *name, const QString &value);
// The suite's confirmation, as EasyMatrix's: a warning, the question, the button saying what it
// does ("Delete") and Cancel, which is the default. True when the action is chosen.
bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &action);

} // namespace cueplayer::look
