Early test version. Please report anything that sounds or behaves wrong.

**Windows:** download `08-Vocal-Windows.zip`, extract it, and copy `08 Vocal.vst3` to `C:\Program Files\Common Files\VST3`.

**macOS 12 or later:** download `08-Vocal-macOS.zip`, extract it, and copy `08 Vocal.vst3` to `~/Library/Audio/Plug-Ins/VST3` and `08 Vocal.component` to `~/Library/Audio/Plug-Ins/Components`. The build is not notarized, so then run this in Terminal:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"08 Vocal.vst3" ~/Library/Audio/Plug-Ins/Components/"08 Vocal.component"
```

In FL Studio, open **Options > Manage plugins** and choose **Find installed plugins**.
