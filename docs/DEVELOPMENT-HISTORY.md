# Development history (archived notes)

This is a historical snapshot of the development README through 0.5.0-19. Earlier instructions, supported surfaces, example versions and defaults may be obsolete. See the current [README](../README.md), [configuration guide](CONFIGURATION.md) and [changelog](../CHANGELOG.md). Do not use the historical commands as current installation instructions.

## Abstract 0.5.0 (source alpha)

An original neutral KDE Plasma 6 theme with opaque window headers and frosted Plasma surfaces. It is intentionally
component-selectable: it does not change your active desktop, wallpaper, icon theme, login,
splash screen, or Breeze installation automatically. See docs/DESIGN.md for the agreed baseline.

**Status:** 0.1.0 was tested by the user on Fedora 45 (Qt 6.11.2 / KDecoration3 6.8.1).
This 0.5.0 source update has static validation but still needs a native build and visual testing on Fedora.
No Qt 6.12 dependency was introduced.


## Version 0.5.0: independent appearance profiles

The following are the default settings for both independent profiles
(100% opacity is opaque). Existing saved values and enable switches are retained.

| Region | Dark | Light |
| --- | ---: | ---: |
| Plasma panel (including floating) | 25% | 25% |
| All other configurable regions (including titlebar, Plasma popups, tooltips, OSD, Dolphin, Qt Widgets and Kirigami) | 45% | 45% |
| KWin blur strength | 65% | 65% |

Existing experimental client regions and the Plasma tooltip remain opt-in.
The default tooltip background is opaque until transparency is enabled.
Solid/non-composited Plasma variants remain opaque.

In Abstract Settings, choose the **Theme profile** (Abstract Dark or Abstract
Light) at the top. It applies to every tab, including Plasma and Window
decoration. Switching profiles keeps unsaved edits in both modes. Reset
selected profile resets its values without touching the other mode.

Each page has an **Enable all** checkbox (or the titlebar's individual
transparency checkbox), an editable opacity percentage and an **Override all**
button. Click Enable all to enable every region; click again to disable them
without losing the opacity or blur preferences. A dash indicates a mixed
selection. Override all copies the entered value to every opacity on the
current page for the selected profile, without changing enable flags or
blur. You can type or paste both individual and bulk opacity values directly; use
Up/Down for one-percent steps. Kirigami accepts 0–100% on every region,
including the bulk override (other existing ranges are unchanged). Apply
saves both profiles' pending edits and remembers each page's override value.
Konsole's custom page is editable when its independent override is enabled.

Client applications select the stored profile for the active KDE color scheme
at startup. Restart affected clients when changing settings or themes; this
avoids recreating mapped native windows to add an alpha buffer. Already
enrolled Kirigami windows can switch profile on a recognized palette change.
Existing unscoped client preferences remain a fallback until you save or
reset a particular mode. Titlebar opacity preferences are retained; legacy shared transparency and
blur flags are inherited until independently saved for Dark or Light.

At KDE session startup, `abstract-profile-sync` refreshes older Abstract-owned
local custom Plasma styles from the installed RPM, preserving saved surface
opacities and blur enablement. Unmanaged styles are untouched. It also watches
the active color scheme and Abstract profile configuration with filesystem
notifications, not polling. Run `abstract-profile-sync &` once after updating
if you do not log out/in or save from Abstract Settings. The standard KWin blur
effect has 15 strength steps; the default 65% maps to step 10 in either profile. The global strength is changed only while an Abstract color scheme is
selected, and the previous strength is restored when leaving it unless it was
changed manually. The helper does not turn the global effect on or off.

The extended Kirigami path recognizes explicit neutral backgrounds of nested
pages, headers, permanent drawers and standard cards, inputs and delegates.
The latter use alpha compensation over a recognized translucent backing;
when the backing already exceeds the target opacity it cannot be made more
transparent by an overlay. Rounded control backgrounds retain their shape.
Their blur is inherited from the structural region. The existing two profiles
are joined by an opt-in shared profile for selected standalone KDE Kirigami
apps. Application-defined complex/custom surfaces, separate QML popups, and
embedded Qt Quick KCMs such as System Settings are not covered by this path.
No KDE application or system QML module is replaced.

Kickoff retains its shared Plasma popup background; additional documented
list item and highlight SVG elements are provided. Existing custom variants
must be refreshed (see above); a stale local copy previously shadowed updated
RPM assets. Native Fedora visual verification is still required.

## Build locally (Fedora 44 or 45)

```bash
sudo dnf install gcc-c++ cmake ninja-build extra-cmake-modules qt6-qtbase-devel qt6-qtdeclarative-devel \
  kf6-kcoreaddons-devel kdecoration-devel plasma-breeze-qt6
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
QT_PLUGIN_PATH="$PWD/build/plugins" ./build/src/gallery/abstract-gallery
```

The gallery uses the same Abstract palette for both native styles, so the geometry is comparable.
It includes toolbars, menus, tabs, files/table, text fields, combo boxes, checkboxes, radio buttons,
scrollbars, slider and progress bar. It is not Dolphin itself. The actual Dolphin should be tested
using the installed style. Without installing:
```bash
QT_PLUGIN_PATH="$PWD/build/plugins" QT_STYLE_OVERRIDE=Abstract dolphin --new-window
```
If Dolphin reuses an existing process, close its windows first (or test the gallery).

To compile only the style (skip experimental decoration): add
`-DABSTRACT_BUILD_DECORATION=OFF` to the CMake invocation.
To install the data assets alone without root or compiling anything:
```bash
./scripts/install-assets.sh
```
Select the color scheme and Plasma style individually if the native plugins are not installed.

## Install from source on compatible Plasma 6 distributions

The full source archive includes a distribution-independent installer. Compile
as your regular user; only installation of the staged files uses sudo.
No theme is activated automatically.

```bash
./install.sh --deps            # print dependency guidance (no changes)
./install.sh --install-deps    # optional: install prerequisites using the system package manager
./install.sh                   # build, test and install complete Abstract
./install.sh --check           # configure CMake only
./install.sh --build-only      # build and test without installing
./uninstall.sh                 # remove the source-installed system files
```

Compiler/development libraries must already be compatible with the installed
desktop. Fedora, Arch and recent Debian/Ubuntu-family systems have example
dependency commands; other distributions can install the dependencies manually.
Do not install the full source edition over an RPM-managed Abstract. Before
removing it, switch to another application style, window decoration and Global
Theme; then log out and back in. Your saved profiles remain in your home directory.
See [Distribution and KDE Store](docs/DISTRIBUTION.md) for limitations, upgrade
and migration instructions.

## KDE Store asset-only edition

`./build-store.sh` exports the two color schemes, Plasma styles and Global Themes
as six separate Store downloads under `Dists/KDE-Store/`. The Assets edition uses
different internal IDs, does not select uninstalled native plugins, and is suitable
for ordinary data-only desktop theming. The full edition is still installed from
source or via Fedora RPM. See [Distribution and KDE Store](docs/DISTRIBUTION.md).

## RPM builds (recommended)

Install/configure mock if not already set up:
```bash
sudo dnf install mock
sudo usermod -aG mock "$USER"
```
Log out and in if newly added to the group. Build from the project directory:
```bash
./build-rpm.sh 44
./build-rpm.sh 45
# or both
./build-rpm.sh
```
Separate mock roots prevent Fedora 45 libraries being accidentally linked into Fedora 44 RPMs.
The Fedora release repository (`fedora`) is the **only** allowed dependency source,
for both Fedora releases. Updates, updates-testing and all
other repositories are disabled; root and package caches and bootstrap images are
disabled to avoid stale updated environments. The old `--release-repos` flag is
accepted but no longer necessary. If release dependencies are unavailable, the build fails
instead of falling back to updates.

Before publishing, the script installs the single freshly built Abstract RPM in a
separate clean release-only Mock root and checks the installed package version. It
also checks migration metadata and the presence of all essential component files in
the actual RPM header. This
tests the actual automatically generated ELF dependencies (Qt, KDE, OpenSSL, etc.).
It does not suppress any RPM dependency checks or change host packages. The shared
`scripts/fedora-release-rpm.sh` policy can be reused by other Fedora RPM projects.

Only after **every requested release** passes the installation check are the new binary
RPMs copied to `Dists/`. Superseded Abstract RPMs for successful target releases
are moved to a unique folder under `Dists/archive/` for rollback, away from install
globs. Other releases and unrelated files are left untouched. Source RPMs, logs, and per-package dependency lists are retained in the
printed temporary directory. A successful dependency transaction verifies installability
against the Fedora release baseline, not a guarantee of application runtime behavior.

Install the **single** matching RPM (replace 44 with 45 on Fedora 45):
```bash
sudo dnf install ./Dists/abstract-0.5.0-1.fc44.x86_64.rpm
```
The new RPM replaces the older `abstract-style`, `abstract-decoration` and
`abstract-theme` packages automatically via RPM Obsoletes, and provides their
capabilities for compatibility. No manual uninstall or forced file overwrite is
needed. Verify the actual installed package names:
```bash
rpm -qa --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n' | grep -E '^abstract(-|$)'
```
Only the new main package should remain (optional debug packages are not shipped).
Run `abstract-gallery` and then select the components individually in System Settings:
- Colors: Abstract Light / Abstract Dark
- Application Style: Abstract
- Window Decorations: Abstract
- Plasma Style: Abstract Light / Abstract Dark

Keep Breeze icons, tray icons, SDDM and splash. Ensure KWin Blur effect is enabled for Plasma panels and popups.
**Upgrading from earlier versions:** select Breeze colors temporarily, then reapply the new Abstract Light or
Dark scheme so KDE copies the updated active/inactive color groups into its configuration.
Restart affected applications and reload the decoration (or log out and back in).
If you previously installed the assets per user, rerun `./scripts/install-assets.sh` to update
those copies; older user-local color schemes can shadow the RPM-installed ones.

**KDE Plasma 6.7+ inactive header workaround:** the color applicator normally replaces
explicit inactive Header colors with the active Window palette (KDE bug 516396).
Both Abstract schemes now include `TintFactor=0` and `TitlebarIsAccentColored=false`,
which select the custom color path without intentional tinting. The workaround
was visually confirmed with the Dark test scheme on Fedora 45 / Plasma 6.8.1.

In System Settings → Colors, select **From current color scheme** for the accent
color; a global custom or wallpaper accent can still cause Plasma to derive
different WM colors, even with zero tint. Abstract supplies its own blue accent.
Apply Breeze temporarily and then select the updated **Abstract Dark** or
**Abstract Light** (not the earlier test copy). Restart affected applications.

Verify the effective inactive header / titlebar RGB values:

```bash
kreadconfig6 --file kdeglobals --group Colors:Header --group Inactive --key BackgroundNormal
kreadconfig6 --file kdeglobals --group WM --key inactiveBackground
kreadconfig6 --file kdeglobals --group Colors:Header --group Inactive --key ForegroundNormal
kreadconfig6 --file kdeglobals --group WM --key inactiveForeground
```

The two backgrounds should both be 85,85,85 (Dark) or 210,210,210 (Light), and
both foregrounds should be 184,184,184 (Dark) or 160,160,160 (Light).
No background service or manual editing of kdeglobals is needed for the
confirmed configuration. The installer does not change your accent preference.

If you previously set `Blur=true` in the decoration configuration, change it to `Blur=false`.
No default settings are changed by installation.

## Native Plasma light/dark switching (0.4.1)

The RPM installs two appearance-only Global Themes: **Abstract Light** and
**Abstract Dark**. In System Settings → Colors & Themes → Global Theme, select
the desired theme and apply **appearance only** (leave desktop layout unchecked).
In Plasma's day/night appearance settings, select Abstract Light as the light
theme and Abstract Dark as the dark theme. Use the native manual or scheduled
switching controls exposed by your Plasma version; there is no Abstract daemon.

Both packages select the same native Abstract widget style and decoration,
the appropriate color scheme, and the per-mode configurable Plasma style.
The package includes no icon theme, cursor, wallpaper, layouts, titlebar button
arrangement, splash, or login theme. As with other Global Themes, keep desktop
layout changes deselected in Plasma. Existing client and decoration
transparency settings are not changed.

The stable `Abstract-Light-Custom` and `Abstract-Dark-Custom` IDs now also
have RPM-installed default fallbacks. User-local variants with these same IDs
take precedence, so an existing custom style is still selected by the native
switch. The two original styles remain separately selectable.
If a user-local variant was generated with an older release, regenerate each
one in Abstract Settings after upgrading. The data-only installer preserves
existing customized variants and refreshes only the default fallbacks.

Verify the packages appear in the Global Theme KCM before enabling scheduled
switching. This integration is implemented using native package defaults;
it has not yet been exercised in a live Plasma session by the author.

## Abstract Settings (0.4.2)

Open **System Settings → Colors & Themes → Application Style → Abstract →
Configure Style** (the configuration overlay on the Abstract preview). The same
settings widget is available from the application menu or `abstract-settings`.
The two Plasma styles are configured independently on separate tabs. Enable
transparency for a surface and choose its background opacity (100% = opaque).
Choose a custom style in **Select on save** if you also want to activate it;
otherwise the current style is unchanged. Confirm with OK (or Apply in the
standalone application). Closing with Cancel discards unsaved edits. Kickoff and other popups that use the same SVG share one setting.
The panel option includes floating panels. Tooltip and OSD options affect their
dedicated theme assets; Plasma may use other assets for specific applets.
Blur is a single Plasma-style preference, separate from opacity. It requires the
KWin Blur effect and compositor support; it does not force blur onto every applet.
Solid/opaque Plasma panel modes remain opaque.

The generated `Abstract-Light-Custom` and `Abstract-Dark-Custom` styles are stored
under the user's XDG data directory, not in RPM-owned files. The application stores
the controls in `~/.config/Abstract/transparency.ini`. After upgrading the RPM,
choose each desired custom variant in Select on save and confirm to regenerate it from the newer assets.
Generated styles have content-based cache versions. Saving edits to the active
custom style switches briefly to its original style and back to request a refresh.
If live Plasma still shows cached SVGs, manually switch styles and back. Select the original Abstract Light/Dark Plasma style to use the
unmodified installed assets. Defaults resets all editor tabs; confirm to save the reset.

The Abstract decoration has a separate transparency switch, independent blur
switch, and Light/Dark opacity values. Existing Abstract decorations now watch the
configuration file and reload after changes, including atomic replacements. After
upgrading the plugin itself, log out and in once to load the new binary. It is
opaque by default.
Transparent titlebars and opaque application toolbars will not be seamless.
Dolphin, shared Qt Widgets and the opt-in Qt Quick client-region paths are experimental.
Chrome/GTK are outside the current scope.

## Kirigami transparency and Kickoff controls (0.4.2)

Open **Configure Style → Kirigami** and select Discover or System Monitor.
Each app has separately saved opacity and blur for the window backing,
ordinary page backgrounds, standard toolbars/tab strips and persistent
(non-modal) navigation drawers. Enable only the desired regions and restart
the app. All are opaque by default. The native Abstract Application Style
and Abstract Light or Dark colors must be active. Blur requires compositing
and the KWin Blur effect.

The experimental Quick integration requests alpha before native Quick
windows exist, draws one region-aware backdrop and suppresses only recognised
flat neutral background items. It does not change window opacity, text, icons,
buttons, custom-painted cards, charts, lists, modal drawers or dialog surfaces.
Unsupported/custom backgrounds remain as rendered by the app. A window that
already owns translucency, or whose alpha format is unavailable, is not
recreated or overridden. Native QML foreground palette handling remains with
Kirigami; this release does not enforce additional inactive foreground roles.
System Settings embeds Qt Quick via QQuickWidget, which is not supported by
this initial native Quick-window path; no shell or app launcher is modified.

Kickoff and other Plasma applets previously had opaque or near-opaque
search-field, selection, button, tab and task-manager backgrounds. These
are now neutral low-alpha overlays on the existing panel/popup backing.
New plasmoid heading/footer, toolbar and menu item assets remove opaque
fallbacks for those elements. Actual popup backing opacity and masks are
unchanged. Breeze icons and tray assets remain untouched. Separate session
menus still depend on Plasma's popup implementation. Regenerate existing
custom Plasma styles in both modes after upgrading to pick up the changed SVGs.

## Edge resize and Dolphin separator (0.4.1)

The decoration uses a three-logical-pixel invisible resize band instead of
eight pixels, independent of the shadow padding. Visible borders, titlebar
height and shadow appearance are unchanged. Fully maximized / seamless frames
retain their existing behavior.

Dolphin's one-pixel dock separator is painted directly in Qt's masked resize
widget as well as through the style primitive. Its color follows the active /
inactive pane palette; opacity is the mean of the Files and Sidebar opacity,
and its visible pixel is blurred if either adjacent translucent region requests
blur. The wider, invisible resize hit area is unchanged.

## Dolphin transparency (experimental)

Open **Configure Style → Dolphin** and enable transparency separately for
menu bar, toolbar, address bar, tab strip, sidebar backgrounds, file view,
status bar, search bar, filter bar, selection mode bars and popup menus/dropdowns.
Choose 30–100% opacity and enable or disable
blur independently for every region. Defaults are all opaque and preferences
are shared between Light and Dark. On upgrade, unsaved search, filter and
selection mode regions inherit the file view options. Icons and text are
not faded; standard control backgrounds use adaptive translucent tints. Terminal and floating docks, custom-painted panels and other
applications are excluded. Sidebar coverage targets the normal dock and
Places/Folders viewports; custom content may remain opaque.

Save, close every Dolphin window and restart Dolphin (the native alpha
surface must be selected before window creation). No Plasma shell restart
is required for these application settings. KDE's Blur effect is required
for blur; compositing must be active. A first native/visual test is needed,
including the custom graphics-view file area and status bar.

### Dolphin visual refinements

The Places/Folders sidebar, file viewport and selected tab now use the same
Window background color in both active and inactive windows. Their separate
opacity and blur settings are unchanged; to make them visually continuous,
use the same opacity and blur for all three. The inactive tab strip is
slightly darker for contrast without an accent line. The sidebar divider
is drawn as a subtly darker single logical pixel, with Qt's native resize handling.
Dolphin tabs and file views use adjoining geometry without the inherited
Breeze document-mode frame margin or a divider stroke. The sidebar divider
uses the mean opacity of the two neighboring regions. Translucent titlebars
use the same adaptive button tints as translucent toolbars; the close button
retains a translucent red hover/press warning. Opaque titlebars are unchanged.
Translucent toolbars use adaptive low-alpha foreground tints for their
buttons rather than opaque rectangles. Opaque toolbars retain their
previous button appearance. Search and filter bars, selection mode bars,
file/sidebar selection and hover, line edits, combo boxes, push/tool buttons,
menu highlights, checkboxes, radio buttons, slider and progress tracks now
use translucent tints inside their enabled regions. Application-specific
capacity bars, custom popovers, previews, terminal widgets and other custom
painting are not guaranteed. Restart Dolphin after updating the plugin.

## Shared Qt Widgets transparency (experimental)

In **Configure Style → Qt Widgets**, choose Global defaults or Konsole.
Standard menu bars, toolbars, tab strips, directly docked item views,
status bars and their controls, and owned popup menus/dropdowns can
use independent opacity and blur. The search bar region currently applies
to Konsole only. Global defaults apply to supported Qt Widgets main
windows in Konsole, Kate, KWrite, Ark, Okular, Gwenview and KCalc, not to
Dolphin, Qt Quick shells, custom content or arbitrary applications. All
new options are opaque by default. Some apps lack some of these standard
widgets; editor/document/image content and custom panels remain unchanged.

Konsole can inherit the global defaults or use its own override. Its
terminal opacity and main-window blur remain controlled by its active
Konsole profile (Settings → Edit Current Profile → Appearance).
The blur checkboxes apply independently to standard non-Konsole regions
and to popups, not to the Konsole main window. Abstract does not write
Konsole profiles, interfere with native terminal rendering or override
Konsole's compositor blur request. To see blurred Konsole chrome, enable
blur in the active terminal profile; individual background opacity is
still controlled by Abstract. Native terminal scrollbar behavior is unchanged.

Save and restart the affected applications. The client settings file is
`~/.config/Abstract/widgets.ini` (Global and Konsole groups). Dolphin
continues using `~/.config/Abstract/dolphin.ini`. Existing native alpha
windows in other supported applications are not taken over; unavailable
native alpha or compositing falls back to opacity. Discover, System Monitor
and System Settings require separate QML/Kirigami integration.

## Manual decoration configuration

Adjust `~/.config/abstractdecorationrc` with these optional defaults:
```ini
[Decoration]
TitleHeight=32
CornerRadius=6
BorderWidth=1
Elevation=2
LightOpacity=70
DarkOpacity=65
ActiveShadowOpacity=38
InactiveShadowOpacity=19
Transparent=false
Blur=false
TitleAlignment=Center
```
Changes are watched by the new decoration plugin. The titlebar is opaque by default.
A legacy config without `Transparent` retains its existing Blur-controlled behavior. With the new
explicit switch, transparency can be enabled without blur. KWin controls blur strength; opacity
is the tint opacity. Rounded bottom client corners depend on available KDecoration3 APIs.

Optional scrollbar width in `~/.config/Abstract/style.ini`:
```ini
[General]
ScrollbarWidth=12
```
Restart the app after editing. Arrow buttons remain off in this alpha.

## Implementation notes

The widget plugin uses the installed Breeze QStyle as its fallback, rather than a source fork.
It is an isolation-friendly first step; the native decoration is an independent KDecoration3
implementation. Most core widgets have custom drawing hooks, while rare controls and busy
progress animation fall back to Breeze. Plasma asset styling is experimental: exact applet states,
opaque interior regions, tooltip/OSD separation, custom accent changes for fixed SVG task indicators,
animation and shadow parity need live verification. Unprovided elements fall back to Breeze.
See docs/TESTING.md before applying any changes to your daily-use session.

The source tree is suitable for Git. To initialize a new repository (skip this if already tracked):
```bash
git init
git add .
git commit -m "Abstract 0.5.0 source alpha"
git tag v0.5.0
```
Future changes can be delivered as Git patches against this baseline.

## License
GPL-3.0-or-later for original Abstract source and assets. Breeze stays separately installed
and retains its upstream licenses. No upstream Breeze source files are redistributed.

### Konsole menu bar

The menu header uses the main toolbar palette and repaints on activation.
After updating, fully exit and reopen Konsole. If a mismatch remains, start
`ABSTRACT_DEBUG_KONSOLE=1 konsole --separate` from a terminal to log the
main window activation state and chosen menu header color.

### Adaptive scrollbars

All applications using the Abstract widget style receive a flat track matching
the viewport background and one neutral thumb (28% tint, 38% on hover, 48% on
press, 15% disabled). Dolphin scrollbar gutters and corners share the Files or
Sidebar opacity and blur setting. Other applications retain their own viewport
palette and existing native transparency where exposed by the palette; this
does not enable transparency in otherwise opaque applications. Custom-painted
scrollbars, GTK or Chromium-drawn widgets and Qt Quick styles that do not
delegate to Abstract are outside this change.

### Dolphin detail view

When file-view transparency is enabled, Dolphin’s alternating rows use a
subtle low-alpha neutral tint (8% scaled by pane opacity) rather than an
opaque AlternateBase brush. The column header and its padding share the
file-view opacity, retaining sorting, hover and resize behavior. Opaque
file views retain their existing row and header styling.
