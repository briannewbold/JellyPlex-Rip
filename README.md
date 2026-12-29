# Discport

A native Qt Quick front end for the local JellyPlex installation. Open Discport from the Omarchy launcher. It follows the current desktop theme and shows both optical drives, recovery decisions, the active transfer, queued files and recent disc results.

When MakeMKV Automatic is open, Discport shares its workers. Otherwise choose **Start ripping** to start the same supervisor as a background user service. Insert discs after starting. Closing Discport leaves jobs running. To switch from background supervision to the original terminal supervisor, wait until the drives are idle and choose **Stop watching** before opening MakeMKV Automatic. MakeMKV Transfers can run at any time.

| Key | Action |
| --- | --- |
| Space | Start automatic ripping if stopped, otherwise start the transfer service |
| M | Switch between movies and episodes for new scans |
| R | Toggle automatic re-ripping |
| D | Choose the transfer destination |
| ? | Show shortcuts |
| Q | Close Discport |

Build with `bin/test` and install with `cmake --install build --prefix ~/.local`. Requires the local MakeMKV scripts in ~/.local/bin with MKV_HEADLESS and gui_status support, ~/Work/jellyplex/monitor.py, and the JellyPlex monitor publishing in /run/jellyplex. The Python adapter runs asynchronously when the monitor publishes changes. No separate credentials or remote API are needed.

For a screenshot with simulated activity run `DISCPORT_PREVIEW="$PWD/tests/preview.json" omarchy agent look app -- ./build/discport`.
