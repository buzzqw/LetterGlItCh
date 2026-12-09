CC      ?= cc
CFLAGS  ?= -O3 -Wall -Wextra -std=gnu17
PKGS     = cairo x11 xext
PKG_CFLAGS := $(shell pkg-config --cflags $(PKGS))
PKG_LIBS   := $(shell pkg-config --libs $(PKGS))

PREFIX      ?= $(HOME)/.local
BIN          = $(PREFIX)/bin/letterglitch
DESKTOP_DIR  = $(HOME)/.local/share/applications/screensavers
DESKTOP_BIN ?= $(BIN)
DESTDIR     ?=

all: letterglitch

letterglitch: letterglitch.c
	$(CC) $(CFLAGS) $(PKG_CFLAGS) -o $@ $< $(PKG_LIBS) -lm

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
	rm -rf build

distclean: clean
	rm -rf dist

.PHONY: all install install-user install-desktop uninstall run deb rpm packages clean distclean
