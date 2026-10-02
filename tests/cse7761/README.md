# CSE7761 host tests

The test executable exercises the production calibration helper and driver
against an emulated UART chip; SUPLA/Arduino stubs only supply the host interfaces.
Coverage includes factory checksum and coefficients, fallback, distinct A/B
conversion, signed power, optional scaling, energy/reset, absent inputs,
timeouts, corrupted/truncated frames, failed configuration and `millis()` rollover.

Run from the repository root when compilation is explicitly authorized:

```powershell
clang++ -std=c++11 -Wall -Wextra -DSUPLA_CSE7761 -Itests/cse7761/stubs tests/cse7761/test.cpp src/src/sensor/CSE_7761.cpp -o tests/cse7761/cse7761_test.exe
./tests/cse7761/cse7761_test.exe
```

These tests do not validate the real SUPLA ABI, platform UART implementation,
analog scaling, or timing on an actual CSE7761. Build the requested firmware
environment and check both inputs against reference measurements separately.
