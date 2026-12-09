# Wayland protocol definitions

These XML files are vendored so the build does not require the full
`wayland-protocols` package. The `.c` and `.h` files are generated at build
time by `wayland-scanner` and are not committed.

- `xdg-shell.xml` — from
  [wayland-protocols](https://gitlab.freedesktop.org/wayland/wayland-protocols),
  stable `xdg-shell` (MIT).
- `wlr-layer-shell-unstable-v1.xml` — from
  [wlr-protocols](https://gitlab.freedesktop.org/wlroots/wlr-protocols),
  unstable `wlr-layer-shell` (MIT).
