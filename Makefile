# SPDX-License-Identifier: MIT

PREFIX	?= /usr
BINDIR	= $(PREFIX)/bin
DATADIR	= $(PREFIX)/share
APPDIR	= $(DATADIR)/oled-refresh
EXTDIR	= $(DATADIR)/gnome-shell/extensions/oledrefresh@io.oledrefresh

CC	?= gcc
CFLAGS	?= -O2 -Wall -Wextra -Wshadow -Wformat=2
CPPFLAGS ?=
LDFLAGS	?=

PKG_CFLAGS := $(shell pkg-config --cflags gtk+-3.0)
PKG_LIBS   := $(shell pkg-config --libs gtk+-3.0)

BUILDDIR = build
BIN	 = $(BUILDDIR)/oled-refresh
SRCS	 = src/main.c src/settings.c src/session.c src/ui.c
OBJS	 = $(SRCS:src/%.c=$(BUILDDIR)/%.o)

CPPFLAGS += -I src -DDATADIR=\"$(DATADIR)\"

.PHONY: all clean install uninstall

all: $(BIN)

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/%.o: src/%.c src/oled-refresh.h | $(BUILDDIR)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(PKG_CFLAGS) -c -o $@ $<

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(PKG_LIBS) $(LDFLAGS) -lm

install: $(BIN)
	install -D -m 755 $(BIN) $(DESTDIR)$(BINDIR)/oled-refresh
	install -D -m 644 data/oled-refresh.desktop \
		$(DESTDIR)$(DATADIR)/applications/io.oledrefresh.OledRefresh.desktop
	install -D -m 644 data/oled-refresh.svg \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/oled-refresh.svg
	install -D -m 644 data/oled-refresh-symbolic.svg \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/oled-refresh-symbolic.svg
	install -D -m 644 data/oled-refresh-symbolic.svg \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/status/oled-refresh-symbolic.svg
	install -D -m 644 data/oled-refresh.metainfo.xml \
		$(DESTDIR)$(DATADIR)/metainfo/io.oledrefresh.OledRefresh.metainfo.xml
	install -D -m 644 data/oled-refresh.css \
		$(DESTDIR)$(APPDIR)/oled-refresh.css
	install -D -m 644 data/gnome-shell/metadata.json \
		$(DESTDIR)$(EXTDIR)/metadata.json
	install -D -m 644 data/gnome-shell/extension.js \
		$(DESTDIR)$(EXTDIR)/extension.js

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/oled-refresh
	rm -f $(DESTDIR)$(DATADIR)/applications/io.oledrefresh.OledRefresh.desktop
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/oled-refresh.svg
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/oled-refresh-symbolic.svg
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/status/oled-refresh-symbolic.svg
	rm -f $(DESTDIR)$(DATADIR)/metainfo/io.oledrefresh.OledRefresh.metainfo.xml
	rm -rf $(DESTDIR)$(APPDIR)
	rm -rf $(DESTDIR)$(EXTDIR)

clean:
	rm -rf $(BUILDDIR)
