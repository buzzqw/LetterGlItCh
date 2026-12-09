#!/usr/bin/env bash
#
# Installa o rimuove letterglitch.
#
#   Senza opzioni rileva i salvaschermo presenti e installa per tutti quelli
#   supportati:
#     - xscreensaver      -> ~/.local/bin + voce in ~/.xscreensaver
#     - xfce4-screensaver -> directory di sistema (sudo) + voce nel menu
#
#   xfce4-screensaver (4.20+) accetta solo hack contenuti in directory di
#   sistema (es. /usr/lib/xscreensaver): per questo serve sudo. Con
#   xscreensaver basta ~/.local/bin e la voce in ~/.xscreensaver.
#
set -euo pipefail

cd "$(dirname "$0")"

usage() {
    echo "uso: [--auto|--system|--xscreensaver|--user|--uninstall|--help]"
    echo "  --auto         rileva i salvaschermo e installa per tutti (default)"
    echo "  --system       installa per xfce4-screensaver (usa sudo)"
    echo "  --xscreensaver installa per xscreensaver"
    echo "  --user         installa solo in ~/.local/bin"
    echo "  --uninstall    rimuove tutto (usa sudo se serve)"
}

MODE="${1:-}"
case "$MODE" in
    --auto|--system|--xscreensaver|--user|--uninstall|"") ;;
    -h|--help) usage; exit 0 ;;
    *) echo "opzione sconosciuta: $MODE" >&2; usage >&2; exit 1 ;;
esac

if [ "$(id -u)" -eq 0 ]; then
    echo "errore: esegui senza sudo; la password viene chiesta quando serve." >&2
    exit 1
fi

# SYS_DIR, SUDO e XSCREENSAVER_CONFIG si possono ridefinire (utile per le prove).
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

# ---------------------------------------------------------------- rilevamento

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

# ------------------------------------------------------- configurazione xss

# Aggiunge o aggiorna la voce di letterglitch nella sezione programs: di
# ~/.xscreensaver. Se la voce esiste, aggiorna solo il percorso del binario:
# le eventuali opzioni aggiunte a mano restano.
xscreensaver_add() {
    bin="$1"
    cfg="$XS_CONFIG"

    if [ ! -f "$cfg" ]; then
        printf '# XScreenSaver Preferences File\n# Creato da letterglitch\nprograms: \\\n  %s \\n\\\n\n' "$bin" > "$cfg"
        echo "Creato $cfg con la voce letterglitch."
        echo "Nota: il file contiene solo letterglitch; usa xscreensaver-settings"
        echo "      per aggiungere anche gli altri salvaschermo."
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

# Rimuove la voce di letterglitch da ~/.xscreensaver.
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
            # Se la ultima riga superstite termina con un backslash, chiude
            # il resource con una riga vuota per non inglobare le righe dopo.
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

# Il pulsante "Documentazione" di xscreensaver-settings usa la risorsa X
# manualCommand.  Su molti sistemi il default xdg-open apre il browser su
# "man:..." e mostra un errore: se l'utente non ha già una preferenza,
# impostiamo un terminale in ~/.Xresources e la carichiamo subito con xrdb.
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
        echo "avviso: nessun terminale trovato per il pulsante Documentazione." >&2
        return 0
    fi

    {
        [ -s "$xres" ] && echo
        echo "! Apre le pagine man di xscreensaver in un terminale (pulsante Documentazione)."
        printf '*manualCommand: %s\n' "$cmd"
    } >> "$xres"

    if command -v xrdb >/dev/null 2>&1 && [ -n "${DISPLAY:-}" ]; then
        xrdb -merge "$xres" 2>/dev/null || true
    fi
}

# Installa l'XML che xscreensaver-settings usa per mostrare i parametri.
# Il percorso e' compilato dentro xscreensaver-settings, quindi serve sudo.
xscreensaver_install_xml() {
    xml="$(pwd)/letterglitch.xml"
    [ -f "$xml" ] || return 1

    echo "Installo $XS_XML..."
    if $SUDO install -d "$XS_HACK_DIR" &&
       $SUDO install -m 644 "$xml" "$XS_XML"; then
        return 0
    fi

    echo "avviso: impossibile installare $XS_XML." >&2
    echo "        Il salvaschermo funziona, ma i parametri non compariranno" >&2
    echo "        in xscreensaver-settings." >&2
    return 1
}

# ---------------------------------------------------------------- rimozione

if [ "$MODE" = "--uninstall" ]; then
    rm -f "$USER_BIN" "$DESKTOP" "$USER_MAN"
    xscreensaver_remove
    if [ -e "$SYS_BIN" ]; then
        $SUDO rm -f "$SYS_BIN"
    fi
    if [ -e "$XS_XML" ]; then
        $SUDO rm -f "$XS_XML" || {
            echo "avviso: impossibile rimuovere $XS_XML." >&2
        }
    fi
    if [ -e "$SYS_MAN" ]; then
        $SUDO rm -f "$SYS_MAN" || {
            echo "avviso: impossibile rimuovere $SYS_MAN." >&2
        }
    fi
    echo "Rimosso."
    exit 0
fi

# --------------------------------------------------------------- dipendenze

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
    echo "errore: mancano:$missing" >&2
    echo "  Debian/Ubuntu: sudo apt install build-essential pkg-config libcairo2-dev libx11-dev libxext-dev" >&2
    echo "  Arch:          sudo pacman -S base-devel cairo libx11 libxext" >&2
    echo "  Fedora:        sudo dnf install gcc make pkgconf cairo-devel libX11-devel libXext-devel" >&2
    exit 1
fi

make letterglitch

# --------------------------------------------------------------- selezione

want_xfce=0
want_xs=0

if [ -z "$MODE" ] || [ "$MODE" = "--auto" ]; then
    if xfce4_screensaver_present; then want_xfce=1; fi
    if xscreensaver_present; then want_xs=1; fi

    if [ "$want_xfce" -eq 1 ] || [ "$want_xs" -eq 1 ]; then
        echo "Salvaschermo rilevati:"
        if [ "$want_xfce" -eq 1 ]; then echo "  - xfce4-screensaver"; fi
        if [ "$want_xs" -eq 1 ]; then echo "  - xscreensaver"; fi
        echo
    else
        printf 'Nessun salvaschermo supportato rilevato.\n'
        printf 'Come vuoi installarlo?\n'
        printf '  1) xscreensaver      -> %s\n' "$USER_BIN"
        printf '  2) xfce4-screensaver -> %s (richiede sudo)\n' "$SYS_BIN"
        printf '  3) solo utente       -> %s\n\n' "$USER_BIN"
        choice=""
        read -r -p "Scelta [1/2/3] (invio = 3): " choice || true
        case "${choice:-3}" in
            1) want_xs=1 ;;
            2) want_xfce=1 ;;
            3) ;;
            *) echo "Scelta non valida." >&2; exit 1 ;;
        esac
    fi
elif [ "$MODE" = "--system" ]; then
    want_xfce=1
elif [ "$MODE" = "--xscreensaver" ]; then
    want_xs=1
fi

# --------------------------------------------------------------- installa

install -d "$HOME/.local/bin"
install -m 755 letterglitch "$USER_BIN"

# La pagina man alimenta il pulsante "Documentazione" di xscreensaver-settings.
if [ -f letterglitch.6 ]; then
    install -d "$HOME/.local/share/man/man6"
    gzip -c letterglitch.6 > "$USER_MAN"
    chmod 644 "$USER_MAN"
fi

# Registra subito xscreensaver: non dipende da sudo e funziona anche se
# l'installazione di sistema per xfce4-screensaver non riesce.
xs_settings_ok=0
if [ "$want_xs" -eq 1 ]; then
    xscreensaver_add "$USER_BIN"
    xscreensaver_add_manual_command
    if xscreensaver_install_xml; then xs_settings_ok=1; fi
fi

xfce_ok=0
if [ "$want_xfce" -eq 1 ]; then
    echo "Installo $SYS_BIN..."
    if $SUDO install -d "$SYS_DIR" &&
       $SUDO install -m 755 letterglitch "$SYS_BIN"; then
        make install-desktop DESKTOP_BIN="$SYS_BIN"
        xfce_ok=1
    else
        echo "avviso: installazione per xfce4-screensaver non riuscita." >&2
        echo "        Il binario utente resta disponibile in $USER_BIN." >&2
    fi

    if [ "$xfce_ok" -eq 1 ] && [ -f letterglitch.6 ]; then
        man_tmp=$(mktemp)
        gzip -c letterglitch.6 > "$man_tmp"
        if ! { $SUDO install -d "$(dirname "$SYS_MAN")" &&
               $SUDO install -m 644 "$man_tmp" "$SYS_MAN"; }; then
            echo "avviso: impossibile installare $SYS_MAN." >&2
        fi
        rm -f "$man_tmp"
    fi
fi

echo
echo "Installato in $USER_BIN"
if [ "$xfce_ok" -eq 1 ]; then
    echo "xfce4-screensaver: $SYS_BIN + voce nel menu dei salvaschermo."
fi
if [ "$want_xs" -eq 1 ]; then
    echo "xscreensaver: voce aggiunta a $XS_CONFIG ($USER_BIN)."
    if [ "$xs_settings_ok" -eq 1 ]; then
        echo "  parametri (glow, velocita, colori, font...) disponibili in"
        echo "  xscreensaver-settings -> Settings."
    else
        echo "  nota: per i parametri in xscreensaver-settings serve copiare"
        echo "  letterglitch.xml in $XS_HACK_DIR (sudo)."
    fi
fi

if [ "$xfce_ok" -eq 1 ]; then
    echo
    echo "Riavvia la sessione (o il daemon xfce4-screensaver), poi:"
    echo "Impostazioni -> Screensaver -> 'Glitch di lettere'."
fi
if [ "$want_xs" -eq 1 ]; then
    echo "xscreensaver rilegge la configurazione da solo; se serve:"
    echo "  xscreensaver-command -restart"
    echo "Poi scegli 'letterglitch' in xscreensaver-settings."
fi
if [ "$want_xfce" -eq 0 ] && [ "$want_xs" -eq 0 ]; then
    echo "Prova: $USER_BIN -preview"
fi
