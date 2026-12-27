Name:           abstract
Version:        0.5.0
Release:        20%{?dist}
Summary:        Abstract theme for KDE Plasma 6 (experimental)
License:        GPL-3.0-or-later
Source0:        Abstract-%{version}.tar.gz
BuildRequires:  gcc-c++
BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  extra-cmake-modules
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickWidgets)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6DBus)
BuildRequires:  cmake(Qt6Qml)
BuildRequires:  qt6-qtdeclarative
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6WindowSystem)
BuildRequires:  cmake(KDecoration3)
BuildRequires:  python3
BuildRequires:  plasma-breeze-qt6
Requires:       plasma-breeze-qt6
Requires:       plasma-workspace
Requires:       python3
# Merge the old split packages into this package in the upgrade transaction.
# The last split release was 0.2.1; keep the cutoff fixed in future releases.
Obsoletes:      abstract-style < 0.2.2
Obsoletes:      abstract-decoration < 0.2.2
Obsoletes:      abstract-theme < 0.2.2
Provides:       abstract-style = %{version}-%{release}
Provides:       abstract-style%{?_isa} = %{version}-%{release}
Provides:       abstract-decoration = %{version}-%{release}
Provides:       abstract-decoration%{?_isa} = %{version}-%{release}
Provides:       abstract-theme = %{version}-%{release}

%description
An original Pure Neutral visual theme for Plasma 6, including the Qt widget
style, window decoration, Light and Dark color schemes, Plasma styles and Global Themes,
native settings application and comparison gallery. All components are
installed and upgraded together.

%prep
%autosetup -n Abstract-%{version}

%build
%cmake -G Ninja -DABSTRACT_BUILD_STYLE=ON -DABSTRACT_BUILD_DECORATION=ON -DBUILD_TESTING=ON -DABSTRACT_AUTOSTART_DIR:PATH=%{_sysconfdir}/xdg/autostart
%cmake_build

%install
%cmake_install
# Fail during installation rather than the final RPM file collection.
test -f "%{buildroot}%{_sysconfdir}/xdg/autostart/abstract-profile-sync.desktop"

%check
python3 tests/validate-assets.py
python3 tests/test-transparency.py
%ctest

%files
%license LICENSE
%doc README.md
%{_datadir}/doc/Abstract

%{_libdir}/qt6/plugins/styles/libabstractstyle.so
%{_libdir}/qt6/plugins/kstyle_config/abstractstyleconfig.so
%{_datadir}/kstyle/themes/abstract.themerc
%{_bindir}/abstract-gallery
%{_bindir}/abstract-settings
%{_bindir}/abstract-profile-sync
%{_sysconfdir}/xdg/autostart/abstract-profile-sync.desktop
%{_libexecdir}/abstract-transparency
%{_datadir}/applications/abstract-settings.desktop

%{_libdir}/qt6/plugins/org.kde.kdecoration3/org.kde.abstract.so

%{_datadir}/color-schemes/AbstractLight.colors
%{_datadir}/color-schemes/AbstractDark.colors
%{_datadir}/plasma/desktoptheme/Abstract-Light/
%{_datadir}/plasma/desktoptheme/Abstract-Dark/

%{_datadir}/plasma/desktoptheme/Abstract-Light-Custom/
%{_datadir}/plasma/desktoptheme/Abstract-Dark-Custom/
%{_datadir}/plasma/look-and-feel/org.abstract.light/
%{_datadir}/plasma/look-and-feel/org.abstract.dark/

%changelog
* Sat Dec 26 2026 Abstract contributors - 0.5.0-20
- Recognize compatible Abstract color variants and derive colors from their KDE color schemes.
- Keep existing Dark and Light opacity profiles and protected custom backgrounds.

* Fri Dec 25 2026 Abstract contributors - 0.5.0-19
- Default both profiles to 45% opacity, with 25% Plasma panels and 65% KWin blur strength
- Update pristine Plasma assets and preserve saved profile values

* Sun Dec 20 2026 Abstract contributors - 0.5.0-18
- Recognize the shared native System Settings CustomTitle header

* Sun Dec 20 2026 Abstract contributors - 0.5.0-17
- Cover adjacent table toolbars, mixed native page titles and shared checkable/slider fills

* Sun Dec 20 2026 Abstract contributors - 0.5.0-16
- Cover shared text inputs and checked tool buttons; remove opaque toolbar fallback and handle native page titles

* Sun Dec 20 2026 Abstract contributors - 0.5.0-15
- Extend native Union control fills to System Settings and table action fields

* Sun Dec 20 2026 Abstract contributors - 0.5.0-14
- Derive native Union background-only glass rules from saved profiles; retain card outlines and cover headers, drawers and scrollbars

* Sun Dec 20 2026 Abstract contributors - 0.5.0-13
- Select Union explicitly before QML registration instead of relying on a late environment change

* Sun Dec 20 2026 Abstract contributors - 0.5.0-12
- Replace numeric spin boxes with direct-entry fields and support 0–100 percent Kirigami opacity

* Sun Dec 20 2026 Abstract contributors - 0.5.0-11
- Add profile-specific page-wide enable and opacity overrides, robust text entry and independent titlebar flags

* Sun Dec 20 2026 Abstract contributors - 0.5.0-10
- Integrate verified mixed Qt Quick/widget surface rules with persistent Kirigami profiles

* Sun Dec 20 2026 Abstract contributors - 0.5.0-9
- Extend shared KCM rules to stacked fills, view wrappers, generic forms and native tab frames

* Sun Dec 20 2026 Abstract contributors - 0.5.0-8
- Handle shared KCM framework view fills and inline view headers in mode 7

* Sun Dec 20 2026 Abstract contributors - 0.5.0-7
- Add isolated native QWidget KCM glass diagnostic in System Settings

* Sun Dec 20 2026 Abstract contributors - 0.5.0-6
- Add opt-in Union table chrome and embedded System Settings alpha diagnostic

* Sun Dec 20 2026 Abstract contributors - 0.5.0-5
- Adjust verified Discover banner color and discover late-loaded ksysguard table controls

* Sun Dec 20 2026 Abstract contributors - 0.5.0-4
- Add opt-in ksysguard table background and detail-page banner diagnostics

* Sun Dec 20 2026 Abstract contributors - 0.5.0-3
- Add opt-in hybrid diagnostic to clear verified opaque page backgrounds behind Union

* Sun Dec 20 2026 Abstract contributors - 0.5.0-2
- Add opt-in standalone Union alpha/blur diagnostic without native QuickGlass backing

* Sun Dec 20 2026 Abstract contributors - 0.5.0-1
- Independent Dark and Light client opacity profiles and KWin blur strength
- Extend Kirigami background recognition and refresh managed Plasma styles

* Sun Dec 20 2026 Abstract contributors - 0.4.2-1
- Add opt-in regional Qt Quick glass for Discover and Plasma System Monitor
- Blend Plasma applet control backgrounds with their frosted popup backing

* Sun Dec 20 2026 Abstract contributors - 0.4.1-1
- Provide native Light and Dark Global Themes with configurable Plasma-style fallbacks
- Paint and blur Dolphin's actual masked one-pixel dock separators

* Sun Dec 20 2026 Abstract contributors - 0.4.0-1
- Generalize client glass to supported Qt Widgets chrome with a Konsole override and preserved native profile blur

* Sat Dec 19 2026 Abstract contributors - 0.3.7-1
- Add independently configurable search, filter and selection mode glass and adaptive controls

* Sat Dec 19 2026 Abstract contributors - 0.3.6-1
- Blend Dolphin detail-view alternating rows and column header with file glass

* Sat Dec 19 2026 Abstract contributors - 0.3.5-1
- Flatten scrollbar tracks across Qt applications and blend thumbs and Dolphin gutters with glass

* Sat Dec 19 2026 Abstract contributors - 0.3.4-1
- Synchronize Konsole menu palette with its main toolbar and repaint on activation

* Sat Dec 19 2026 Abstract contributors - 0.3.3-1
- Eliminate Dolphin document-mode tab margins and blend dock and titlebar controls with glass

* Sat Dec 19 2026 Abstract contributors - 0.3.2-1
- Remove Dolphin tab-to-file-view seam and soften the sidebar divider

* Sat Dec 19 2026 Abstract contributors - 0.3.1-1
- Blend Dolphin toolbar buttons and unify pane and selected-tab colors

* Sat Dec 19 2026 Abstract contributors - 0.3.0-1
- Add opt-in regional Dolphin transparency and blur with a native settings tab

* Sat Dec 19 2026 Abstract contributors - 0.2.2-1
- Merge all components into one RPM and obsolete legacy split packages

* Sat Dec 19 2026 Abstract contributors - 0.2.1-1
- Integrate Abstract settings with the native Plasma Application Style dialog

* Sat Dec 19 2026 Abstract contributors - 0.2.0-1
- Add native settings for Plasma surfaces and optional titlebar transparency

* Sat Dec 19 2026 Abstract contributors - 0.1.6-1
- Paint Qt menu bars using their real top-level window activation state

* Sat Dec 19 2026 Abstract contributors - 0.1.5-1
- Preserve explicit inactive headers when Plasma applies Abstract color schemes

* Sat Dec 19 2026 Abstract contributors - 0.1.4-1
- Build and verify all binary RPMs in separate release-only Fedora roots

* Sat Dec 19 2026 Abstract contributors - 0.1.3-1
- Enforce matching active/inactive headers for Qt Quick and mute inactive foreground roles

* Sat Dec 19 2026 Abstract contributors - 0.1.2-1
- Connected tabs, single-surface editable controls and brighter inactive Dark palette

* Sat Dec 19 2026 Abstract contributors - 0.1.1-1
- Unified opaque headers, subtle buttons and exact inactive palettes

* Sat Dec 19 2026 Abstract contributors - 0.1.0-1
- Initial experimental source release
