// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "model/rundown.hpp"

#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>

namespace cueplayer {

namespace {
constexpr int kVersion = 1;
} // namespace

QString endActionKey(EndAction action)
{
	switch (action) {
	case EndAction::Hold:
		return QStringLiteral("hold");
	case EndAction::Loop:
		return QStringLiteral("loop");
	case EndAction::Next:
		return QStringLiteral("next");
	case EndAction::Stop:
		break;
	}
	return QStringLiteral("stop");
}

EndAction endActionFromKey(const QString &key)
{
	if (key == QLatin1String("hold"))
		return EndAction::Hold;
	if (key == QLatin1String("loop"))
		return EndAction::Loop;
	if (key == QLatin1String("next"))
		return EndAction::Next;
	return EndAction::Stop;
}

bool isImageFile(const QString &path)
{
	static const QStringList suffixes = {QStringLiteral("png"),  QStringLiteral("jpg"), QStringLiteral("jpeg"),
					     QStringLiteral("gif"),  QStringLiteral("bmp"), QStringLiteral("tga"),
					     QStringLiteral("webp"), QStringLiteral("psd"), QStringLiteral("jxr")};
	const int dot = path.lastIndexOf(QLatin1Char('.'));
	return dot >= 0 && suffixes.contains(path.mid(dot + 1).toLower());
}

bool Cue::isImage() const
{
	return isImageFile(path);
}

bool Cue::operator==(const Cue &o) const
{
	return id == o.id && number == o.number && name == o.name && path == o.path && inMs == o.inMs &&
	       outMs == o.outMs && fadeInMs == o.fadeInMs && fadeOutMs == o.fadeOutMs && gainDb == o.gainDb && durationMs == o.durationMs &&
	       end == o.end;
}

QString newCueId()
{
	return QStringLiteral("cue-%1-%2")
		.arg(QDateTime::currentMSecsSinceEpoch(), 0, 36)
		.arg(QRandomGenerator::global()->generate() & 0xffffff, 0, 36);
}

const Cue *Rundown::cue(const QString &id) const
{
	const int i = indexOf(id);
	return i < 0 ? nullptr : &cues[i];
}

Cue *Rundown::cue(const QString &id)
{
	const int i = indexOf(id);
	return i < 0 ? nullptr : &cues[i];
}

int Rundown::indexOf(const QString &id) const
{
	if (id.isEmpty())
		return -1;
	for (int i = 0; i < cues.size(); ++i)
		if (cues[i].id == id)
			return i;
	return -1;
}

QString Rundown::after(const QString &id) const
{
	const int i = indexOf(id);
	return i >= 0 && i + 1 < cues.size() ? cues[i + 1].id : QString();
}

QString Rundown::before(const QString &id) const
{
	const int i = indexOf(id);
	return i > 0 ? cues[i - 1].id : QString();
}

QStringList Rundown::addFiles(const QStringList &paths)
{
	int highest = 0;
	for (const auto &c : cues) {
		bool ok = false;
		const int n = c.number.toInt(&ok);
		if (ok && n > highest)
			highest = n;
	}
	int at = indexOf(ready);
	at = at < 0 ? int(cues.size()) : at + 1;
	QStringList ids;
	for (const auto &path : paths) {
		Cue c;
		c.id = newCueId();
		c.number = QString::number(++highest);
		c.name = QFileInfo(path).completeBaseName();
		c.path = path;
		cues.insert(at++, c);
		ids.append(c.id);
	}
	if (ready.isEmpty() && !ids.isEmpty())
		ready = ids.first();
	return ids;
}

void Rundown::remove(const QString &id)
{
	const int i = indexOf(id);
	if (i < 0)
		return;
	if (ready == id) {
		const QString next = after(id);
		ready = next.isEmpty() ? before(id) : next;
	}
	if (onAir == id)
		onAir.clear();
	cues.remove(i);
}

void Rundown::move(const QString &id, int index)
{
	const int from = indexOf(id);
	if (from < 0)
		return;
	const Cue c = cues.takeAt(from);
	cues.insert(qBound(0, index, int(cues.size())), c);
}

QByteArray Rundown::toJson() const
{
	QJsonArray list;
	for (const auto &c : cues) {
		QJsonObject o;
		o[QStringLiteral("id")] = c.id;
		o[QStringLiteral("number")] = c.number;
		o[QStringLiteral("name")] = c.name;
		o[QStringLiteral("path")] = c.path;
		o[QStringLiteral("inMs")] = double(c.inMs);
		o[QStringLiteral("outMs")] = double(c.outMs);
		o[QStringLiteral("fadeInMs")] = double(c.fadeInMs);
		o[QStringLiteral("fadeOutMs")] = double(c.fadeOutMs);
		o[QStringLiteral("gainDb")] = c.gainDb;
		if (c.durationMs > 0)
			o[QStringLiteral("durationMs")] = double(c.durationMs);
		o[QStringLiteral("end")] = endActionKey(c.end);
		list.append(o);
	}
	QJsonObject root;
	root[QStringLiteral("version")] = kVersion;
	root[QStringLiteral("cues")] = list;
	// What was on air becomes ready at the next load: nothing restarts by itself.
	root[QStringLiteral("ready")] = onAir.isEmpty() ? ready : onAir;
	root[QStringLiteral("transition")] = transition;
	root[QStringLiteral("advance")] = advance;
	return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

Rundown Rundown::fromJson(const QByteArray &json)
{
	Rundown r;
	const QJsonObject root = QJsonDocument::fromJson(json).object();
	if (root.isEmpty())
		return r;
	for (const auto &v : root.value(QStringLiteral("cues")).toArray()) {
		const QJsonObject o = v.toObject();
		Cue c;
		c.id = o.value(QStringLiteral("id")).toString();
		if (c.id.isEmpty() || r.indexOf(c.id) >= 0)
			c.id = newCueId();
		c.number = o.value(QStringLiteral("number")).toString();
		c.name = o.value(QStringLiteral("name")).toString();
		c.path = o.value(QStringLiteral("path")).toString();
		c.inMs = qMax<qint64>(0, qint64(o.value(QStringLiteral("inMs")).toDouble()));
		c.outMs = qMax<qint64>(0, qint64(o.value(QStringLiteral("outMs")).toDouble()));
		c.fadeInMs = qMax<qint64>(0, qint64(o.value(QStringLiteral("fadeInMs")).toDouble()));
		c.fadeOutMs = qMax<qint64>(0, qint64(o.value(QStringLiteral("fadeOutMs")).toDouble()));
		c.gainDb = o.value(QStringLiteral("gainDb")).toDouble();
		c.durationMs = qMax<qint64>(0, qint64(o.value(QStringLiteral("durationMs")).toDouble()));
		c.end = endActionFromKey(o.value(QStringLiteral("end")).toString());
		r.cues.append(c);
	}
	r.ready = root.value(QStringLiteral("ready")).toString();
	if (r.indexOf(r.ready) < 0)
		r.ready = r.cues.isEmpty() ? QString() : r.cues.first().id;
	r.transition = root.value(QStringLiteral("transition")).toString();
	r.advance = root.value(QStringLiteral("advance")).toBool(true);
	return r;
}

} // namespace cueplayer
