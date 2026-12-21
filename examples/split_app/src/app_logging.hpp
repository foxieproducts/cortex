// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#pragma once

#include "fxc/console.hpp"

// Route fxc::Info/Warn/Error output to a console instance so the prompt remains stable.
void ConfigureLoggerToConsole(fxc::Console& console);
