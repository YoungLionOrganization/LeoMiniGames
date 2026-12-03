Name: leominigames
Version: VERSION_PLACEHOLDER
Release: 1%{?dist}
Summary: Modular Qt mini-game platform
License: LicenseRef-LMG-SAPEL-1.0
URL: https://github.com/YoungLionOrganization/LeoMiniGames
Source0: %{name}-%{version}.tar.gz
BuildRequires: gcc-c++, cmake, ninja-build, pkgconfig
BuildRequires: cmake(Qt6Core) >= 6.8, cmake(Qt6Quick) >= 6.8
BuildRequires: cmake(Qt6QuickControls2), cmake(Qt6Multimedia), cmake(Qt6Svg), cmake(Qt6Network)
BuildRequires: pkgconfig(libsecret-1)
Requires: qt6-qtbase, qt6-qtdeclarative, qt6-qtsvg, qt6-qtmultimedia, qt6-qtwayland, qt6-qtimageformats, dejavu-sans-fonts, libsecret
%description
Six builtin games, downloadable games and themes, and Developer Lab.
%prep
%autosetup
%build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=%{_prefix} -DCMAKE_INSTALL_LIBDIR=%{_lib} -DBUILD_TESTING=OFF
cmake --build build --parallel 2
%install
DESTDIR=%{buildroot} cmake --install build
%files
%{_bindir}/LeoMiniGames
%{_datadir}/applications/xyz.younglion.leominigames.desktop
%{_datadir}/metainfo/xyz.younglion.leominigames.metainfo.xml
%{_datadir}/icons/hicolor/512x512/apps/xyz.younglion.leominigames.png
%doc %{_datadir}/doc/leominigames
%license %{_datadir}/licenses/leominigames
