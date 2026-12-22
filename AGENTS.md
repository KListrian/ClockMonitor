# Repository Guidelines

## Project Structure & Module Organization

This is a PlatformIO Arduino firmware project for the `a-star32U4` board.

- `src/` contains the firmware. `Clock32u4.ino` provides setup/loop, while `ClockLogic.*`, `Commands.*`, `ConsoleUi.*`, and `SerialBridge.*` separate timer/reset behavior, serial commands, terminal UI, and serial bridging.
- `platformio.ini` defines the `atmelavr` platform, board, and Arduino framework.
- `test/` is reserved for PlatformIO Test Runner tests; it currently contains only the generated README.
- `include/` and `lib/` are available for project headers and private libraries but are currently empty apart from README files.
- `.pio/` and generated IDE metadata are ignored and should not be committed.

## Build, Test, and Development Commands

Run commands from the repository root:

```text
pio run                 # Compile the firmware
pio run -t clean        # Remove build output, then rebuild with pio run
pio test                # Run PlatformIO tests, when tests exist
pio run -t upload       # Build and upload to the connected A-Star 32U4
pio device monitor     # Open the serial console (firmware uses 115200 baud)
```

Use a connected board for upload and validation. Check the serial port with `pio device list` if detection fails.

## Coding Style & Naming Conventions

Use the existing C++ style: two-space indentation, braces on their own lines, and descriptive `camelCase` functions/variables. Use `PascalCase` for types and enums, `UPPER_SNAKE_CASE` for constants, and matching `.h`/`.cpp` filenames. Keep interrupt-shared state `volatile` and preserve the short, non-blocking `loop()`. Avoid unrelated formatting changes.

## Testing Guidelines

There is no active automated test suite or coverage requirement. Add PlatformIO tests under `test/<feature>/` when practical, naming files and cases after the behavior they verify. At minimum, run `pio run`; verify timer output, reset cycles, serial commands, and terminal behavior on hardware when changing those paths.

## Commit & Pull Request Guidelines

Recent commits use short, imperative, lowercase summaries (for example, `reduce delay for reset cycles from 200ms to 120ms`). Follow that style and keep each commit focused. Pull requests should explain the behavior change, identify affected modules, include build/test results, and mention board or serial-console validation. Include logs or screenshots when changing the terminal UI; call out any hardware setup or manual verification needed by reviewers.

## Security & Configuration Tips

Do not commit credentials, local serial-port settings, `.pio/` output, or generated IDE files. Review pin assignments and timer/interrupt changes carefully because `ClockLogic.cpp` drives the clock on pin 9 and reset on pin 8.
