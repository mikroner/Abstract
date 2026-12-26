# Abstract distribution

## Full installation from source

This uses the same Abstract native sources and settings as the matching RPM.
Linux Plasma 6, Qt >= 6.8, KF6, KDecoration3, the Qt6 Breeze style,
C++20, CMake >= 3.24, Ninja and Python >= 3.11 are required. The CMake
checks are authoritative; minimum versions alone do not guarantee runtime
compatibility on a particular distribution. Plasma Union must be available
for the Union rendering path; availability varies with the distro and Desktop
version. Compile against the libraries from your own desktop distribution.
No replacement KDE libraries or third-party repositories are installed.

Run the script as a normal user with administrator access available for the
final system install. Do not run `sudo ./install.sh`. On an immutable /usr
system (e.g. image-based Fedora editions), use the distro's supported
deployment method instead; this source installation targets writable systems.

```sh
./install.sh --deps
./install.sh --check
./install.sh --build-only --jobs 4
./install.sh
```

The optional `--install-deps` flag invokes the distro package manager with its
usual confirmation (no forced upgrades, external repository changes or ignored
dependencies). Fedora, Arch and recent Debian/Ubuntu families have dependency
recipes; for openSUSE or other distros, install the equivalent packages manually.
Some older or variant distributions do not provide the required Plasma 6/Qt6
versions or development packages. Resolve dependency failures before installing.
No automatic distro upgrades are attempted.

The script locates the actual system Qt6 plugin directory, checks for Breeze,
configures the existing CMake project under build-source, builds as the ordinary
user, runs the asset, profile, source-distribution and native CTest tests, and
installs into a temporary DESTDIR staging area. Only after the explicit final
confirmation is sudo invoked to install the validated files. System files are
installed under /usr and the profile autostart entry under /etc/xdg/autostart.
It deliberately does not activate Abstract, restart KWin or modify another
theme. Run Abstract Settings after selecting the appropriate theme in KDE.

### Upgrades and removal

Do not mix full RPM, other distro-managed or source installations in the
same system. If moving from a native RPM, change to Breeze, uninstall the
existing package using the distro package manager, then run the source installer.
Return to the RPM by first uninstalling the source edition. Profile files under
the user's home directory remain untouched. Existing per-user custom styles
are retained; the regular Abstract profile sync handles its own variants.

Re-run `./install.sh` from the updated source archive to upgrade. File digests are
recorded in /var/lib/abstract-source/install-manifest.json. The installer refuses
to overwrite unrelated or independently modified existing files and rolls back
managed file changes if a normal installation error occurs. Uninstall only removes
unchanged files recorded by this installer. Files changed since installation
are reported and preserved. Do not run two installers simultaneously.

Before uninstalling, select a working alternative style, decoration and Global
Theme, and close affected applications. Keep the source archive, which includes
`uninstall.sh`. Run `./uninstall.sh` and log out and back in. It does not remove
build dependencies or data from home directories, and does not uninstall RPMs.

## KDE Store

Run `./build-store.sh` to generate individually uploadable data files and a ZIP
convenience bundle in Dists/KDE-Store/. Extract the convenience ZIP, then use
the individual files, not the ZIP itself, as category-specific downloads.

| KDE Store category | Payloads |
| --- | --- |
| Color Schemes | AbstractDarkAssets.colors, AbstractLightAssets.colors |
| Plasma Styles | Abstract-Dark-Assets.tar.gz, Abstract-Light-Assets.tar.gz |
| Global Themes | org.abstract.dark.assets.tar.gz, org.abstract.light.assets.tar.gz |

The Assets edition has distinct IDs, names and global theme defaults. It never
selects Abstract's missing application style, custom profile style or KWin
decoration. It includes static palettes and frosted Plasma SVG graphics. The
full source/RPM edition remains the only way to get configurable regional
transparency, custom widget and decoration plugins and Abstract Settings.
There are no scripts, symlinks or native binaries in the Store payloads.

Install the matching Assets color scheme and Plasma Style first, then the
matching Assets Global Theme. The Global Theme embeds its palette and refers
to the separately installed Assets style. It does not include layout, icon,
wallpaper, splash or login changes. The separate IDs protect full Abstract
from being shadowed by user-installed Store files. The archive includes preview
images and a description, license and per-category upload notes. Store listing
IDs and automatic dependency references are intentionally not generated before
actual publication. Review and test uploads in a Plasma 6 session before publishing.
No assets are published automatically.

Official packaging documentation:
- https://develop.kde.org/docs/plasma/
- https://develop.kde.org/docs/plasma/theme/quickstart/
- https://develop.kde.org/docs/plasma/theme/theme-porting-to-plasma6/
- https://api.kde.org/ecm/kde-module/KDEInstallDirs6.html
