# Abstract — KDE Plasma 6 theme

Abstract is an independent, neutral theme for KDE Plasma 6 with configurable
translucency, blur and separate Dark and Light appearance profiles. It brings
together a native Qt 6 application style, KWin window decoration, Plasma style,
color schemes and a dedicated settings editor.

**Development preview · version 0.5.0, packaging release 20**

## Screenshots

### Global Themes
![Abstract Settings](docs/screenshots/global_themes.png)

### Abstract Plasma Dark Theme
![Abstract Settings](docs/screenshots/plasma_dark_theme.png)

### Abstract Plasma Dark Theme Start Menu (kickoff)
![Abstract Settings](docs/screenshots/kickoff.png)

### Discover
![Discover](docs/screenshots/discover.png)

### System Monitor
![System Monitor](docs/screenshots/system_monitor.png)

### System Settings
![System Settings](docs/screenshots/settings.png)

### System Settings Abstract Application Style
![System Settings](docs/screenshots/settings_application_style.png)

### Konsole
![Abstract Settings](docs/screenshots/konsole.png)


### Abstract Settings
![Abstract Settings](docs/screenshots/configure_abstract.png)

*Live desktop screenshots.*

## Features

- Independent Dark and Light profiles, selectable through Plasma's native Global
  Themes and day/night appearance controls.
- Configurable opacity and blur for Plasma panels, Kickoff/shared popups and
  window decorations.
- Regional transparency for Dolphin, supported Qt Widgets applications and
  selected Kirigami applications (including Discover, System Monitor and System
  Settings).
- Direct numeric opacity entry, page-wide enable/disable and bulk opacity
  overrides in Abstract Settings.
- Adaptive control backgrounds, classic tabs and consistent active/inactive
  window colors.
- Component-selectable installation: Abstract does not automatically change your
  desktop layout, wallpaper, icons, login screen or splash screen.

## Compatibility and status

| Environment | Status |
| --- | --- |
| Fedora 44 / 45, x86_64, Plasma 6 | Primary RPM build targets |
| Fedora 45, Plasma 6.8.1 / Qt 6.11.2, Wayland | Earlier builds visually tested during development |
| Other Plasma 6 distributions | Source installation available; not all versions tested |
| Plasma 5, Qt 5, non-Linux desktops | Not supported |
| GTK, Chromium/Chrome custom rendering | Outside the current scope |

Release 20 adds compatible custom color schemes without a native code change
for each new palette. Defaults and installed neutral assets are unchanged.
Native compilation and compositor testing of this exact revision still require
verification. The complete native edition requires compatible Qt 6 (CMake
minimum 6.8), KDE Frameworks 6, KDecoration3, the Qt 6 Breeze style and a
compatible Plasma desktop. Plasma Union must be available for the Union-based
Kirigami rendering path. Compiled plugins must match the installed Qt/KDE ABI;
do not install a Fedora 45 RPM on Fedora 44 or another distribution.

### Known limitations

- Device Actions in System Settings may retain an opaque title header.
- Certain custom QML surfaces, dropdown popups, preview widgets and
  application-defined graphics can remain opaque. Foregrounds, previews and
  interactive controls are deliberately protected.
- Regional client transparency is opt-in. Blur requires compositing support and
  the KWin Blur effect; solid/non-composited Plasma variants remain opaque.
- Graphical coverage varies with the installed KDE, Qt and Plasma Union versions.
  Light-profile and other distribution testing is especially welcome.
- Konsole controls its terminal canvas opacity and main-window blur through its
  own profile; Abstract controls only supported chrome and popups.

## Installation

### Fedora (recommended)

Open the repository's **Releases** tab and download the single RPM matching
your Fedora release, when available. For example, from the download directory:

```bash
sudo dnf install ./abstract-0.5.0-20.fc45.x86_64.rpm
```

For Fedora 44 use `abstract-0.5.0-20.fc44.x86_64.rpm` instead. DNF can upgrade an
existing Abstract RPM; do not uninstall it first. Previous split Abstract packages
are replaced automatically by the monolithic RPM.

If binaries are not yet published, build them with the instructions below.

### Other compatible Plasma 6 distributions

Download and extract the source archive, or clone this repository. Open a terminal
in the source directory. Compile as your ordinary user, not as root:

```bash
./install.sh --deps            # Print dependency guidance
./install.sh --install-deps    # Optional: install dependencies with confirmation
./install.sh                   # Build, test and install
```

The installer stages files and requests administrator access only for system
installation. Install prerequisites manually if your distribution isn't covered
by the dependency recipes. Do not mix a source installation with the RPM edition.
See [Distribution and installation](docs/DISTRIBUTION.md) for requirements,
migration, upgrade and removal details.

### KDE Store / data-only edition

The Assets edition contains static Plasma styles, color schemes and Global Themes,
without native plugins, Abstract Settings or configurable regional transparency.
It is separately packaged and uses different theme IDs. See the
[distribution guide](docs/DISTRIBUTION.md#kde-store) for the upload and installation
procedure. Instructions do not imply that the packages have already been published
on the KDE Store.

## Activating and configuring Abstract

After installation, open **System Settings → Colors & Themes → Global Theme**
and apply **Abstract Dark** or **Abstract Light** with appearance-only changes
(no desktop layout changes). Alternatively, select the matching color scheme,
**Abstract** application style and window decoration, and the matching Plasma
style individually.

Open **Abstract Settings** from the application menu, or choose **Application
Style → Abstract → Configure Style**. Select the theme profile at the top.

Each page can enable all supported regions, accept typed opacity values and
apply a bulk value with **Override all**. Change the profile to edit the other
mode without discarding pending changes. Press **Apply** to save. Enable the
relevant transparency switches before testing glass. Restart affected applications
after changes, and log out and back in after upgrading native plugins.

The default values in both profiles are:

| Setting | Opacity / strength |
| --- | ---: |
| Plasma panel, including floating panel | 25% |
| All other configurable regions | 45% |
| KWin blur strength | 65% |

Opacity ranges from transparent (0%) to opaque (100%); some regions have higher
minimums. The default percentages do not enable otherwise opt-in regions.
Existing saved profiles are not overwritten on upgrade. **Reset selected
profile** restores values and default enable/blur switches for the selected mode.

For help with custom styles, profile migration, blur, or advanced settings,
see [Configuration](docs/CONFIGURATION.md).

## Creating or installing additional color schemes

Starting with release 0.5.0-20, compatible custom color schemes share the
existing Dark and Light transparency profiles. No native recompilation is
needed for each new color.

**Required naming convention:** the KDE color scheme ID must start with
`Abstract` and end with `Dark` or `Light`. The `.colors` filename must
match that ID exactly (before the extension), and the file's
`[General] ColorScheme` entry must use the same ID.

| Example filename | Shared transparency profile |
| --- | --- |
| `AbstractRedDark.colors` | Dark |
| `AbstractRedLight.colors` | Light |
| `AbstractBlueDark.colors` | Dark |
| `AbstractGreenLight.colors` | Light |

These are examples of compatible names, not a list of bundled schemes.
A descriptive display name can contain spaces; use only letters, digits,
hyphens or underscores in the optional variant part of the ID.

Create a new scheme from one of the original Abstract color schemes, retaining
the KDE color groups and consistent active/inactive colors. Install it under
`~/.local/share/color-schemes/`, select it in **System Settings → Colors**,
and keep the **Abstract** application style and window decoration selected.
Enable the desired profile's transparency options in Abstract Settings and
restart affected applications.

For the exact file format, an example and troubleshooting, see
[Custom color schemes](docs/CONFIGURATION.md#custom-color-schemes).
This changes the KDE application palette, not the separate Plasma SVG theme,
wallpaper or icons.

## Build from source

On Fedora, run `./install.sh --deps` for current dependency guidance. After
installing dependencies, to configure, compile and run the native tests without
installing the theme:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
QT_PLUGIN_PATH="$PWD/build/plugins" ./build/src/gallery/abstract-gallery
```

Use `-DABSTRACT_BUILD_DECORATION=OFF` to skip the experimental native decoration.
For just the data assets, `./scripts/install-assets.sh` installs them in the
current user's data directory.

### Build Fedora RPMs

Install and configure Mock (Fedora build host):

```bash
sudo dnf install mock rpm
sudo usermod -aG mock "$USER"
```

Log out and back in if newly added to the group, then:

```bash
./build-rpm.sh 44        # Fedora 44 only
./build-rpm.sh 45        # Fedora 45 only
./build-rpm.sh           # Both releases
./build-rpm.sh 45 --clean # Fedora 45 without the download cache
```

The script verifies RPMs in isolated release-only Mock roots and places the
validated binary packages in `Dists/`. Do not bypass its compatibility checks.
By default the Mock package cache retains downloaded dependencies for subsequent
builds of the same Fedora target. Each build and verification root is still clean;
only packages and repository metadata are cached. Missing or expired downloads
can still require network access. Use `--clean` to bypass the package cache for
that run; it does not delete the existing cache or disable verification.

### Create distribution files

After committing your intended source changes to Git:

```bash
./build-source.sh        # Complete tracked source archive
./build-store.sh         # Separate data-only KDE Store payloads
```

See [Release checklist](docs/RELEASING.md) to prepare and test a public release.
GitHub Actions runs offline checks and Fedora container build/install checks;
CI artifacts are development builds, not automatically published releases.

## Get involved

- Use the repository's **Issues** tab to report a bug or suggest a feature.
- [Contributing guidelines](CONTRIBUTING.md)
- [Changelog](CHANGELOG.md)
- [Design notes](docs/DESIGN.md) and [testing checklist](docs/TESTING.md)
- [Screenshot guidelines](docs/screenshots/README.md)

## License

Abstract's original source code and assets are licensed under
[GPL-3.0-or-later](LICENSE). The installed Breeze style is used as a fallback;
upstream components are separately installed and retain their own licenses.
No upstream Breeze source files are redistributed by Abstract. This is an
independent project, not an official KDE or Fedora product.
