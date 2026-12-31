# JellyPlex Stream

![Live capture preview showing a generated test pattern](docs/preview.png)

JellyPlex Stream is a standalone Omarchy app for previewing and recording USB capture cards, including the OZC3AB (C3A USB3 Video). It records H.264 video and optional AAC audio in Matroska.

## Record a session

1. Connect the USB capture card and HDMI source. Open **JellyPlex Stream** from the launcher.
2. Choose a video device, one of its advertised resolutions and frame rates, and an audio input. For the C3A, the app prefers 1080p60 MJPEG when available and selects the matching HDMI audio source when PipeWire exposes it.
3. Enter a filename or leave it blank for a timestamp. Select **Start recording**, then **Stop and save** when finished.
4. The MKV is saved in the desktop's Videos folder under **JellyPlex Stream**. The app keeps this copy and archives a second copy to **/mnt/1TB/Streams**. If the drive is unavailable, select **Retry archive** when it is mounted and writable. Pending copies are also retried at the next launch.

If capture is interrupted, any data still available stays in a `.partial.mkv` file in the local folder. Archive copies use the recording's filename and preserve existing files at the destination.

| Shortcut | Action |
| --- | --- |
| Ctrl+R | Start recording or stop and save |
| Ctrl+Q | Close |
| F1 | Show shortcuts |

## Build and install

Requires CMake, a C++17 compiler, Qt 6 Base, Declarative and SVG, FFmpeg with libx264 and PulseAudio input support, `v4l-utils`, and `pactl` for audio discovery.

```sh
bin/test
cmake --install build --prefix ~/.local
```

For the same startup behavior as JellyPlex Rip, add the line below to `~/.config/hypr/autostart.lua`.

```lua
o.launch_on_start("gtk-launch jellyplex-stream")
```

Run `jellyplex-stream --test-pattern` to exercise preview and recording without a card. Its recordings go to **JellyPlex Stream Test** in Videos.

The offscreen tests run locally with `bin/test`. To enable the same checks on GitHub, copy `docs/github-actions-test.yml` to `.github/workflows/stream.yml` from an account with workflow write access.
