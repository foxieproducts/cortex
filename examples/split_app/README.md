# Split Arduino firmware

Compile the files in [src](src/) with the Cortex embedded sources,
ArduinoJson 6.21.5 and an ESP32 Arduino environment with LittleFS.
Add the Cortex public include directory and configure [pin and
polarity](src/app_pins.hpp) for your board before use.

[main.cpp](src/main.cpp) owns the stream and runs the application.
[App](src/app.cpp) wires [buttons](src/app_buttons.cpp),
[commands](src/app_console.cpp), [logging](src/app_logging.cpp) and
[settings](src/app_settings.cpp). The main loop notices the store revision
changing after a console edit and refreshes the runtime settings.
