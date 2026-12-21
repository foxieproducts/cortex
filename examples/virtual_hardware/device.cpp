// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include <ArduinoJson.h>
#include <iostream>
#include <string>

#include "fxc/button.hpp"
#include "fxc/virtual_hardware.hpp"

using namespace fxc::simulation;

struct Frame {
    uint32_t at = 0;
    bool light = false;
};

// Run real button debouncing against a simulated switch and indicator.
// Only this example assigns meaning to pin zero and to a press.
struct Lamp {
    VirtualHardware<Frame> hardware{2};
    SignalBank<bool, 1> inputs;
    SignalBank<bool, 1> outputs;
    fxc::Button button;

    Lamp() {
        ScopedTime time(0);
        fxc::Button::Config config;
        config.canRepeat = false;
        config.debounceMs = 20;
        config.onEvent = [this](fxc::Button::Event event) {
            if (event == fxc::Button::Event::Press)
                outputs.Write(0, !outputs.Values()[0]);
        };
        button.SetConfig(config);
        button.SetDetectionFn([this]() { return inputs.Values()[0]; });
        button.SeedRawDown(false);
    }

    bool request(JsonObjectConst command, JsonObject reply) {
        const std::string_view op = command["op"] | "";
        if (op == "history" && command["index"].is<size_t>()) {
            Frame frame;
            if (!hardware.ReadHistory(command["index"].as<size_t>(), frame)) return false;
            reply["at"] = frame.at;
            reply["light"] = frame.light;
            return true;
        }
        if (op != "step" || !command["at"].is<uint32_t>() || !command["down"].is<bool>())
            return false;
        return hardware.StepUntil(command["at"].as<uint32_t>(), false, [&]() {
            inputs.Write(0, command["down"].as<bool>());
            button.Update();
            reply["at"] = fxc::Millis();
            reply["light"] = outputs.Values()[0];
            if (command["capture"] | true) {
                hardware.BeginFrame();
                hardware.Record({fxc::Millis(), outputs.Values()[0]});
            }
            reply["sequence"] = hardware.Sequence();
            return true;
        });
    }
};

int main() {
    Lamp lamp;
    std::string line;
    while (std::getline(std::cin, line)) {
        StaticJsonDocument<512> input, output;
        const auto error = deserializeJson(input, line);
        auto reply = output.to<JsonObject>();
        reply["id"] = input["id"];
        const bool ok = !error && lamp.request(input.as<JsonObjectConst>(), reply);
        reply["ok"] = ok;
        if (!ok) reply["error"] = "invalid input, time or history index";
        serializeJson(output, std::cout);
        std::cout << std::endl;
    }
}
