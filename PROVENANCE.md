# Source provenance

The Cortex `span` and ordered receive window headers, test support helper, and
ordered window test are derived from Foxie Products, LLC's Litch source at
[commit `4ca5c4374f2a31fc0c806de1e303c532e3722b39`](https://github.com/foxieproducts/litch/tree/4ca5c4374f2a31fc0c806de1e303c532e3722b39). The two public headers originated in Foxie Products' initial release
commit `ff032704f91c556eec155443072f345906764d44` and are covered by the Litch
`LICENSE` (MPL-2.0), `THIRD_PARTY_NOTICES.md`, and repository copyright scope.

The review covered these source paths.

- `lib/foxie_embedded/include/foxie_embedded/span.hpp`
- `lib/foxie_embedded/include/foxie_embedded/ordered_receive_window.hpp`
- `lib/foxie_embedded/include/foxie_embedded/test_support/test_assert.hpp`
- `lib/foxie_embedded/tests/test_ordered_receive_window/test_main.cpp`

The Cortex headers preserve the original fixed-capacity implementation and
public behavior. Namespace and include paths were changed from `fxe` and the
Litch directory layout to `fxc` and Cortex's public include layout. The copied
test support helper was similarly namespace-adjusted. No third-party code or
product-specific dependencies were introduced. These files retain Foxie
Products, LLC copyright and SPDX MPL-2.0 notices. The original files and any
Cortex modifications remain subject to the [MPL-2.0](LICENSE).

The simulated dimmer and CMake integration are original Cortex software under MPL-2.0. No third-party library, device SDK or product asset is bundled.
