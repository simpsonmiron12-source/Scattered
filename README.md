# Scattered by OCR Audio

Scattered is a granular, distortion and rhythm multi-effect, available as VST3, AU and a standalone app. It is built with JUCE 8, and the project layout and builder are based on CompMan.

## Building

Double-click **Scattered-Builder.bat** on Windows and use these buttons:

- **BUILD EVERYTHING** builds Windows, the installer and Mac (in the cloud).
- **Build + open DEV MODE** builds a developer copy of the app with the in-plugin GUI builder switched on.
- **LICENSE SETUP** works the same way as in CompMan: run it, press APPLY, and rebuild to switch on the 30-day trial and OCRA keys.

To build by hand:

    cmake -S . -B build && cmake --build build --config Release
    ctest --test-dir build -C Release           # engine tests
    cmake -S . -B build-dev -DSCATTERED_DEVMODE=ON   # dev-mode build

## Code map

| Folder | Contents |
|---|---|
| `Source/dsp/` | The whole sound engine in plain C++: Nebula, Corona, Pulsar, FX modules, modulation, and the parameter table. `tests/engine_test.cpp` tests it without JUCE. |
| `Source/gui/` | Theme, widgets, the layout system and DEV MODE. `Layout.json` holds the baked-in control positions. |
| `Source/PluginProcessor.*`, `PresetManager.*`, `PluginEditor.*` | The JUCE plugin, the presets, and the pages. |
| `Source/ocr_licensing/` | Shared OCR Audio licensing, unchanged from CompMan. |

To add a parameter, add one line to `Source/dsp/Params.h`. It then appears in the host, in presets and in the modulation lists.

## Changes in 0.5.0 (stability and CPU)
- Fixed a crash when removing the plugin or closing the host: the shared panel texture was a static image that outlived the plugin. Each open window now owns its own.
- Fixed crashes with several instances open or a dialog left open: dialogs no longer borrow the window's look-and-feel, and are closed when the window closes.
- GUI: knob artwork is drawn once and reused, blurred shadows are gone from widgets that animate, hidden pages do no work, and knobs repaint only when their own modulation changes.
- Engine: the granulator is about 3.5x faster (window lookup table, active-grain list, no modulo per sample), and filter and phaser coefficients update every 8 samples.
