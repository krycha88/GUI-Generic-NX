# SuplaDeviceGUI – Instructions for AI Agents

## Project

This is an embedded PlatformIO project supporting ESP8266 and ESP32 platforms.

## Mandatory coding rules

* Never use `delay()`.
* Avoid blocking `while` loops.
* Use `millis()`-based scheduling for timing.
* Do not use Arduino `String` unless explicitly justified.
* Prefer fixed-size buffers and `snprintf()`.
* Avoid unnecessary dynamic memory allocation.
* Consider RAM limitations, especially on ESP8266.
* Keep compatibility with existing ESP8266 and ESP32 environments unless the task explicitly targets one platform.

## Before making changes

1. Read and understand the relevant existing code.
2. Identify all files affected by the change.
3. Follow existing architecture and coding patterns.
4. Avoid unnecessary refactoring.
5. For larger changes, prepare an implementation plan before editing.

## During implementation

* Make the smallest reasonable changes.
* Reuse existing classes and mechanisms where possible.
* Do not introduce blocking operations.
* Do not duplicate existing functionality.

## Verification

After making changes:

1. Build all affected PlatformIO environments.
2. Review compiler errors and warnings.
3. Check whether the change affects ESP8266 memory usage.
4. Do not claim the implementation works unless it was successfully compiled or tested.

## PlatformIO

Use the PlatformIO CLI when appropriate:

`pio run -e <environment>`

Only build environments affected by the change unless a broader verification is required.
