# Unit Tests

These tests run on your computer, no Info Orbs hardware or `config.h` needed. They use [PlatformIO's unit testing](https://docs.platformio.org/en/latest/advanced/unit-testing/index.html) with the Unity framework and require a C++ compiler (gcc or clang).

Run all tests:

```bash
pio test -e native
```

Run a single suite:

```bash
pio test -e native -f native/test_mta_widget
```

In VS Code, open the PlatformIO tab and choose `native` > `Advanced` > `Test`.

If VS Code shows `#include` errors in the test files, switch the PlatformIO environment in the status bar to `env:native`. Switch it back to work on the firmware.

## Structure

- `native/test_*`: One folder per test suite
- `mocks`: Replacements for the Arduino core, the displays and the HTTP client
- `FeedBuilder.h`: Creates MTA feeds for the tests

To test other code, add its source files to `build_src_filter` of the `native` environment in `platformio.ini`.
