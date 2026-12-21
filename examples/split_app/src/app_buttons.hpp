// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#pragma once

#include <cstdint>

#include "fxc/button.hpp"

// Configure a single button with sensible defaults.
void ConfigurePrimaryButton(fxc::Button& button,
                            uint8_t pin,
                            bool pressedState,
                            fxc::FixedFunction<void(fxc::Button::Event), 32> onEvent);
