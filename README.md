# REPLIKANT

A stereo analog delay pedal by swtdr34mz, in the spirit of the Walrus Audio Meraki: two bucket-brigade lines with
PARALLEL / PING-PONG / SERIES paths, tap tempo and self-oscillation - plus SMOG, LIFESPAN, DUCK and FREEZE.
Drawn as a hologram. VST3 (Windows, Mac, Linux), AU and Standalone (Mac), LV2 and Standalone (Linux). Free.

Unofficial and independent - not affiliated with Walrus Audio.

Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
Engine tests (no JUCE): `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`
