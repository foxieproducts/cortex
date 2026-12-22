# A serial settings console on ESP32-S3

This example connects a button, a serial console and a persistent settings file. Brightness is a stored value from 0 to 10. The example has no LED driver or Bluetooth service. For a device with a companion app, start with the [simulated dimmer](../../README.md).

## Configure your project

1. Start an Arduino-ESP32 project for your ESP32-S3 board. Use Arduino-ESP32 2.0.17, GNU C++17 and ArduinoJson 6.21.5.
2. Compile the files in [src](src/) and the [Cortex service sources](../../src/) in the same project. Add [the public include directory](../../include/) to the include path. Preserve the internal headers beside the service sources.
3. Provide a LittleFS data partition with subtype and label `spiffs`. The example stores `/settings.json`. Use a development partition that contains no data you need to keep. Review [initialization and recovery](../../docs/storage.md) before changing the layout.
4. Check [the pin and polarity](src/app_pins.hpp) against your board. The default is active-low GPIO 0. Choose an appropriate button input for your hardware and account for boot strapping on boards that use GPIO 0 at startup.

The firmware uses Arduino’s `setup()` and `loop()` entry points. For an ESP-IDF project with Arduino as a component, enable the Arduino startup task and include the Cortex and example sources in your application component. Use a single application entry point. For host-only development, use the [CMake examples](../firmware/README.md).

## Try the console

Open the serial port at 115200 baud. Send each command on its own line.

```text
ping
brightness 7
diag 1
status
save
```

Expect `pong`, then a status line containing `brightness=7 diagnostics=1` and a save result. After a successful save, restart the example and use `status` to check the persisted fields. If loading or saving fails, inspect the storage error before changing any files.

## Follow the update loop

[main.cpp](src/main.cpp) owns the serial transport. [App](src/app.cpp) sets up [logging](src/app_logging.cpp), [settings](src/app_settings.cpp), [commands](src/app_console.cpp) and [buttons](src/app_buttons.cpp). Each loop services the console, advances deferred saves, polls the input and refreshes cached values when the settings revision changes. Add your own output driver where runtime values are applied. Restrict console access before exposing commands outside a development setup.
