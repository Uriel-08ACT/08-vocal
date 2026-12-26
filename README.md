# 08 Vocal

Turns the start of a vocal into a reverse-reverb riser that lands exactly where the vocal begins.
VST3 for Windows and macOS (FL Studio, Ableton Live, Cubase, Studio One, Reaper) and AU for macOS (Logic, GarageBand).

## Use

1. Put **08 Vocal** on the vocal's mixer track.
2. Get the vocal in: drop an audio file on the window, use **OPEN**, or press **CAPTURE** while the project plays and press it again to stop.
3. Click the waveform strip to choose the phrase. Scroll to zoom.
4. Turn the knob for length, pick **VOX** or **INST**, add effects, and press play.
5. Drag the glowing ring, or **DRAG TO PROJECT**, into the project so that it ends where the vocal starts.

Exports and captures are saved in `Documents/08 Vocal`. Projects refer to those files, so keep them.

## Install

Download the zip for your system from the latest **Actions > Build** run.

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
