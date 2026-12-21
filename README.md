# Foxie Cortex

Cortex provides small, reusable components for connected devices. The first
component is a header-only C++17 receiver that runs without a radio, an OS
or dynamic allocation. Use it when a peer can send several commands in
flight and may retry after losing a response.

The CMake project version is 0.1.0 during development. Pin an exact Git
commit until the first independent Cortex release. The current example simulates
a peer. Discovery, pairing, persistent settings and a companion application
are still on the [roadmap](docs/architecture.md).

## Build and try it

From the repository root, with CMake and a C++17 compiler installed, run

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/ordered_receive_window_example
```

The [simulated dimmer](examples/ordered_receive_window/main.cpp) receives sequence 2
before sequence 1, then repeats the packet and tries a conflicting retry.
After both commands finish, it shows how a confirmation opens up space.

For an existing CMake project, use `add_subdirectory(path/to/cortex)` and
`target_link_libraries(your_target PRIVATE cortex)`. To integrate directly, add `include/` to the target's include directories.
On ESP-IDF this can be a private include directory of the component using
the window. No additional task, timer or startup routine is required.

```cpp
#include <fxc/ordered_receive_window.hpp>

using Receiver = fxc::OrderedReceiveWindow<4, 20>;
Receiver receiver;

bool open_stream(uint32_t fresh_token) {
    return receiver.Start(fresh_token);
}
```

Choose the two template arguments from the maximum outstanding commands
and maximum complete packet length in bytes. Measure `sizeof(Receiver)`
on the target. Use a smaller negotiated capacity at `Start` to limit
outstanding work without reallocating storage.

## Delivery contract

- Give the window one owner. Generate a fresh nonzero stream token for
  each session, including across reboots. The window cannot detect reuse
  of every older token.
- Validate framing and session ownership first. Pass the entire semantic
  packet to `Ingress`, including the opcode. Identical retries are distinct
  from a changed command that reused a sequence number.
- Call `BeginNext` to acquire work in order. Use `ReadApplying` to inspect
  pending work without dispatching it again. Finish with `Complete` and
  retain the result until the peer acknowledges it.
- Report progress and outcomes to the peer. Call `ConfirmThrough` only for
  confirmed terminal commands. A radio write or a transport acknowledgement
  alone cannot free those slots. Retire a disconnected session and release
  borrowed payload views before resetting the window.

This is an in-memory delivery guarantee within one stream. Durable effects
across power loss need a separate product-level recovery strategy.

## License

Original framework code is copyright Foxie Products, LLC and licensed
under [MPL-2.0](LICENSE). See [provenance](PROVENANCE.md) and the
[commercial integration guide](docs/commercial-integration.md) for the
source and notice requirements that apply when distributing a product.
