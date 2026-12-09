# Texturizer 7.0.0 for macOS

Texturizer is a zero-latency audio effect by Glinki Audio. It layers looping textures over your input and follows its dynamics and frequency content.

The [macOS build](https://github.com/bezdess/Texturizer_MAC/actions/workflows/texturizer-macos.yml) includes universal VST3 and Audio Unit plugins for Apple Silicon and Intel. Open the latest successful run, download the artifact, unzip it, then open the DMG and run Install Texturizer.pkg. The installer is not Apple-notarized.

The factory Glinki Audio Textures Pack is supplied separately. Use **Choose Folder** in Texturizer to locate the pack or select a folder with your own audio textures.

Building from source requires JUCE 8.0.8. Run `python3 scripts/generate-gatx-key.py` with the original build key set in `TEXTURIZER_GATX_KEY` to enable compatibility with the factory pack.
