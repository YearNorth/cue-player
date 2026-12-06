// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// A media file's length, read with the system's own media framework (AVFoundation on macOS, Media
// Foundation on Windows), without opening it in OBS: for the Scaletta's Out column, before the cue
// has ever been loaded. Files the system cannot read give -1; their length is learnt when the cue
// is loaded into a deck.
//
// Blocking (it opens the file): call it away from the UI thread.
#pragma once

#include <QString>

namespace cueplayer::probe {

qint64 durationMs(const QString &path);

} // namespace cueplayer::probe
