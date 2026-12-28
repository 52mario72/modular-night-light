Name:           luzroja
Version:        0.2.0
Release:        1%{?dist}
Summary:        Multi-phase Night Light scheduler for KDE Plasma
License:        GPL-2.0-or-later
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  cmake-rpm-macros
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  cmake(Qt6Core) >= 6.8
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(KF6Config) >= 6.0
BuildRequires:  cmake(KF6StatusNotifierItem)
BuildRequires:  /usr/bin/dbus-run-session
BuildRequires:  /usr/bin/kwriteconfig6
BuildRequires:  desktop-file-utils
BuildRequires:  appstream
BuildRequires:  kf6-kirigami
BuildRequires:  kf6-qqc2-desktop-style
Requires:       kf6-kirigami
Requires:       kf6-qqc2-desktop-style
Requires:       knighttime >= 6.8
Requires:       kwin >= 6.8
Recommends:     plasma-systemsettings >= 6.8

%description
LuzRoja schedules multiple Night Light temperatures on KDE Plasma Wayland.
It provides a timeline editor, live color previews and an optional tray
icon, with sunset and sunrise times from KDE. The interface follows the
system language (English and Spanish are included). The package also adds
a Modular Night Light entry to System Settings.

%prep
%autosetup

%build
%cmake -DBUILD_TESTING=ON
%cmake_build

%install
%cmake_install

%check
%ctest
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.luzroja.LuzRoja.desktop
desktop-file-validate %{buildroot}%{_datadir}/plasma/systemsettings/externalmodules/kcm_modularnightlight.desktop
appstreamcli validate --no-net %{buildroot}%{_datadir}/metainfo/io.github.luzroja.LuzRoja.metainfo.xml

%files
%license LICENSE
%doc README.md
%{_bindir}/luzroja
%{_datadir}/applications/io.github.luzroja.LuzRoja.desktop
%{_datadir}/plasma/systemsettings/externalmodules/kcm_modularnightlight.desktop
%{_datadir}/metainfo/io.github.luzroja.LuzRoja.metainfo.xml

%changelog
* Mon Dec 28 2026 LuzRoja contributors - 0.2.0-1
- Update to 0.2.0 with system-language support, Spanish translation and
  expanded distribution packaging.
