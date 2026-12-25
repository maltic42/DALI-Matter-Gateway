# 2026-12-25

- `src/main.cpp`: Added full DALI DT8 color handling, including capability detection, RGBWAF and xy control, Matter color/brightness/on-off integration, and startup RGBW color readback.
- `src/main.cpp`: Removed unused globals and the unused Matter cluster variable.
- `src/main.cpp`: Added English comments for DT8 commands, color conversion, DALI frame handling, and Matter callbacks.
- `src/http.cpp`: Added an RGB swatch for color lights and a crossed-out marker for non-color lights, with live status updates.
- `include/DaliMatterLight.h`: Added support for supplying the initial color to color endpoints and documented the wrapper interface.
- `include/light_definitions.h`: Documented detected light capabilities and removed unused fields and a duplicate declaration.
- `platformio.ini`: Migrated from the pioarduino platform to the official `espressif32` PlatformIO platform at version 9.0.0.

# 2026-10-14

- `src/utils.cpp`: Added English comments describing functions, parameters, return values, and non-obvious logic; added shared `escapeJson` implementation.
- `src/http.cpp`: Added English function and inline comments; now uses the shared `escapeJson` utility.
- `src/main.cpp`: Added English function and inline comments, including documentation of the DALI commands that trigger light status updates.
- `include/utils.h`: Declared the shared `escapeJson` utility.