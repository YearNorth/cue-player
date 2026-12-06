// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
// CuePlayer for the other plugins of the suite, through OBS's own proc handler and signals, as
// QuickOverlay and TimeManager: no shared library, nothing to link, and nothing happens when no one
// calls. EasyMatrix's presets use it to make a cue ready when a preset is recalled and to put it on
// air with their TAKE. The calls and their meaning are in docs/INTEGRATION.md; model/integration.hpp
// builds what they return.
#pragma once

namespace cueplayer {

class PlayerController;

namespace integration {

// Registers the calls and the signal on OBS's global handlers, for this controller.
void install(PlayerController *controller);
// The controller is going: the calls answer as if CuePlayer had nothing (OBS has no way to remove
// a proc handler call).
void uninstall();

} // namespace integration
} // namespace cueplayer
