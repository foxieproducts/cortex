// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
#include <cstdio>
#include <filesystem>

#include "fxc/settings_store.hpp"

namespace {
struct Cleanup final {
    std::filesystem::path directory;
    ~Cleanup() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};
} // namespace

int main() {
    // Claim a short child directory atomically; if it already exists, refuse
    // to touch it. CTest provides an isolated working directory for each run.
    const auto directory = std::filesystem::current_path() / "s";
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) return 1;
    Cleanup cleanup{directory};

    fxc::SettingsStoreConfig config;
    const std::string path = "s/settings.json";
    config.path = path.c_str();
    config.verifyWrites = true;

    {
        fxc::SettingsStore store(config);
        if (!store.Load()) return 2;
        store.Doc()["BRIGHTNESS"] = 42U;
        store.MarkDirty();
        if (!store.SaveNowBlocking()) return 3;
    }
    {
        fxc::SettingsStore reloaded(config);
        if (!reloaded.Load()) return 4;
        const uint32_t brightness = reloaded.Doc()["BRIGHTNESS"] | 0U;
        if (brightness != 42U) return 5;
    }

    std::puts("settings store: isolated value persisted, reloaded, and cleaned up");
    return 0;
}
