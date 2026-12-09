<p align="center">
  <img src="preview.png" alt="LetterGlItCh — neon letter screensaver" width="900">
</p>

<h1 align="center">LetterGlItCh</h1>

<p align="center">
  <b>A Linux/X11 screensaver with letters and symbols glitching through neon colors.</b><br>
  Inspired by the <i>LetterGlitch</i> effect from <a href="https://tpoe.dev/">tpoe.dev</a>.<br>
  Works with <b>xscreensaver</b>, <b>xfce4-screensaver</b>, on the root window or as a preview window.
</p>

<p align="center">
  <a href="https://github.com/buzzqw/LetterGlItCh/releases/latest"><img src="https://img.shields.io/github/v/release/buzzqw/LetterGlItCh?label=release" alt="Latest release"></a>
  <a href="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml"><img src="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml/badge.svg" alt="Build status"></a>
  <img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT License">
  <img src="https://img.shields.io/badge/Linux-X11-1793D1?logo=linux&logoColor=white" alt="Linux X11">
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
- **Settings** panel in `xscreensaver-settings` for glow, brightness, speed,
  density, fade, fps, font, palette, background, characters and more
- fast rendering: cairo + X11 MIT-SHM, redrawing only the cells that change
- no exotic dependencies: just cairo, X11 and Xext
- a single C file, no external assets
- MIT license

---

## Requirements

- **Linux with X11** (not native Wayland; XWayland is required on Wayland)
- one of:
  - `xscreensaver` (recommended, with the full settings panel)
  - `xfce4-screensaver`
- for the prebuilt packages: `glibc` ≥ 2.34
  (Debian 12+, Ubuntu 22.04+, Fedora 39+, RHEL 9+)

### If you use the `.deb` package

```bash
sudo apt install ./letterglitch_1.3.2_amd64.deb
```

Dependencies (`libcairo2`, `libx11-6`, `libxext6`) are installed automatically
by `apt` if missing.

### If you use the `.rpm` package

```bash
sudo dnf install ./letterglitch-1.3.2-1.x86_64.rpm
```

On RHEL/CentOS you may need the repositories that provide cairo/X11 (they are
already enabled in a standard desktop installation).

### If you use the `.run` or build from source

You need a compiler and the development libraries:

| Distribution | Command |
|---|---|
| Debian / Ubuntu | `sudo apt install build-essential pkg-config libcairo2-dev libx11-dev libxext-dev` |
| Fedora / RHEL | `sudo dnf install gcc make pkgconf cairo-devel libX11-devel libXext-devel` |
| Arch / Manjaro | `sudo pacman -S base-devel cairo libx11 libxext` |
| openSUSE | `sudo zypper install gcc make pkg-config cairo-devel libX11-devel libXext-devel` |

---

## Installation

### Debian / Ubuntu (.deb)

Download the `.deb` from the [releases page](https://github.com/buzzqw/LetterGlItCh/releases/latest)
or build it yourself with `packaging/build-deb.sh`.

```bash
cd ~/Downloads
sudo apt install ./letterglitch_1.3.2_amd64.deb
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
sudo dnf install ./letterglitch-1.3.2-1.x86_64.rpm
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
chmod +x letterglitch-1.3.2.run
./letterglitch-1.3.2.run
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
./letterglitch-1.3.2.run                 # detect and install for every supported screensaver
./letterglitch-1.3.2.run --system        # xfce4-screensaver only (sudo)
./letterglitch-1.3.2.run --xscreensaver  # xscreensaver only
./letterglitch-1.3.2.run --user          # ~/.local/bin only
./letterglitch-1.3.2.run --uninstall     # remove everything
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

## Command-line usage

```bash
letterglitch -preview                 # preview window
letterglitch -preview 1280x720        # custom size
letterglitch -root                    # draw on the root window
letterglitch -window 0x123456         # draw into the given X window
letterglitch -snapshot test.png -size 1920x1080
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
./letterglitch-1.3.2.run --uninstall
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

Each glyph is rendered once and then copied into the buffer; only changed
bands are sent to the X server. With `-glow` the glow layer is updated every
other frame.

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

The program draws on X11. On a Wayland session it works through XWayland, but
the screensaver must be started by an X11 daemon (xscreensaver or
xfce4-screensaver).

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
