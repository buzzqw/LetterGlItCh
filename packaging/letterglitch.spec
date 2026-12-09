%global debug_package %{nil}

Name:           letterglitch
Version:        1.3.2
Release:        1
Summary:        Neon letter-glitch screensaver for X11
License:        MIT
URL:            https://github.com/buzzqw/LetterGlItCh
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig
BuildRequires:  cairo-devel
BuildRequires:  libX11-devel
BuildRequires:  libXext-devel

Requires:       cairo
Requires:       libX11
Requires:       libXext

%description
LetterGlItCh is a bright neon letter-glitch screensaver for X11, inspired
by the LetterGlitch effect of tpoe.dev. It works with xscreensaver and
xfce4-screensaver and can be configured from xscreensaver-settings.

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
* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.2-1
- Translate README, installer messages, settings labels and CLI help to English.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.1-1
- Add the letterglitch(6) man page so the Documentation button works.
- Configure a working manualCommand in the self-extracting installer.

* Wed Dec 09 2026 buzzqw <azanzani@gmail.com> - 1.3.0-1
- Initial packaged release.
