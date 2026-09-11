# SuplaDeviceGUI – Strict Agent Instructions

This is an embedded PlatformIO project for ESP8266 and ESP32. These rules are
intentionally strict to keep context, token usage, and the change set small.

## Scope and token budget

* Treat the user's request as the complete scope. Do not infer extra work.
* Before editing, locate the single file and nearest function that directly
	controls the requested behavior.
* Read only the relevant function, its immediate callers/callees, and a nearby
	test or configuration when needed. Do not scan the whole repository.
* Search by exact filename, symbol, or error first. Avoid broad recursive
	searches, generated files, `managed_components/`, and unrelated libraries.
* Do not inspect git history, blame, or unrelated files unless the local code is
	insufficient to answer a concrete question.
* Prefer one focused edit. Do not create a plan for a trivial change.
* If the request is ambiguous, ask one concise clarification question instead
	of exploring multiple possible implementations.
* Keep responses and work logs concise. Report only changed files, validation,
	and blockers.

## Change boundaries

* Change only files required by the request. Do not reformat surrounding code.
* Do not refactor, rename, reorganize, modernize, or clean up code "while here".
* Do not change public APIs, behavior outside the requested path, build flags,
	dependencies, or board support without explicit approval.
* Do not add abstractions unless the requested fix cannot be implemented locally.
* Do not modify generated files, `managed_components/`, or third-party library
	code unless the user explicitly names that file or directory.
* Preserve existing style and user changes. Never revert unrelated work.
* Do not add comments, documentation, tests, or logging unless needed for the
	requested behavior or explicitly requested.

## Embedded requirements

* Never use `delay()` or blocking `while` loops.
* Use `millis()`-based scheduling for timing.
* Do not use Arduino `String` unless explicitly justified in the response.
* Prefer fixed-size buffers and `snprintf()`.
* Avoid unnecessary dynamic allocation and consider ESP8266 RAM limits.
* Preserve compatibility with existing ESP8266 and ESP32 environments unless
	the user explicitly targets one platform.

## Editing and validation

* Make the smallest compilable change that can test the current hypothesis.
* Do not run PlatformIO or compile automatically after editing, even when a
	build task or terminal is available. Compilation requires an explicit request
	in the current user message.
* When compilation is explicitly requested, build only the one environment
	named by the user, for example: `pio run -e <environment>`.
* Never compile multiple ESP environments in one task unless the user lists
	each environment explicitly.
* If the user asks only for a code change, finish after a lightweight local
	check or state that compilation was intentionally skipped.
* Do not upload firmware, start a monitor, install packages, or run destructive
	commands unless explicitly requested in the current user message.
* Do not claim success without reporting the exact validation command and result.
* If validation is unavailable or fails for an unrelated reason, state that
	briefly and stop; do not expand the task to repair unrelated problems.

## Default response

Report:

1. What changed, in one or two sentences.
2. Which focused command was run and whether it passed.
3. Any remaining blocker or unverified assumption.
