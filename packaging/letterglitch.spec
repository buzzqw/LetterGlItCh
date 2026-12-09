%global debug_package %{nil}

Name:           letterglitch
Version:        1.5.1
Release:        1
Summary:        Neon letter-glitch screensaver for X11 and Wayland
License:        MIT
URL:            https://github.com/buzzqw/LetterGlItCh
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig
BuildRequires:  cairo-devel
BuildRequires:  libX11-devel
BuildRequires:  libXext-devel
BuildRequires:  wayland-devel

Requires:       cairo
Requires:       libX11
Requires:       libXext
Requires:       wayland

%description
LetterGlItCh is a bright neon letter-glitch screensaver for X11 and
Wayland, inspired by the LetterGlitch effect of tpoe.dev. It works with
xscreensaver and xfce4-screensaver on X11 and has a native Wayland backend
(wlr-layer-shell or xdg-shell). The xscreensaver settings panel exposes
glow, brightness, speed, colors and more.

%prep
%setup -q

%build
make %{?_smp_mflags} CFLAGS="%{optflags} -std=gnu17 -Wall -Wextra"

%install
rm -rf %{buildroot}

install -Dm755 letterglitch %{buildroot}%{_libexecdir}/xscreensaver/letterglitch
install -d %{buildroot}%{_bindir}
ln -sf %{_libexecdir}/xscreensaver/letterglitch %{buildroot}%{_bindir}/letterglitch

install -Dm644 letterglitch.xml \
    %{buildroot}%{_datadir}/xscreensaver/config/letterglitch.xml

install -Dm644 letterglitch.6 \
    %{buildroot}%{_mandir}/man6/letterglitch.6

install -d %{buildroot}%{_datadir}/applications/screensavers
sed 's|@BIN@|%{_libexecdir}/xscreensaver/letterglitch|g' \
    letterglitch.desktop.in \
    > %{buildroot}%{_datadir}/applications/screensavers/letterglitch.desktop

%files
%{_libexecdir}/xscreensaver/letterglitch
%{_bindir}/letterglitch
%{_datadir}/xscreensaver/config/letterglitch.xml
%{_datadir}/applications/screensavers/letterglitch.desktop
%{_mandir}/man6/letterglitch.6*
%doc README.md LICENSE preview.png

%changelog
* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.5.1-1
- Faster glow: drop the full-resolution background buffer and repaint full
  frames row by row with a vectorizable blend (identical output).
- Wayland: copy only the regions changed since each transport buffer was
  last filled instead of the whole frame on every commit.
- Fix the build when the Wayland backend is not available.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.5.0-1
- Wayland multi-monitor: -all-outputs, -output NAME and -output-index N.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.4.1-1
- Wayland: copy the complete frame into each transport buffer to avoid stale
  cells when the compositor alternates between buffers.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.4.0-1
- Add a native Wayland backend: wlr-layer-shell overlay and xdg-shell fullscreen.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.2-1
- Translate README, installer messages, settings labels and CLI help to English.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.1-1
- Add the letterglitch(6) man page so the Documentation button works.
- Configure a working manualCommand in the self-extracting installer.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.0-1
- Initial packaged release.
