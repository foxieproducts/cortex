# Building firmware with Cortex

Choose the smallest set of services your product needs. For example, a device with its own scheduler and storage can use the v4 codec and bounded containers without linking the Cortex runtime.

## Add Cortex to your build

Place a pinned copy of Cortex under `vendor/cortex`. In a CMake project with an existing `device` target, add

```cmake
add_subdirectory(vendor/cortex)
target_link_libraries(device PRIVATE cortex_wire)
```

This provides the C++17 compile requirement, public headers and v4 codec. Link only `cortex` for header-only components. Include individual headers such as `<fxc/setting_descriptor.hpp>`. The convenience header `<fxc/core.hpp>` includes the settings store and requires ArduinoJson.

For the optional host services, set `CORTEX_ARDUINOJSON_DIR` to the root of an ArduinoJson 6.21.5 checkout at configure time and link `cortex_embedded`. See the [six runnable examples](../examples/firmware/README.md) for a complete build. For an ESP32-S3 project, use the [board example](../examples/split_app/README.md) and your board toolchain.

## Assign responsibility for each service

| Need | Starting point | What the firmware supplies |
| --- | --- | --- |
| Buttons | [Button](../include/fxc/button.hpp) | Pin sampling, polarity, debounce and gesture callbacks |
| Time | [Clock](../include/fxc/millis.hpp), [deadlines](../include/fxc/deadline_timer_manager.hpp), [elapsed time](../include/fxc/elapsed_time.hpp) | Update cadence and wrap-safe intervals. Use a scoped manual clock for tests |
| Bounded work | [Ring buffer](../include/fxc/fixed_ring_buffer.hpp), [strings](../include/fxc/fixed_string.hpp), [functions](../include/fxc/fixed_function.hpp) | Capacities, callback lifetimes and overflow decisions |
| Diagnostics | [Logger](../include/fxc/logger.hpp), [telemetry](../include/fxc/performance_telemetry.hpp), [heap](../include/fxc/heap_stats.hpp), [crashes](../include/fxc/crash_report.hpp) | Output sink, sampling and any retention policy |
| Commands | [Console](../include/fxc/console.hpp), [in-memory transport](../include/fxc/console_transport_memory.hpp), [Arduino streams](../include/fxc/console_transport_stream.hpp) | Transport, command ownership, privileges and recovery policy |
| Configuration | [Descriptors](../include/fxc/setting_descriptor.hpp), [store](../include/fxc/settings_store.hpp) | Keys, byte-sized category IDs, migration and durable write owner |
| Output and integrity | [RGB](../include/fxc/rgb.hpp), [frame hash](../include/fxc/frame_hash.hpp), [CRC](../include/fxc/checksum.hpp) | Frame layout, changed-frame handling and actual output |
| Packet delivery | [Wire](../include/fxc/connection_session_codec.hpp), [window](../include/fxc/ordered_receive_window.hpp) | Negotiation, stream identities, acknowledgements and command policy |

## Initialize the device and run the loop

Start with the [split example](../examples/split_app/src/app.cpp). Assign
the button pin and polarity for your board. Initialize logging, provide
an Arduino stream or memory transport, register commands and call the
update methods from your main loop. Keep the transport and borrowed
metadata alive for their users. A console accepts at most 48 commands
and eight tokens on a line of up to 255 bytes. Restrict privileged
commands by input source and current connection ownership. Do not treat
the built-in settings console as an authorization layer.

Define the numeric range, text choices, default and flags of each setting
in the product. Reserve category 255 for uncategorized entries. Keep
product-specific validation after the shared checks. Load the store once
and preserve the primary, pending and backup files until a verified save.
Use `MarkDirty()` or `MarkMustSaveDirty()` after a mutation and call
`Update()` regularly. Submission to an asynchronous writer does not
establish durability. Report completion and actual storage errors from
the owning writer. Restrict reformat and clear callbacks to explicitly
authorized recovery paths.

## Upgrade a device with existing settings

1. Pin a reviewed revision. Keep `include/fxc`, the selected `src` files,
   internal headers, license and provenance together. In PlatformIO the
   local library can live under `lib/cortex/`. Use C++17 for both native
   and device builds and pin ArduinoJson 6.21.5 in both environments.
2. Define category numbers in the product. Preserve the previous
   numeric IDs, key names, field types, defaults, flags and order. Convert
   a scoped category to `uint8_t` explicitly at the descriptor boundary.
3. Keep the migration hook separate from the validation hook. A scrubber
   takes `(JsonDocument& doc, fxc::SettingsRemovedKeys* removed)`. Before
   removing a corrupt top-level key, record it when the pointer is present.
   Leave the pointer unused for simple clamping. The store can recover a
   removed value from an alternate file only when the removal was recorded.
4. Test a real old document, malformed primary, interrupted write and an
   unavailable filesystem before allowing writes. An unreadable primary
   alone never authorizes seeding defaults or importing legacy data. Check
   RAM and serialized size against the limits in `settings_store.hpp`.
5. Preserve the transport and command callbacks. Replay commands with
   `MemoryConsoleTransport` and manual time before binding an Arduino
   stream. Add session transport and OTA separately if the product needs them.

The [split app](../examples/split_app/src/app_settings.cpp) demonstrates
the two settings callbacks. Its small synchronous example does not set a
deadline for a product loop. When an asynchronous sink is installed,
`SaveNow()` means the request was accepted. Use the writer's completion
to decide when dependent work may advance.

## Size the settings store

Use the largest saved configuration you intend to accept, including old
keys and strings. Load it through the file reader so ArduinoJson owns the
strings. Run migration, validation and a save, then reload into a new
store and compare each value. Repeat with a pending file and a backup.
Check the following limits independently.

| Resource | Current bound | What to check |
| --- | ---: | --- |
| Resident JSON pool | 9,600 bytes | Check `overflowed()` after parsing and after migration. Include the save counter and owned strings. |
| Serialized file | 8,191 bytes | Reject input at 8,192 bytes or larger. Check the actual file size, including whitespace. Use `measureJson()` for compact output. |
| Runtime snapshot | 5,376 bytes including terminator | Check this separately if the writer uses the shared staging buffer. |
| Recovery scratch | 9,600 bytes | Embedded scrubbers that report removed keys need a separate document passed to `Load(&scratch)`. Keep it off a small task stack. |

These defaults come from [settings_store.hpp](../include/fxc/settings_store.hpp).
Pool capacity and serialized file size measure different things. Test
with the target's pointer size and ArduinoJson configuration. Treat
`FileTooLarge` and `ResourceExhausted` as read failures. Keep the
original files available. Check `IsLoadRepairPending()` and
`GetLastError()` even when `Load()` succeeds, since the active document
may have come from a backup.

For recovery decisions, see [settings storage](storage.md). For SDK dependencies and clock replacement, see [porting to a board](architecture.md).
