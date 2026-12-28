# Modular Night Light

**A daily schedule of screen temperatures for KDE Plasma on Wayland.**

LuzRoja lets you start the evening with a mild tint and gradually switch to warmer settings through a series of phases. Drag the dividers on the 24-hour timeline to adjust the schedule, or move a temperature slider to preview the tint on your screen.

[Download](https://github.com/52mario72/modular-night-light/releases) · [Report an issue](https://github.com/52mario72/modular-night-light/issues) · [Build from source](#build-from-source)

![LuzRoja showing five temperature phases and a 24-hour timeline](docs/screenshots/luzroja.png)

## Install

Requires **Plasma 6.8 or later on Wayland**, with KWin and KNightTime. Download the package matching your distribution from [GitHub Releases](https://github.com/52mario72/modular-night-light/releases/tag/v0.2.0).

| Distribution | Install the downloaded package |
| --- | --- |
| Arch Linux and compatible systems such as CachyOS | `sudo pacman -U ./luzroja-*-x86_64.pkg.tar.zst` |
| Fedora 44 and 45 (x86_64) | `sudo dnf install ./luzroja-0.2.0-1.fcXX.x86_64.rpm` (replace `XX` with your Fedora version) |
| Alpine Edge (x86_64) | Install the release signing key in `/etc/apk/keys/`, then run `sudo apk add ./luzroja-0.2.0-r0.apk` |
| openSUSE Tumbleweed (x86_64) | `sudo zypper install ./luzroja-0.2.0-0.tumbleweed.x86_64.rpm` |
| Debian sid with Plasma 6.8 from experimental (amd64) | `sudo apt install ./luzroja_0.2.0-1_amd64.deb` |
| Other distributions | Build from source using your distribution's Qt and KDE packages. |

The Debian package requires a system already running the Plasma 6.8 stack from experimental. Stock Debian sid and Kubuntu 26.10 did not meet that requirement when this release was tested.

After installation, open **System Settings → Display & Monitor → Modular Night Light**. The package automatically adds this entry **below Night Light**; it opens the LuzRoja window. **If System Settings was open during installation, close and reopen it.** You can also launch **LuzRoja** from the app menu or KRunner.

## Set up your evening

- **Choose your phases.** Set a start time and temperature for each phase. The same schedule runs every day, including overnight.
- **Follow the sun if you like.** Link the first phase to KDE sunset and the start of daytime to KDE sunrise, or enter your own times. If sunset would put phases out of order, LuzRoja keeps the custom start time and shows a warning.
- **Preview before committing.** Move a slider to preview the temperature in KWin, even while the schedule is paused. The day and final-phase temperatures can follow KDE or use custom values.
- **Run in the tray.** Enable tray autostart in the app. KWin's Night Light switch remains in charge. Pausing or quitting restores the settings LuzRoja managed.

## Language

The interface follows your system language when the app starts. English and Spanish are included; other languages fall back to English. Restart LuzRoja after changing your desktop language.

## Build from source

Install a C++20 compiler, CMake 3.24+, Ninja, Qt 6.8+ (including Qt Linguist tools), KF6 KConfig and KStatusNotifierItem development packages, Kirigami, and QQC2 Desktop Style. The tests also need `dbus-run-session` and `kwriteconfig6`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./bin/luzroja --dry-run
```

For a system-wide install with the System Settings entry, configure with `-DCMAKE_INSTALL_PREFIX=/usr` and install with `sudo cmake --install build`, or use your distribution's package. Native installation provides access to KWin's session D-Bus service and installs the System Settings entry in Plasma's data directory.

## Troubleshooting

- **No tint change?** Check that you are in a Plasma Wayland session and that KDE Night Light is enabled. `--dry-run` deliberately skips screen previews.
- **Interrupted during a schedule?** Quit any running LuzRoja instance and run `luzroja --restore-kde` to restore the saved KDE settings.
- **Reporting a bug?** Include your distribution, Plasma/KWin version, LuzRoja version, and steps to reproduce it.

[GPL-2.0-or-later](LICENSE)
