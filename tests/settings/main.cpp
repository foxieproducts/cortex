// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/setting_descriptor.hpp"

enum Section : unsigned char { Light, Hidden };
using Descriptor = fxc::SettingDescriptor;
constexpr const char* choices[]{"warm", nullptr, "cool"};
constexpr Descriptor level{"level", fxc::SettingType::UInt32, Section::Light, 50, nullptr,
                           10, 100, nullptr, 0, "Output", fxc::VISIBLE_TO_APP | fxc::PERSISTED};
constexpr Descriptor mode{"mode", fxc::SettingType::Enum, Section::Light, 0, "warm",
                          0, 2, choices, 3, "Tint", fxc::VISIBLE_TO_APP};
static_assert(Descriptor{}.category == UINT8_MAX);
static_assert(level.IsVisibleToApp() && level.IsPersisted() && !level.IsForceSave());
static_assert(level.AcceptsNumber(10) && level.AcceptsNumber(100));
static_assert(!level.AcceptsNumber(9) && !level.AcceptsNumber(101) && !mode.AcceptsNumber(0));

int main() {
    const char raw[]{'w','a','r','m'};
    if (!mode.AcceptsText(raw, sizeof(raw)) || !mode.AcceptsText("cool", 4) ||
        mode.AcceptsText("Cool", 4) || mode.AcceptsText("warm\0extra", 10) ||
        mode.AcceptsText(nullptr, 0) || mode.AcceptsText("war", 3)) return 1;
    Descriptor value;
    value.type = fxc::SettingType::Bool;
    if (!value.AcceptsNumber(0) || !value.AcceptsNumber(1) || value.AcceptsNumber(2)) return 2;
    value.type = fxc::SettingType::String;
    if (!value.AcceptsText("", 0) || !value.AcceptsText("é", 2) ||
        value.AcceptsText("a\0b", 3) || value.AcceptsText("\x7f", 1) ||
        value.AcceptsText("a\n", 2) || value.AcceptsNumber(0)) return 3;
    return 0;
}
