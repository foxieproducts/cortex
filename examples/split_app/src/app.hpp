// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#pragma once

#include <cstdint>

#include "fxc/button.hpp"
#include "fxc/console.hpp"
#include "fxc/settings_store.hpp"

#include "app_settings.hpp"

namespace fxc {
class IConsoleTransport;
}

class App final {
  public:
    explicit App(fxc::IConsoleTransport& transport);

    void Begin();
    void Update();

    fxc::Console& GetConsole() { return m_console; }
    fxc::SettingsStore& GetSettings() { return m_settings; }

    const RuntimeSettings& GetRuntimeSettings() const { return m_runtimeSettings; }

    void ApplyRuntimeSettings(const RuntimeSettings& settings);

    void OnButtonEvent(fxc::Button::Event evt);

  private:
    void SetupLogging();
    void SetupSettings();
    void SetupConsole();
    void SetupButtons();

    void SyncRuntimeSettingsFromStoreIfNeeded();

    fxc::Console m_console;
    fxc::SettingsStore m_settings;

    RuntimeSettings m_runtimeSettings;
    uint32_t m_lastSettingsRevision = 0;

    fxc::Button m_primaryButton;
};
