// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "model/rundown.hpp"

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
} // namespace

int main()
{
	Rundown r;
	const QStringList ids = r.addFiles({QStringLiteral("/media/Opening.mov"), QStringLiteral("/media/Walk-in.wav")});
	check(ids.size() == 2, "two cues added");
	check(r.ready == ids[0], "the first cue added is ready when nothing was");
	check(r.cues[0].number == QLatin1String("1") && r.cues[1].number == QLatin1String("2"), "numbered 1 and 2");
	check(r.cues[0].name == QLatin1String("Opening"), "named after the file");

	const QStringList more = r.addFiles({QStringLiteral("/media/Sponsor.mp4")});
	check(r.indexOf(more[0]) == 1, "new cues go after the ready one");
	check(r.cues[1].number == QLatin1String("3"), "numbered after the highest number");
	check(r.after(ids[0]) == more[0] && r.after(ids[1]).isEmpty(), "after()");
	check(r.before(more[0]) == ids[0] && r.before(ids[0]).isEmpty(), "before()");

	r.move(ids[1], 0);
	check(r.cues[0].id == ids[1], "move to the top");

	r.cues[1].inMs = 1500;
	r.cues[1].outMs = 9000;
	r.cues[1].fadeInMs = 500;
	r.cues[1].gainDb = -6;
	r.cues[1].end = EndAction::Loop;
	r.onAir = ids[0];
	r.ready = more[0];
	r.transition = QStringLiteral("Dissolvenza");
	const Rundown back = Rundown::fromJson(r.toJson());
	check(back.cues.size() == 3, "three cues read back");
	check(back.cues[1] == r.cues[1], "a cue's edits read back");
	check(back.onAir.isEmpty(), "nothing on air after a reload");
	check(back.ready == ids[0], "the cue that was on air is ready after a reload");
	check(back.transition == QLatin1String("Dissolvenza"), "transition read back");

	r.remove(more[0]);
	check(r.cues.size() == 2 && r.indexOf(more[0]) < 0, "remove");
	r.ready = ids[1];
	r.remove(ids[1]);
	check(r.ready == ids[0], "removing the ready cue makes the next one ready");

	check(Rundown::fromJson(QByteArray()).cues.isEmpty(), "an empty document is an empty Rundown");
	check(endActionFromKey(endActionKey(EndAction::Next)) == EndAction::Next, "end action keys");
	check(isImageFile(QStringLiteral("/media/Logo.PNG")) && isImageFile(QStringLiteral("/media/slide.jpeg")),
	      "pictures are images, whatever the case");
	check(!isImageFile(QStringLiteral("/media/Opening.mov")) && !isImageFile(QStringLiteral("/media/png")),
	      "videos and names without an extension are not");

	std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
	return failures ? 1 : 0;
}
