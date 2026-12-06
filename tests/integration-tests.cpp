// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "model/integration.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>

using namespace cueplayer;

namespace {
int failures = 0;
void check(bool ok, const char *what)
{
	std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		++failures;
}
QJsonObject playerOf(const QByteArray &json)
{
	return QJsonDocument::fromJson(json).object()["players"].toArray().at(0).toObject();
}
} // namespace

int main()
{
	Rundown r;
	const QStringList ids = r.addFiles({QStringLiteral("/nowhere/Opening.mov"), QStringLiteral("/nowhere/Logo.png")});
	r.cues[0].inMs = 2000;
	r.cues[0].durationMs = 60000;
	r.cues[0].end = EndAction::Loop;

	integration::OnAirTime idle;
	QJsonObject state = QJsonDocument::fromJson(integration::stateJson(r, idle, 1000)).object();
	check(state["api"].toInt() == 1, "api 1");
	check(state["nowMs"].toInteger() == 1000, "nowMs when asked");
	QJsonObject p = playerOf(integration::stateJson(r, idle));
	check(p["id"].toString() == QLatin1String("player"), "the one Player's id");
	check(p["ready"].toString() == ids[0] && p["onAir"].toString().isEmpty(), "ready and nothing on air");
	check(!p["playing"].toBool() && !p.contains("positionMs"), "no time with nothing on air");
	const QJsonArray cues = p["cues"].toArray();
	check(cues.size() == 2, "two cues");
	check(cues[0].toObject()["kind"].toString() == QLatin1String("media") &&
		      cues[1].toObject()["kind"].toString() == QLatin1String("image"),
	      "kinds media and image");
	check(cues[0].toObject()["durationMs"].toInteger() == 60000 && !cues[1].toObject().contains("durationMs"),
	      "durationMs only when known");
	check(cues[0].toObject()["end"].toString() == QLatin1String("loop"), "end action by its key");
	check(cues[0].toObject()["gainDb"].toDouble() == 0.0, "gain in dB");
	check(cues[0].toObject()["missing"].toBool(), "a file not there is missing");

	r.onAir = ids[0];
	integration::OnAirTime playing{true, 12000, 100000, 60000};
	p = playerOf(integration::stateJson(r, playing));
	check(p["playing"].toBool() && p["loop"].toBool(), "playing, with its loop");
	check(p["positionMs"].toInteger() == 2000 && p["playingSinceMs"].toInteger() == 90000,
	      "playing: from its In point, since the wall time it would have started there");
	check(p["inMs"].toInteger() == 2000 && p["outMs"].toInteger() == 60000, "In and Out of the cue on air");

	integration::OnAirTime later{true, 12100, 100110, 60000}; // 10 ms of jitter.
	check(integration::stateJson(r, playing, 0, true) == integration::stateJson(r, later, 0, true),
	      "coarse: the same run read moments apart is the same state");
	integration::OnAirTime restarted{true, 2000, 100110, 60000};
	check(integration::stateJson(r, playing, 0, true) != integration::stateJson(r, restarted, 0, true),
	      "coarse: a restart is a change");

	integration::OnAirTime paused{false, 15000, 100000, 60000};
	p = playerOf(integration::stateJson(r, paused));
	check(!p["playing"].toBool() && p["positionMs"].toInteger() == 15000 && !p.contains("playingSinceMs"),
	      "paused: where it is, no playingSinceMs");

	std::printf("%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
