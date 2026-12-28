#
# spec file for package luzroja
#
# Copyright (c) 2026 LuzRoja contributors
#

Name:           luzroja
Version:        0.2.0
Release:        0
Summary:        Multi-phase Night Light scheduler for KDE Plasma
License:        GPL-2.0-or-later
Group:          System/GUI/KDE
URL:            https://github.com/52mario72/modular-night-light
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.24
BuildRequires:  gcc-c++
BuildRequires:  ninja
BuildRequires:  cmake(Qt6Core) >= 6.8
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  cmake(KF6Config) >= 6.0
BuildRequires:  cmake(KF6StatusNotifierItem)
BuildRequires:  dbus-1
BuildRequires:  kf6-kconfig
BuildRequires:  kf6-kirigami
BuildRequires:  kf6-qqc2-desktop-style

Requires:       knighttime6 >= 6.8
Requires:       kwin6 >= 6.8
Requires:       kf6-kirigami-imports
Requires:       kf6-qqc2-desktop-style
Recommends:     systemsettings6 >= 6.8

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

%files
%license LICENSE
%doc README.md
%{_bindir}/luzroja
%{_datadir}/applications/io.github.luzroja.LuzRoja.desktop
%{_datadir}/plasma/systemsettings/externalmodules/kcm_modularnightlight.desktop
%{_datadir}/metainfo/io.github.luzroja.LuzRoja.metainfo.xml

%changelog
* Mon Dec 28 2026 LuzRoja contributors - 0.2.0-0
- Update to 0.2.0 with system-language support, Spanish translation and
  expanded distribution packaging.
