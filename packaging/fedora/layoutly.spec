%{!?pkg_version:%global pkg_version 0.2.0}
%global debug_package %{nil}

Name:           layoutly
Version:        %{pkg_version}
Release:        1%{?dist}
Summary:        Keyboard layout correction for Linux desktops
License:        MIT
URL:            https://github.com/antona7399/layoutly
Source0:        layoutly-%{version}.tar.gz
Source1:        build-linux-tree.sh
BuildRequires:  cmake
BuildRequires:  gcc
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  pkgconf-pkg-config
BuildRequires:  fcitx5-devel
BuildRequires:  libxkbcommon-devel
BuildRequires:  gtk4-devel
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtwayland-devel
Requires:       fcitx5
Requires:       gtk4
Requires:       hunspell
Requires:       ibus
Requires:       python3-gobject
Requires:       qqc2-desktop-style
Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtwayland
Requires:       libxkbcommon

%description
AutoEdit detects text typed with the wrong keyboard layout and provides
desktop integrations for GNOME, KDE Plasma, and Hyprland.

%prep
%autosetup -n layoutly-%{version}

%build
bash %{SOURCE1} "$PWD" "%{_builddir}/layoutly-stage" "%{_libdir}"

%install
mkdir -p "%{buildroot}"
cp -a "%{_builddir}/layoutly-stage/." "%{buildroot}/"
find "%{buildroot}/usr" -type f \
    ! -path "%{buildroot}/usr/share/licenses/layoutly/LICENSE" \
    ! -path "%{buildroot}/usr/share/doc/layoutly/README.md" \
    | sed "s#%{buildroot}##" > "%{_builddir}/layoutly.files"

%files -f %{_builddir}/layoutly.files
%license /usr/share/licenses/layoutly/LICENSE
%doc /usr/share/doc/layoutly/README.md

%changelog
* Tue Dec 01 2026 AutoEdit contributors - 0.2.0-1
- Package AutoEdit for Fedora
