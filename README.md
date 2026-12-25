# OLED Refresh

A small GNOME app that fills the screen with red, green, blue, or black and, when you want one, a bouncing countdown timer.

Use it for quick panel checks, or for a 30 minute pure-black OLED refresh.

## Features

- Fullscreen red, green, blue, and black fields
- Manual, 5 minute, 10 minute, 30 minute OLED Refresh, and custom timers
- Custom sessions from 30 minutes to 6 hours
- Any key or a click ends the session
- Optional dock icon with Start, Open, and Close
- Optional **OLED** tile in GNOME Quick Settings
- `oled-refresh --preset` starts the saved color and timer from a keyboard macro
- The screen stays on and the laptop stays awake while a session is running. After the session ends, Ubuntu dim, blank, and suspend timers apply again

## Supported systems

The launcher needs GTK 3. The Quick Settings tile needs GNOME Shell 45 or newer.

| System | Status |
| --- | --- |
| Ubuntu 26.04 LTS (GNOME Shell 50) | Tested |
| Ubuntu 24.04 LTS (GNOME Shell 46) | Supported |
| Ubuntu 24.10, 25.04, 25.10 | Supported |
| Other GNOME desktops with Shell 45–51 | Supported |
| GNOME Shell 44 and older | Launcher only |

Wayland and X11 sessions are both fine. The settings tile is a GNOME Shell extension, so other desktops can still run the main window.

## Install the `.deb`

Download `oled-refresh_1.0.0_amd64.deb` from the latest GitHub release, then:

```sh
sudo apt install ./oled-refresh_1.0.0_amd64.deb
```

Open **OLED Refresh** from the app menu.

On first launch, **30 min OLED Refresh** is selected, **Keep in dock** is off, and **Show in settings** is on. Log out and log in once so GNOME can load the settings tile.

## Use

1. Pick a color: Red, Green, Blue, or Black.
2. Pick a timer: Manual, 5 min, 10 min, 30 min OLED Refresh, or Custom.
3. Custom runs from 30 minutes to 6 hours. Type only the hour and minute numbers. The `h` and `min` labels sit outside those fields.
4. Tick **Keep in dock** to leave OLED Refresh in the dock after the window is closed. Pinning stays your choice. Right-click the dock icon for Start, Open, or Close.
5. Tick **Show in settings** to add an **OLED** tile under Airplane Mode. Click the tile to start. Click the arrow to open the app.
6. Press Start. Any key or a click ends the session. Timed sessions also end at `00:00`. A session started from the settings tile closes without opening the main window.

## Keyboard macro

Bind a mechanical-keyboard macro, or a GNOME custom shortcut, to:

```sh
oled-refresh --preset
```

That starts the color and timer currently saved in the app, including a custom duration such as 1 h 30 min. It does not open the launcher. When the session ends, the command exits.

In GNOME: **Settings → Keyboard → View and Customise Shortcuts → Custom Shortcuts**.

## Build from source

```sh
sudo apt install build-essential pkg-config libgtk-3-dev
make
./build/oled-refresh
```

Install into `/usr`:

```sh
sudo make install
```

Remove a source install:

```sh
sudo make uninstall
```

Build a Debian package:

```sh
sudo apt install debhelper
dpkg-buildpackage -us -uc -b
```

`dpkg-buildpackage` writes `oled-refresh_1.0.0_amd64.deb` in the parent directory.

## Project layout

```
src/                 C sources and shared header
data/                desktop file, icons, stylesheet, AppStream metadata
data/gnome-shell/    Quick Settings extension
debian/              Debian packaging
Makefile             build, install, and uninstall
```

Preferences live in `~/.config/oled-refresh.conf`.

## License

MIT. See [LICENSE](LICENSE).
