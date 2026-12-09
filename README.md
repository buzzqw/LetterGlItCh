<p align="center">
  <img src="preview.png" alt="LetterGlItCh — neon letter screensaver" width="900">
</p>

<h1 align="center">LetterGlItCh</h1>

<p align="center">
  <b>A Linux screensaver with letters and symbols glitching through neon colors.</b><br>
  Inspired by the <i>LetterGlitch</i> effect from <a href="https://tpoe.dev/">tpoe.dev</a>.<br>
  Works with <b>xscreensaver</b>, <b>xfce4-screensaver</b>, <b>native Wayland</b>
  (wlr-layer-shell), on the root window or as a preview window.
</p>

<p align="center">
  <a href="https://github.com/buzzqw/LetterGlItCh/releases/latest"><img src="https://img.shields.io/github/v/release/buzzqw/LetterGlItCh?label=release" alt="Latest release"></a>
  <a href="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml"><img src="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml/badge.svg" alt="Build status"></a>
  <img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT License">
  <img src="https://img.shields.io/badge/Linux-X11%20%2B%20Wayland-1793D1?logo=linux&logoColor=white" alt="Linux X11 and Wayland">
</p>

A grid of monospace characters that constantly change letter and color, fading
smoothly through a vivid neon palette (electric cyan, teal, purple) with a
subtle vignette at the edges. It is not the usual dull Matrix green: the palette
is bright and saturated.

The project is an independent C implementation with no external assets and fast
rendering through **cairo** and **MIT-SHM**.

---

## Contents

- [Features](#features)
- [Requirements](#requirements)
- [Installation](#installation)
  - [Debian / Ubuntu (.deb)](#debian--ubuntu-deb)
  - [Fedora / RHEL (.rpm)](#fedora--rhel-rpm)
  - [Any distribution (.run)](#any-distribution-run)
  - [From source](#from-source)
- [Configuration](#configuration)
- [Native Wayland](#native-wayland)
- [Command-line usage](#command-line-usage)
- [Uninstallation](#uninstallation)
- [Building packages](#building-packages)
- [How it works](#how-it-works)
- [Troubleshooting](#troubleshooting)
- [Support the project](#support-the-project)
- [License](#license)

---

## Features

- letters that continuously change glyph and color with a smooth fade
- default palette from the original site: `#07fdd7`, `#017e6b`, `#241a38`
- radial vignette at the edges, as in the original panel
- optional neon glow (`-glow`)
- works with **xscreensaver**, **xfce4-screensaver**, on the root window or as
  a preview window
- **native Wayland** backend: `wlr-layer-shell` overlay for Sway, Hyprland and
  other wlroots compositors, plus an `xdg-shell` fullscreen mode
- **multi-monitor** Wayland overlay: one independent layer surface per output
  with `-all-outputs`, or target a specific output with `-output NAME`
- **Settings** panel in `xscreensaver-settings` for glow, brightness, speed,
  density, fade, fps, font, palette, background, characters and more
- fast rendering: cairo + X11 MIT-SHM / Wayland `wl_shm`, redrawing only the
  cells that change
- no exotic dependencies: just cairo, X11 and Xext
- a single C file, no external assets
- MIT license

---

## Requirements

- **Linux** with **X11** or **Wayland**
- on X11, one of:
  - `xscreensaver` (recommended, with the full settings panel)
  - `xfce4-screensaver`
- on Wayland:
  - for the overlay mode, a compositor with `wlr-layer-shell`
    (Sway, Hyprland, Wayfire, etc.)
  - for the fullscreen mode, any compositor with `xdg-shell`
- for the prebuilt packages: `glibc` ≥ 2.34
  (Debian 12+, Ubuntu 22.04+, Fedora 39+, RHEL 9+)

### If you use the `.deb` package

```bash
sudo apt install ./letterglitch_1.5.0_amd64.deb
```

Dependencies (`libcairo2`, `libx11-6`, `libxext6`) are installed automatically
by `apt` if missing.

### If you use the `.rpm` package

```bash
sudo dnf install ./letterglitch-1.5.0-1.x86_64.rpm
```

On RHEL/CentOS you may need the repositories that provide cairo/X11 (they are
already enabled in a standard desktop installation).

### If you use the `.run` or build from source

You need a compiler and the development libraries:

| Distribution | Command |
|---|---|
| Debian / Ubuntu | `sudo apt install build-essential pkg-config libcairo2-dev libx11-dev libxext-dev libwayland-dev` |
| Fedora / RHEL | `sudo dnf install gcc make pkgconf cairo-devel libX11-devel libXext-devel wayland-devel` |
| Arch / Manjaro | `sudo pacman -S base-devel cairo libx11 libxext wayland` |
| openSUSE | `sudo zypper install gcc make pkg-config cairo-devel libX11-devel libXext-devel wayland-devel` |

Wayland support is optional at build time: if `wayland-client` and
`wayland-scanner` are not available, the binary is built with the X11 backend
only.

---

## Installation

### Debian / Ubuntu (.deb)

Download the `.deb` from the [releases page](https://github.com/buzzqw/LetterGlItCh/releases/latest)
or build it yourself with `packaging/build-deb.sh`.

```bash
cd ~/Downloads
sudo apt install ./letterglitch_1.5.0_amd64.deb
```

The package installs:

- `/usr/lib/xscreensaver/letterglitch` (binary for xscreensaver and xfce4-screensaver)
- `/usr/bin/letterglitch` (symlink for command-line use)
- `/usr/share/xscreensaver/config/letterglitch.xml` (Settings panel)
- `/usr/share/applications/screensavers/letterglitch.desktop` (menu entry)
- `/usr/share/man/man6/letterglitch.6.gz` (man page used by the Documentation button)

### Fedora / RHEL (.rpm)

Download the `.rpm` from the [releases page](https://github.com/buzzqw/LetterGlItCh/releases/latest)
or build it yourself with `packaging/build-rpm.sh`.

```bash
cd ~/Downloads
sudo dnf install ./letterglitch-1.5.0-1.x86_64.rpm
```

The package installs:

- `/usr/libexec/xscreensaver/letterglitch`
- `/usr/bin/letterglitch` (symlink)
- `/usr/share/xscreensaver/config/letterglitch.xml`
- `/usr/share/applications/screensavers/letterglitch.desktop`
- `/usr/share/man/man6/letterglitch.6.gz`

### Any distribution (.run)

The `.run` file is a self-extracting installer: it compiles the program on the
target machine, so the build dependencies listed above are required.

```bash
chmod +x letterglitch-1.5.0.run
./letterglitch-1.5.0.run
```

With no options the installer detects the available screensavers and sets up
every supported one:

- **xscreensaver** → installs to `~/.local/bin`, adds the entry to
  `~/.xscreensaver`, copies `letterglitch.xml` to
  `/usr/share/xscreensaver/config` (asks for sudo), installs the man page to
  `~/.local/share/man/man6` and, if missing, sets `manualCommand` in
  `~/.Xresources` (loaded immediately with `xrdb`) so the **Documentation**
  button opens the man page instead of the browser
- **xfce4-screensaver** → installs to `/usr/lib/xscreensaver` and creates the
  menu entry (asks for sudo)

Available options:

```bash
./letterglitch-1.5.0.run                 # detect and install for every supported screensaver
./letterglitch-1.5.0.run --system        # xfce4-screensaver only (sudo)
./letterglitch-1.5.0.run --xscreensaver  # xscreensaver only
./letterglitch-1.5.0.run --user          # ~/.local/bin only
./letterglitch-1.5.0.run --uninstall     # remove everything
```

### From source

```bash
git clone https://github.com/buzzqw/LetterGlItCh.git
cd LetterGlItCh
make
./letterglitch -preview          # 960x540 window, q/Esc to quit
./letterglitch -preview 1280x720 # custom size
```

To install from source, use the same installer:

```bash
./install.sh                     # detect screensavers
./install.sh --xscreensaver
./install.sh --system
./install.sh --user
./install.sh --uninstall
```

To build the `.run` package from source:

```bash
make run
```

---

## Configuration

### xscreensaver

After installation, xscreensaver reloads its configuration automatically. If
needed:

```bash
xscreensaver-command -restart
```

Then open `xscreensaver-settings`, select **Letterglitch** and press
**Settings**. The following options are available:

- **Neon glow**
- **Brightness**
- **Glitch interval** (ms)
- **Glitch density**
- **Fade** (ms)
- **Frame rate**
- **Font size**
- **Font**
- **Palette** (`#rrggbb,#rrggbb,...`)
- **Background**
- **Characters**
- **Vignette**
- **Color fade**
- **Cell width / height**

The values are saved by xscreensaver in the `programs:` line of
`~/.xscreensaver`. When reinstalling, the binary path is updated without
losing the chosen options.

### xfce4-screensaver

Open **Settings → Screensaver** and choose **Letter Glitch**.

To customize the parameters, edit the `Exec=` line of:

```
~/.local/share/applications/screensavers/letterglitch.desktop
```

Example:

```
Exec=/usr/lib/xscreensaver/letterglitch -fontsize 36 -glow 0.3
```

Reinstalling updates only the program path: the options are preserved.

---

## Native Wayland

The same binary includes a native Wayland backend and does not require
XWayland for the modes below.

### Overlay mode (wlroots)

```bash
letterglitch -wayland-layer
```

This creates a fullscreen overlay using `wlr-layer-shell`. It works on Sway,
Hyprland, Wayfire and other wlroots-based compositors. The overlay has no
keyboard input: you start it when the session is idle and kill it on resume.

To cover every monitor, use `-all-outputs`:

```bash
letterglitch -wayland-layer -all-outputs
```

This starts one independent process per `wl_output` (each with its own
animation). You can also target one monitor explicitly:

```bash
letterglitch -wayland-layer -output HEADLESS-1
letterglitch -wayland-layer -output-index 1
```

Use `-output-index` when the compositor does not expose output names.

Example with `swayidle`:

```ini
# ~/.config/swayidle/config
timeout 300  'letterglitch -wayland-layer' \
resume       'pkill -f "letterglitch -wayland-layer"'
```

Example with `hypridle`:

```ini
# ~/.config/hypr/hypridle.conf
general {
    lock_cmd = pidof hyprlock || hyprlock
}

listener {
    timeout = 300
    on-timeout = letterglitch -wayland-layer -all-outputs
    on-resume = pkill -f "letterglitch -wayland-layer"
}
```

### Fullscreen mode (any compositor)

```bash
letterglitch -wayland-fullscreen
```

This creates a normal fullscreen `xdg-shell` window. It works on every
compositor that implements `xdg-shell`, including GNOME and KDE Plasma, and
exits on a key press when the compositor gives it keyboard focus. It is not
automatically tied to the desktop idle/lock mechanism.

### Automatic selection

```bash
letterglitch -wayland   # layer if wlr-layer-shell exists, otherwise fullscreen
letterglitch -x11       # force the X11 backend
```

### GNOME and KDE Plasma

Modern GNOME and KDE Plasma do not run external screensaver executables:

- **GNOME Shell** owns the lock screen. Extensions are disabled in the
  `unlock-dialog` session mode, so a third-party screensaver cannot attach to
  it. On X11 you can disable the GNOME lock and use xscreensaver instead.
- **KDE Plasma** uses `kscreenlocker`. It does not launch external screensaver
  programs, but it does support QML wallpaper plugins for the lock screen.
  A native KDE integration would therefore be a separate QML/Plasma wallpaper
  plugin, not this C binary.

`letterglitch -wayland-fullscreen` can still be launched manually or by an
idle helper on these desktops, but it will be a normal fullscreen window, not
their native lock screen.

---

## Command-line usage

```bash
letterglitch -preview                 # preview window
letterglitch -preview 1280x720        # custom size
letterglitch -root                    # draw on the root window
letterglitch -window 0x123456         # draw into the given X window
letterglitch -snapshot test.png -size 1920x1080
letterglitch -wayland-layer           # native Wayland overlay (wlroots)
letterglitch -wayland-layer -all-outputs  # overlay on every monitor
letterglitch -wayland-fullscreen      # native Wayland fullscreen window
```

Main options:

```
-colors LIST       palette, e.g. "#07fdd7,#017e6b,#241a38"
                   (repeating a color makes it more frequent)
-bg COLOR          background color (default #101010)
-chars STRING      characters to use (UTF-8; the font must contain them)
-font NAME         font (default "monospace")
-fontsize N        size in pixels (default 32)
-cellw N -cellh N  cell width and height (default: computed from the font)
-brightness F      brightness multiplier (default 1.0)
-glow F            neon glow 0..1 (default 0; costs more CPU)
-no-glow           disable the glow
-vignette          darken the edges (default)
-no-vignette       edges without vignette
-smooth            smooth color fading (default)
-no-smooth         immediate color changes
-speed MS          interval between glitches in ms (default 33)
-density F         fraction of cells that change at each glitch (default 0.05)
-fade MS           fade duration in ms (default 300)
-fps N             maximum frames per second (default 30)
-seed N            random seed
-duration SEC      exit after SEC seconds
-size WxH          window/preview/snapshot size
-preview [WxH]     resizable preview window
-root              draw on the root window
-window ID         draw into the given X window
-snapshot FILE.png save one frame and exit
-wayland           Wayland: layer if available, otherwise fullscreen
-wayland-layer     Wayland overlay via wlr-layer-shell
-wayland-fullscreen Wayland fullscreen xdg-shell window
-output NAME       target one Wayland output
-output-index N    target the Nth Wayland output
-all-outputs       one layer surface per Wayland output
-x11               force the X11 backend
-help              help
-version           version
```

Both single-dash (`-glow`) and double-dash (`--glow`) options are accepted for
xscreensaver compatibility.

### Palette examples

Even brighter:

```bash
letterglitch -colors "#07fdd7,#00fff0,#7bffcf,#017e6b,#241a38" -glow 0.35
```

Cyan/teal only:

```bash
letterglitch -colors "#07fdd7,#00e0c0,#013d35"
```

With purple accents:

```bash
letterglitch -colors "#A476FF,#07fdd7,#241a38"
```

Denser (more cells, more CPU):

```bash
letterglitch -fontsize 20
```

Larger and more readable:

```bash
letterglitch -fontsize 40
```

---

## Uninstallation

### Debian/Ubuntu package

```bash
sudo apt remove letterglitch
```

### Fedora/RHEL package

```bash
sudo dnf remove letterglitch
```

### `.run` installer

```bash
./letterglitch-1.5.0.run --uninstall
```

This removes the binaries, the `~/.xscreensaver` entry, the XML file and the
menu entry.

---

## Building packages

Packages are written to `dist/`.

### All packages

```bash
packaging/build-all.sh
```

### Debian/Ubuntu only

Requires `dpkg-deb`:

```bash
packaging/build-deb.sh
```

### Fedora/RHEL only

Requires `rpmbuild`:

```bash
packaging/build-rpm.sh
```

### `.run` only

```bash
./make-run.sh
```

---

## How it works

- character grid whose cell matches the advance of the monospace font
  (32 px → about 19×40 px per cell)
- every `speed` ms a fraction `density` of the cells receives a new character
  and a new target color
- the current color interpolates toward the target over `fade` ms
- the vignette is applied while drawing, fading colors toward the background
- the frame is drawn into a cairo image and transferred to the window with
  MIT-SHM; only changed cells are redrawn
- the optional glow renders the scene at 1/4 resolution, blurs it and adds it
  to the final frame
- under xscreensaver the program draws into the window specified by
  `$XSCREENSAVER_WINDOW`
- the settings panel in xscreensaver-settings is generated from
  `letterglitch.xml`

### Performance

Each glyph is rendered once and then copied into the buffer; on X11 only
changed bands are sent to the server, and on Wayland only damaged rectangles
are copied into the next `wl_shm` buffer. With `-glow` the glow layer is updated
every other frame.

---

## Troubleshooting

### The Documentation button shows "URI not supported"

`xscreensaver-settings` opens the manual through the X resource
`manualCommand`, which by default uses `xdg-open man:...`. On some systems
`xdg-open` passes the URI to Chrome, which does not support the `man:` scheme.

The `.run` installer automatically configures a terminal in `~/.Xresources`.
If you installed the `.deb`/`.rpm` package and the problem persists, add it
manually:

```bash
cat >> ~/.Xresources <<'EOF'
*manualCommand: xfce4-terminal --title='%s manual' --hold --command='man %s'
EOF
xrdb -merge ~/.Xresources
```

If you do not use `xfce4-terminal`, replace it with
`xterm -T '%s manual' -e man %s` or your preferred terminal. Then reopen
`xscreensaver-settings`.

### Wayland

- `cannot connect to a Wayland compositor`: make sure `WAYLAND_DISPLAY` and
  `XDG_RUNTIME_DIR` are set in the environment that starts the program.
- `wlr-layer-shell not available`: the compositor is not wlroots-based (or
  does not expose the protocol). Use `-wayland-fullscreen` instead, or run
  under Sway/Hyprland/Wayfire.
- To cover all monitors use `-all-outputs`; use `-output NAME` or
  `-output-index N` to target a single output.
- On GNOME/KDE the native lock screen cannot run external programs. Use the
  X11/xscreensaver workaround or the fullscreen mode instead.

On an X11 session, the program still uses X11 even if XWayland is present;
use `-wayland-layer` or `-wayland-fullscreen` explicitly to select Wayland.

---

## Support the project

If LetterGlItCh is useful to you, you can support development through
[PayPal](https://www.paypal.com/cgi-bin/webscr?cmd=_donations&business=azanzani@gmail.com&item_name=Support+LetterGlItCh+Project).

[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20me-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/buzzqw)

---

## License

Distributed under the **MIT** license. See [LICENSE](LICENSE).

The name "LetterGlitch" refers to the original effect from
[tpoe.dev](https://tpoe.dev/); this project is an independent implementation
for X11 and is not affiliated with tpoe.dev.
