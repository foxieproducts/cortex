// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <cstdio>
#include <string_view>

#include "fxc/console.hpp"
#include "fxc/console_transport_memory.hpp"
#include "fxc/fixed_string.hpp"
#include "fxc/logger.hpp"

int main() {
    fxc::MemoryConsoleTransport transport;
    fxc::FixedString<512U> output;
    transport.SetOutputCallback([&](const char* data, const size_t size) {
        (void)output.Append(std::string_view(data, size));
    });
    fxc::Console console(transport);
    if (!console.RegisterCommand("ping", "Print a pong reply",
          [&](const fxc::Console::Args&) {
              console.PrintLn("pong");
              return true;
          })) return 1;

    output.Clear();
    fxc::ClearBufferedLines();
    fxc::SetMinLevel(fxc::Level::INFO);
    fxc::SetOutputLineCallback([&](const char* line) { console.PrintLn("%s", line); });
    fxc::Info("console ready");
    fxc::SetOutputLineCallback({});
    transport.PushBytes("ping\n", 5U);
    console.Update();

    const auto text = output.View();
    if (text.find("console ready") == std::string_view::npos ||
        text.find("pong") == std::string_view::npos) return 2;
    std::puts("console/logger: memory transport captured log and command output");
    return 0;
}
