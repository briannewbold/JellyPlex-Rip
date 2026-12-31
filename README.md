# JellyPlex Rip

A native Qt Quick front end for the local JellyPlex installation. Open JellyPlex Rip from the Omarchy launcher. It follows the current desktop theme and shows both optical drives, recovery decisions, the active transfer, queued files and recent disc results.

[JellyPlex Stream](JellyPlex-Stream/) is the standalone companion app for USB capture-card preview, local MKV recording, and archiving to the 1 TB drive.

When MakeMKV Automatic is open, JellyPlex Rip shares its workers. Otherwise choose **Start ripping** to start the same supervisor as a background user service. Insert discs after starting. Closing JellyPlex Rip leaves jobs running. To switch from background supervision to the original terminal supervisor, wait until the drives are idle and choose **Stop watching** before opening MakeMKV Automatic. MakeMKV Transfers is an optional monitor. Neither terminal window needs to be open.

## Install on Omarchy (x86-64)

First install or update [JellyPlex](https://github.com/briannewbold/JellyPlex#install) on the same computer. The desktop package uses its MakeMKV workers, transfer settings and monitor service. It does not install media servers or change your storage configuration.

Download the **discport** package from [Releases](https://github.com/briannewbold/JellyPlex-Rip/releases/latest) and its matching SHA256SUMS file. From the download directory for version 1.1.0, run

```sh
sha256sum -c SHA256SUMS
sudo pacman -U ./discport-1.1.0-1-x86_64.pkg.tar.zst
```

Open **JellyPlex Rip** in the launcher. This is a community build for Arch and Omarchy. Check GitHub Releases for updates.

The installer and JellyPlex Rip share a single optional GitHub star prompt per desktop user. Accepting stars [JellyPlex](https://github.com/briannewbold/JellyPlex) with your active GitHub CLI account. If unavailable, the repository opens in your browser so you can click **Star** yourself. Declining skips the request permanently for that user profile.

## JellyPlex Touch

When the standard local [JellyPlex Touch](https://github.com/briannewbold/JellyPlex/blob/main/TOUCH.md) dashboard is installed, **Touch** opens its authenticated interface in your browser. The two clients use the same MakeMKV supervisor, drive panels and transfer service. If Touch pauses automatic ripping, use Touch to start a loaded disc manually or re-enable automatic mode. Closing either interface leaves active jobs alone. Earlier JellyPlex installations work without Touch.

## Drive settings and dashboard links

With the updated JellyPlex workers, Movies/Episodes, Re-rip and Recovery are captured when each drive starts a disc. Changing the controls sets the defaults for subsequent discs. Active cards display the settings for their own jobs, including during recovery and while another drive scans. The destination can still change until the transfer is finalized.

Dashboard URLs appear at the top of the window. Use localhost on the ripping computer and the appropriate network address on other devices. If the transfer process restricts access to its file descriptors, the queue stays visible and progress refreshes automatically. Run the app as your normal desktop user.

## Progress

With a resume-capable JellyPlex worker, a matching saved image prompts for 30 seconds. **Resume** is the default. **Delete and restart** removes the previous recovery. Open **Settings · Recovery storage** on the dashboard to clear inactive images.

Expand **Activity** below Transfers for the last 1,000 session entries. During ISO creation each drive shows recovered bytes, elapsed time, average speed and estimated time for the first pass. Damaged sectors can add considerable retry time. The percentage measures readable data copied, so it may finish below 100%.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Start automatic ripping if stopped, otherwise start the transfer service |
| M | Switch between movies and episodes for new discs |
| R | Toggle automatic re-ripping |
| I | Toggle Recovery for new discs. When on, create a temporary ISO before scanning and ripping. |
| D | Choose the transfer destination |
| ? | Show shortcuts |
| Q | Close JellyPlex Rip |

Build with `bin/test` and install with `cmake --install build --prefix ~/.local`. Requires CMake, a C++17 compiler, Qt 6 Base, Declarative, SVG and Wayland, Python and the JellyPlex installation above. The Python adapter runs asynchronously when the monitor publishes changes. No separate credentials or remote API are needed.

For a screenshot with simulated activity run `DISCPORT_PREVIEW="$PWD/tests/preview.json" omarchy agent look app -- ./build/discport`.
