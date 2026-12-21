// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include <Arduino.h>

#include "fxc/console_transport_stream.hpp"

#include "app.hpp"

namespace {
fxc::StreamConsoleTransport g_consoleTransport(Serial);
App g_app(g_consoleTransport);
} // namespace

void setup() {
    Serial.begin(115200);

    // Some boards need a moment for USB-serial to come up.
    delay(50);

    g_app.Begin();
}

void loop() {
    g_app.Update();
}
