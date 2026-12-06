// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "model/integration.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace cueplayer::integration {

namespace {

qint64 rounded(qint64 ms, bool coarse)
{
	return coarse ? (ms + 125) / 250 * 250 : ms;
}

} // namespace

QByteArray stateJson(const Rundown &rundown, const OnAirTime &time, qint64 nowWallMs, bool coarse)
{
	QJsonArray cues;
	for (const Cue &c : rundown.cues) {
		QJsonObject cue{{"id", c.id},
				{"number", c.number},
				{"name", c.name},
				{"kind", c.isImage() ? QStringLiteral("image") : QStringLiteral("media")},
				{"end", endActionKey(c.end)},
				{"gainDb", c.gainDb}};
		if (c.durationMs > 0)
			cue["durationMs"] = c.durationMs;
		if (!QFileInfo::exists(c.path))
			cue["missing"] = true;
		cues.append(cue);
	}
	QJsonObject player{{"id", QLatin1String(playerId)},
			   {"name", QStringLiteral("CuePlayer")},
			   {"ready", rundown.ready},
			   {"onAir", rundown.onAir},
			   {"cues", cues}};
	const Cue *onAir = rundown.cue(rundown.onAir);
	player["playing"] = onAir && time.playing;
	if (onAir) {
		const qint64 in = onAir->isImage() ? 0 : onAir->inMs;
		player["inMs"] = in;
		player["outMs"] = time.outMs;
		player["loop"] = onAir->end == EndAction::Loop;
		if (time.playing) {
			player["positionMs"] = in;
			player["playingSinceMs"] = rounded(time.nowWallMs - (time.positionMs - in), coarse);
		} else {
			player["positionMs"] = rounded(time.positionMs, coarse);
		}
	}
	QJsonObject state{{"api", apiVersion}, {"players", QJsonArray{player}}};
	if (nowWallMs)
		state["nowMs"] = nowWallMs;
	return QJsonDocument(state).toJson(QJsonDocument::Compact);
}

} // namespace cueplayer::integration
