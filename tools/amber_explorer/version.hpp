/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    version.hpp
 * Purpose: The version of the explorer as it is shown in the About window,
 *          the status bar and the log, with the commit it was built from.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

namespace amber::explorer
{

// The version and the commit, such as "0.0.1 (6fec742)", or
// "0.0.1 (6fec742, modified)" for a build with uncommitted changes. Only the
// version for a build outside a Git repository.
const char* GetVersionText();

} // namespace amber::explorer
