CC      ?= cc
CFLAGS  ?= -O3 -Wall -Wextra -std=gnu17
PKGS     = cairo x11 xext
PKG_CFLAGS := $(shell pkg-config --cflags $(PKGS))
PKG_LIBS   := $(shell pkg-config --libs $(PKGS))

# Wayland is optional: if the client library and wayland-scanner are present,
# build the native Wayland backend as well.
WAYLAND_AVAILABLE := $(shell command -v wayland-scanner >/dev/null 2>&1 && \
                             pkg-config --exists wayland-client && echo 1)
ifeq ($(WAYLAND_AVAILABLE),1)
WL_CFLAGS := -DHAVE_WAYLAND -Iprotocols \
             $(shell pkg-config --cflags wayland-client)
WL_LIBS   := $(shell pkg-config --libs wayland-client)
WL_GEN    := protocols/xdg-shell-client-protocol.h \
             protocols/xdg-shell-protocol.c \
             protocols/wlr-layer-shell-unstable-v1-client-protocol.h \
             protocols/wlr-layer-shell-unstable-v1-protocol.c
WL_SRCS   := protocols/xdg-shell-protocol.c \
             protocols/wlr-layer-shell-unstable-v1-protocol.c
else
WL_CFLAGS :=
WL_LIBS   :=
WL_GEN    :=
WL_SRCS   :=
endif

PREFIX      ?= $(HOME)/.local
BIN          = $(PREFIX)/bin/letterglitch
DESKTOP_DIR  = $(HOME)/.local/share/applications/screensavers
DESKTOP_BIN ?= $(BIN)
DESTDIR     ?=

all: letterglitch

protocols/xdg-shell-client-protocol.h: protocols/xdg-shell.xml
	wayland-scanner client-header $< $@

protocols/xdg-shell-protocol.c: protocols/xdg-shell.xml
	wayland-scanner private-code $< $@

protocols/wlr-layer-shell-unstable-v1-client-protocol.h: protocols/wlr-layer-shell-unstable-v1.xml
	wayland-scanner client-header $< $@

protocols/wlr-layer-shell-unstable-v1-protocol.c: protocols/wlr-layer-shell-unstable-v1.xml
	wayland-scanner private-code $< $@

letterglitch: letterglitch.c $(WL_GEN)
	$(CC) $(CFLAGS) $(PKG_CFLAGS) $(WL_CFLAGS) -o $@ letterglitch.c \
		$(WL_SRCS) $(PKG_LIBS) $(WL_LIBS) -lm

# Installazione solo utente (utile per xscreensaver o avvio manuale).
install-user: letterglitch
	install -d "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 letterglitch "$(DESTDIR)$(BIN)"

# Voce nel menu dei salvaschermo di xfce4-screensaver.
# DESKTOP_BIN deve puntare a un binario in una directory riconosciuta da
# xfce4-screensaver (es. /usr/lib/xscreensaver/letterglitch).
# Se la voce esiste gia' si aggiorna solo il percorso: le opzioni restano.
DESKTOP_FILE = $(DESTDIR)$(DESKTOP_DIR)/letterglitch.desktop

install-desktop:
	install -d "$(DESTDIR)$(DESKTOP_DIR)"
	if [ -f "$(DESKTOP_FILE)" ]; then \
		sed -i -E "s#^((Try)?Exec=)[^ ]*letterglitch#\1$(DESKTOP_BIN)#" "$(DESKTOP_FILE)"; \
	else \
		sed "s|@BIN@|$(DESKTOP_BIN)|g" letterglitch.desktop.in > "$(DESKTOP_FILE)"; \
	fi

install: install-user install-desktop

uninstall:
	./install.sh --uninstall

run:
	./make-run.sh

deb:
	./packaging/build-deb.sh

rpm:
	./packaging/build-rpm.sh

packages:
	./packaging/build-all.sh

clean:
	rm -f letterglitch
	rm -f protocols/*-client-protocol.h protocols/*-protocol.c
	rm -rf build

distclean: clean
	rm -rf dist

.PHONY: all install install-user install-desktop uninstall run deb rpm packages clean distclean
