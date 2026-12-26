# 08 Vocal

Turns the start of a vocal into a reverse-reverb riser that lands exactly where the vocal begins.
VST3 for Windows and macOS (FL Studio, Ableton Live, Cubase, Studio One, Reaper) and AU for macOS (Logic, GarageBand).

## Use

1. Put **08 Vocal** on the vocal's mixer track.
2. Press **CAPTURE**, play the song through the vocal's entry, and stop. The riser is now ready, and **AUTO PLACE** plays it right before the vocal every time.
3. Turn the dial for length, pick **VOX** or **INST**, and set the effects: click to switch, drag up or down for the amount.
4. To use it as a clip instead, drag the glowing ring, or **DRAG TO PROJECT**, into the project so that it ends where the vocal starts. This turns AUTO PLACE off, so you do not hear it twice.

You can also drop in an audio file or use **OPEN**. Click the waveform strip to choose the phrase, and scroll to zoom. Files have no position in the song, so AUTO PLACE needs a capture. If you move the vocal in the project, capture it again.

Exports and captures are saved in `Documents/08 Vocal`. Projects refer to those files, so keep them.

## Install

Download the zip for your system from the [latest release](https://github.com/Uriel-08ACT/08-vocal/releases/latest).

- **Windows:** copy `08 Vocal.vst3` to `C:\Program Files\Common Files\VST3`.
- **macOS:** copy `08 Vocal.vst3` to `~/Library/Audio/Plug-Ins/VST3` and `08 Vocal.component` to `~/Library/Audio/Plug-Ins/Components`.
  The build is not notarized, so macOS blocks a downloaded copy until you run:

  ```sh
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"08 Vocal.vst3" ~/Library/Audio/Plug-Ins/Components/"08 Vocal.component"
  ```

In FL Studio, open **Options > Manage plugins** and choose **Find installed plugins**.

## Build

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## License

AGPL-3.0, as required by the open source edition of [JUCE](https://juce.com). Anyone who receives the plugin may ask for its source.

The interface font is Chakra Petch, under the SIL Open Font License (`assets/OFL.txt`).
