Name:           linux-wifi-hotspot
Version:        5.0.0
Release:        4%{?dist}
Summary:        Feature-rich WiFi hotspot creator for Linux (GTK4 / libadwaita)

License:        BSD-2-Clause
URL:            https://github.com/Lymeeee/linux-wifi-hotspot
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  gettext
BuildRequires:  glib2-devel
BuildRequires:  pkgconfig(gtk4)
BuildRequires:  pkgconfig(libadwaita-1)
BuildRequires:  pkgconfig(libqrencode)
BuildRequires:  pkgconfig(libpng)
BuildRequires:  systemd-rpm-macros

Requires:       bash
Requires:       dnsmasq
Requires:       hostapd
Requires:       iproute
Requires:       iptables
Requires:       iw
Requires:       polkit
Requires:       procps-ng
Requires:       util-linux

%description
A feature-rich WiFi hotspot creator for Linux which provides both a GTK4 GUI
and command-line interface. It allows sharing an existing WiFi or wired
internet connection by creating a virtual access point.

%prep
%autosetup

%build
export CFLAGS="%{optflags}"
export CXXFLAGS="%{optflags}"
export LDFLAGS="%{?__global_ldflags}"
make

%check
make test

%install
make install DESTDIR=%{buildroot} PREFIX=%{_prefix}

%post
%{?systemd_post:%systemd_post create_ap.service}

%preun
%{?systemd_preun:%systemd_preun create_ap.service}

%postun
%{?systemd_postun_with_restart:%systemd_postun_with_restart create_ap.service}

%files
%license LICENSE
%doc README.md
%config(noreplace) %{_sysconfdir}/create_ap.conf
%{_bindir}/create_ap
%{_bindir}/wihotspot
%{_bindir}/wihotspot-gui
%{_unitdir}/create_ap.service
%{_datadir}/applications/wihotspot.desktop
%{_datadir}/bash-completion/completions/create_ap
%{_datadir}/doc/create_ap/README.md
%{_datadir}/icons/hicolor/48x48/apps/wihotspot.png
%{_datadir}/icons/hicolor/64x64/apps/wihotspot.png
%{_datadir}/icons/hicolor/256x256/apps/wihotspot.png
%{_datadir}/icons/hicolor/512x512/apps/wihotspot.png
%{_datadir}/icons/hicolor/scalable/apps/wihotspot.svg
%{_datadir}/locale/zh_CN/LC_MESSAGES/wihotspot.mo
%{_datadir}/pixmaps/wihotspot.png
%{_datadir}/polkit-1/actions/org.opensuse.policykit.wihotspot.policy
%{_datadir}/polkit-1/rules.d/90-org.opensuse.policykit.wihotspot.rules

%changelog
* Tue Dec 29 2026 Lymeeee <Lymeeee@users.noreply.github.com> - 5.0.0-4
- Fix desktop entry StartupWMClass to match GTK4/libadwaita app_id
  (org.gtk.wihotspot) and clean up Exec/Categories/Keywords so GNOME Shell
  displays the wihotspot app icon and localized name in the dock

* Mon Dec 14 2026 Lymeeee <Lymeeee@users.noreply.github.com> - 5.0.0-3
- Redesign GUI with libadwaita (GNOME/Nautilus style)
- Add gettext i18n and Simplified Chinese (zh_CN) translation

* Mon Dec 14 2026 Lymeeee <Lymeeee@users.noreply.github.com> - 5.0.0-2
- Fix GTK4 <layout> element placement in wifih.ui

* Mon Dec 14 2026 Lymeeee <Lymeeee@users.noreply.github.com> - 5.0.0-1
- Migrate GUI from GTK3 to GTK4
- Add RPM packaging and aarch64 CI build
