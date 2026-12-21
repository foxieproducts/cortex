// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "app_logging.hpp"

#include "fxc/logger.hpp"

void ConfigureLoggerToConsole(fxc::Console& console) {
    fxc::SetOutputLineCallback([&console](const char* line) {
        if (!line) {
            return;
        }
        console.PrintLn("%s", line);
    });
}
