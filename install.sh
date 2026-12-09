#!/usr/bin/env bash
#
# Install or remove letterglitch.
#
#   With no options it detects the available screensavers and installs for
#   every supported one:
#     - xscreensaver      -> ~/.local/bin + entry in ~/.xscreensaver
#     - xfce4-screensaver -> system directory (sudo) + menu entry
#
#   xfce4-screensaver (4.20+) only accepts hacks in system directories
#   (e.g. /usr/lib/xscreensaver): this is why sudo is required.  For
#   xscreensaver, ~/.local/bin plus the ~/.xscreensaver entry is enough.
#
set -euo pipefail

cd "$(dirname "$0")"

usage() {
    echo "usage: [--auto|--system|--xscreensaver|--user|--uninstall|--help]"
    echo "  --auto         detect screensavers and install for all of them (default)"
    echo "  --system       install for xfce4-screensaver (uses sudo)"
    echo "  --xscreensaver install for xscreensaver"
    echo "  --user         install only to ~/.local/bin"
    echo "  --uninstall    remove everything (uses sudo if needed)"
}

MODE="${1:-}"
case "$MODE" in
    --auto|--system|--xscreensaver|--user|--uninstall|"") ;;
    -h|--help) usage; exit 0 ;;
    *) echo "unknown option: $MODE" >&2; usage >&2; exit 1 ;;
esac

if [ "$(id -u)" -eq 0 ]; then
    echo "error: run without sudo; the password is requested when needed." >&2
    exit 1
fi

# SYS_DIR, SUDO and XSCREENSAVER_CONFIG can be overridden (useful for tests).
if [ -z "${SYS_DIR:-}" ]; then
    if [ -d /usr/libexec/xscreensaver ]; then
        SYS_DIR=/usr/libexec/xscreensaver
    else
        SYS_DIR=/usr/lib/xscreensaver
    fi
fi
SUDO="${SUDO-sudo}"
SYS_BIN="$SYS_DIR/letterglitch"
USER_BIN="$HOME/.local/bin/letterglitch"
DESKTOP="$HOME/.local/share/applications/screensavers/letterglitch.desktop"
XS_CONFIG="${XSCREENSAVER_CONFIG:-$HOME/.xscreensaver}"
if [ -z "${XS_HACK_DIR:-}" ]; then
    if [ -d /usr/share/xscreensaver/config ]; then
        XS_HACK_DIR=/usr/share/xscreensaver/config
    elif [ -d /usr/lib/xscreensaver/config ]; then
        XS_HACK_DIR=/usr/lib/xscreensaver/config
    else
        XS_HACK_DIR=/usr/share/xscreensaver/config
    fi
fi
XS_XML="$XS_HACK_DIR/letterglitch.xml"
USER_MAN="$HOME/.local/share/man/man6/letterglitch.6.gz"
SYS_MAN="/usr/share/man/man6/letterglitch.6.gz"

# ---------------------------------------------------------------- detection

xscreensaver_present() {
    command -v xscreensaver >/dev/null 2>&1 ||
    command -v xscreensaver-command >/dev/null 2>&1 ||
    [ -f "$XS_CONFIG" ] ||
    pgrep -x xscreensaver >/dev/null 2>&1
}

xfce4_screensaver_present() {
    command -v xfce4-screensaver >/dev/null 2>&1 ||
    command -v xfce4-screensaver-configure >/dev/null 2>&1 ||
    pgrep -f '[x]fce4-screensaver' >/dev/null 2>&1
}

# ------------------------------------------------------- xscreensaver setup

# Add or update the letterglitch entry in the programs: section of
# ~/.xscreensaver.  If the entry already exists, only the binary path is
# updated: any manually added options are preserved.
xscreensaver_add() {
    bin="$1"
    cfg="$XS_CONFIG"

    if [ ! -f "$cfg" ]; then
        printf '# XScreenSaver Preferences File\n# Created by letterglitch\nprograms: \\\n  %s \\n\\\n\n' "$bin" > "$cfg"
        echo "Created $cfg with the letterglitch entry."
        echo "Note: the file contains only letterglitch; use xscreensaver-settings"
        echo "      to add the other screensavers."
        return 0
    fi

    tmp=$(mktemp)
    awk -v bin="$bin" '
        function is_entry(s) {
            return s ~ /(^|[^A-Za-z0-9_])letterglitch([^A-Za-z0-9_]|$)/
        }
        function replace_bin(s,   pos, len) {
            if (match(s, /[^ \t\\]*letterglitch/)) {
                pos = RSTART; len = RLENGTH
                s = substr(s, 1, pos - 1) bin substr(s, pos + len)
            }
            return s
        }
        function with_newline(s) {
            if (s !~ /\\n[ \t]*$/) s = s " \\n"
            return s
        }
        function flush(   i, last, found) {
            found = 0
            for (i = 1; i <= n; i++)
                if (is_entry(blk[i])) found = 1

            if (found) {
                for (i = 1; i <= n; i++) {
                    line = blk[i]
                    if (is_entry(line)) line = replace_bin(line)
                    print line
                }
                return
            }

            last = blk[n]
            if (last ~ /^[ \t]*$/) {
                for (i = 1; i < n; i++) print blk[i]
                print "  " bin " \\n\\"
                print last
            } else {
                for (i = 1; i < n; i++) print blk[i]
                line = with_newline(blk[n])
                if (line !~ /\\$/) line = line " \\"
                print line
                print "  " bin " \\n"
            }
        }
        BEGIN { inprog = 0; n = 0 }
        {
            if (!inprog) {
                print
                if ($0 ~ /^[ \t]*programs[ \t]*:/) { inprog = 1; n = 0 }
                next
            }
            blk[++n] = $0
            if ($0 ~ /\\$/) next
            flush()
            inprog = 0; n = 0
        }
        END { if (inprog) flush() }
    ' "$cfg" > "$tmp"
    cat "$tmp" > "$cfg"
    rm -f "$tmp"
}

# Remove the letterglitch entry from ~/.xscreensaver.
xscreensaver_remove() {
    cfg="$XS_CONFIG"
    [ -f "$cfg" ] || return 0

    tmp=$(mktemp)
    awk '
        function is_entry(s) {
            return s ~ /(^|[^A-Za-z0-9_])letterglitch([^A-Za-z0-9_]|$)/
        }
        function flush(   i, last, found) {
            found = 0
            for (i = 1; i <= n; i++)
                if (is_entry(blk[i])) found = 1

            if (!found) {
                for (i = 1; i <= n; i++) print blk[i]
                return
            }

            last = ""
            for (i = 1; i <= n; i++) {
                if (is_entry(blk[i])) continue
                print blk[i]
                last = blk[i]
            }
            # If the last remaining line is a continuation, close the
            # resource with an empty line so it does not swallow what follows.
            if (last ~ /\\$/) print ""
        }
        BEGIN { inprog = 0; n = 0 }
        {
            if (!inprog) {
                print
                if ($0 ~ /^[ \t]*programs[ \t]*:/) { inprog = 1; n = 0 }
                next
            }
            blk[++n] = $0
            if ($0 ~ /\\$/) next
            flush()
            inprog = 0; n = 0
        }
        END { if (inprog) flush() }
    ' "$cfg" > "$tmp"
    cat "$tmp" > "$cfg"
    rm -f "$tmp"
}

# The Documentation button in xscreensaver-settings uses the manualCommand X
# resource.  On many systems the default xdg-open sends man: URIs to a browser
# and fails: if the user has no preference yet, configure a terminal in
# ~/.Xresources and load it immediately with xrdb.
xscreensaver_add_manual_command() {
    xres="${XRESOURCES_FILE:-$HOME/.Xresources}"

    if [ -f "$xres" ] &&
       grep -q '^[[:space:]]*\*manualCommand[[:space:]]*:' "$xres"; then
        return 0
    fi

    cmd=""
    if command -v xfce4-terminal >/dev/null 2>&1; then
        cmd="xfce4-terminal --title='%s manual' --hold --command='man %s'"
    elif command -v xterm >/dev/null 2>&1; then
        cmd="xterm -T '%s manual' -e man %s"
    elif command -v x-terminal-emulator >/dev/null 2>&1; then
        cmd="x-terminal-emulator -e man %s"
    else
        echo "warning: no terminal found for the Documentation button." >&2
        return 0
    fi

    {
        [ -s "$xres" ] && echo
        echo "! Open xscreensaver man pages in a terminal (Documentation button)."
        printf '*manualCommand: %s\n' "$cmd"
    } >> "$xres"

    if command -v xrdb >/dev/null 2>&1 && [ -n "${DISPLAY:-}" ]; then
        xrdb -merge "$xres" 2>/dev/null || true
    fi
}

# Install the XML that xscreensaver-settings uses to show the parameters.
# The path is compiled into xscreensaver-settings, so sudo is required.
xscreensaver_install_xml() {
    xml="$(pwd)/letterglitch.xml"
    [ -f "$xml" ] || return 1

    echo "Installing $XS_XML..."
    if $SUDO install -d "$XS_HACK_DIR" &&
       $SUDO install -m 644 "$xml" "$XS_XML"; then
        return 0
    fi

    echo "warning: cannot install $XS_XML." >&2
    echo "         The screensaver works, but the parameters will not appear" >&2
    echo "         in xscreensaver-settings." >&2
    return 1
}

# ---------------------------------------------------------------- removal

if [ "$MODE" = "--uninstall" ]; then
    rm -f "$USER_BIN" "$DESKTOP" "$USER_MAN"
    xscreensaver_remove
    if [ -e "$SYS_BIN" ]; then
        $SUDO rm -f "$SYS_BIN"
    fi
    if [ -e "$XS_XML" ]; then
        $SUDO rm -f "$XS_XML" || {
            echo "warning: cannot remove $XS_XML." >&2
        }
    fi
    if [ -e "$SYS_MAN" ]; then
        $SUDO rm -f "$SYS_MAN" || {
            echo "warning: cannot remove $SYS_MAN." >&2
        }
    fi
    echo "Removed."
    exit 0
fi

# --------------------------------------------------------------- dependencies

missing=""
for cmd in cc make pkg-config; do
    command -v "$cmd" >/dev/null 2>&1 || missing="$missing $cmd"
done
if [ -z "$missing" ]; then
    for p in cairo x11 xext; do
        pkg-config --exists "$p" || missing="$missing $p"
    done
fi
if [ -n "$missing" ]; then
    echo "error: missing:$missing" >&2
    echo "  Debian/Ubuntu: sudo apt install build-essential pkg-config libcairo2-dev libx11-dev libxext-dev" >&2
    echo "  Arch:          sudo pacman -S base-devel cairo libx11 libxext" >&2
    echo "  Fedora:        sudo dnf install gcc make pkgconf cairo-devel libX11-devel libXext-devel" >&2
    exit 1
fi

make letterglitch

# --------------------------------------------------------------- selection

want_xfce=0
want_xs=0

if [ -z "$MODE" ] || [ "$MODE" = "--auto" ]; then
    if xfce4_screensaver_present; then want_xfce=1; fi
    if xscreensaver_present; then want_xs=1; fi

    if [ "$want_xfce" -eq 1 ] || [ "$want_xs" -eq 1 ]; then
        echo "Detected screensavers:"
        if [ "$want_xfce" -eq 1 ]; then echo "  - xfce4-screensaver"; fi
        if [ "$want_xs" -eq 1 ]; then echo "  - xscreensaver"; fi
        echo
    else
        printf 'No supported screensaver detected.\n'
        printf 'How do you want to install it?\n'
        printf '  1) xscreensaver      -> %s\n' "$USER_BIN"
        printf '  2) xfce4-screensaver -> %s (requires sudo)\n' "$SYS_BIN"
        printf '  3) user only         -> %s\n\n' "$USER_BIN"
        choice=""
        read -r -p "Choice [1/2/3] (enter = 3): " choice || true
        case "${choice:-3}" in
            1) want_xs=1 ;;
            2) want_xfce=1 ;;
            3) ;;
            *) echo "Invalid choice." >&2; exit 1 ;;
        esac
    fi
elif [ "$MODE" = "--system" ]; then
    want_xfce=1
elif [ "$MODE" = "--xscreensaver" ]; then
    want_xs=1
fi

# --------------------------------------------------------------- install

install -d "$HOME/.local/bin"
install -m 755 letterglitch "$USER_BIN"

# The man page powers the Documentation button in xscreensaver-settings.
if [ -f letterglitch.6 ]; then
    install -d "$HOME/.local/share/man/man6"
    gzip -c letterglitch.6 > "$USER_MAN"
    chmod 644 "$USER_MAN"
fi

# Register xscreensaver first: this does not depend on sudo and works even if
# the system-wide xfce4-screensaver installation fails.
xs_settings_ok=0
if [ "$want_xs" -eq 1 ]; then
    xscreensaver_add "$USER_BIN"
    xscreensaver_add_manual_command
    if xscreensaver_install_xml; then xs_settings_ok=1; fi
fi

xfce_ok=0
if [ "$want_xfce" -eq 1 ]; then
    echo "Installing $SYS_BIN..."
    if $SUDO install -d "$SYS_DIR" &&
       $SUDO install -m 755 letterglitch "$SYS_BIN"; then
        make install-desktop DESKTOP_BIN="$SYS_BIN"
        xfce_ok=1
    else
        echo "warning: xfce4-screensaver installation failed." >&2
        echo "         The user binary is still available at $USER_BIN." >&2
    fi

    if [ "$xfce_ok" -eq 1 ] && [ -f letterglitch.6 ]; then
        man_tmp=$(mktemp)
        gzip -c letterglitch.6 > "$man_tmp"
        if ! { $SUDO install -d "$(dirname "$SYS_MAN")" &&
               $SUDO install -m 644 "$man_tmp" "$SYS_MAN"; }; then
            echo "warning: cannot install $SYS_MAN." >&2
        fi
        rm -f "$man_tmp"
    fi
fi

echo
echo "Installed to $USER_BIN"
if [ "$xfce_ok" -eq 1 ]; then
    echo "xfce4-screensaver: $SYS_BIN + screensaver menu entry."
fi
if [ "$want_xs" -eq 1 ]; then
    echo "xscreensaver: entry added to $XS_CONFIG ($USER_BIN)."
    if [ "$xs_settings_ok" -eq 1 ]; then
        echo "  parameters (glow, speed, colors, font...) available in"
        echo "  xscreensaver-settings -> Settings."
    else
        echo "  note: to get the parameters in xscreensaver-settings, copy"
        echo "  letterglitch.xml to $XS_HACK_DIR (sudo)."
    fi
fi

if [ "$xfce_ok" -eq 1 ]; then
    echo
    echo "Restart the session (or the xfce4-screensaver daemon), then:"
    echo "Settings -> Screensaver -> 'Letter Glitch'."
fi
if [ "$want_xs" -eq 1 ]; then
    echo "xscreensaver reloads its configuration automatically; if needed:"
    echo "  xscreensaver-command -restart"
    echo "Then choose 'letterglitch' in xscreensaver-settings."
fi
if [ "$want_xfce" -eq 0 ] && [ "$want_xs" -eq 0 ]; then
    echo "Try: $USER_BIN -preview"
fi
