# Test checklist

## Completed in the authoring workspace
- Asset generator executed, static validation of exact palette, metadata, XML, unique element IDs,
  required nine-slice/mask/task state IDs and deterministic regeneration.
  Text/SVG assets are byte-exact; PNG previews are validated by checksum,
  dimensions, format and exact decoded RGB scanlines, regardless of DEFLATE
  implementation. Regeneration runs in a temporary directory.
- Bash syntax checks for the build and user asset install scripts.
- No C++ compiler validation against Qt6/KDecoration3 headers: only runtime libraries available.
- No actual KWin compositor, Plasma visual test, mock or rpmbuild run. No binary RPM delivered.

## Fedora checks (required)
1. Build on a Fedora 44 or 45 machine. Do not copy native binaries between releases.
2. Run `ctest --test-dir build --output-on-failure`; smoke test loads both style plugins and
   renders the Qt Widgets gallery offscreen in both palettes, checks exact inactive Qt text/background roles
   and checks toolbar/menu bar color equality for both focus states.
3. Before system-wide activation, run `QT_PLUGIN_PATH="$PWD/build/plugins" ./build/src/gallery/abstract-gallery`.
   Inspect normal/hover/focus/checked/disabled controls, editable combo, table sorting, scrollbars,
   popups and slider interactions in both modes. Actual screenshots preferred over generated mockups.
4. After installation, select Abstract colors, application style and Plasma style individually.
   Restart Dolphin and Kate. Check search, sorting, resizing, scrollbars, context menus and tabs.
5. In Window Decorations, apply Abstract only after the other components are tested. Check every
   window button, KWin button placement options, active/inactive windows and titlebar opacity over a
   high-contrast wallpaper. Open two overlapping Dolphin windows and switch focus: check all
   text roles, folders/content backgrounds, header continuity and the 3% button fill. Check split,
   instant and delayed toolbutton menus, including Back/Forward history; check RTL and keyboard navigation. Verify maximize/restore, tiled windows and resizing.
6. Confirm Plasma blur is enabled in Desktop Effects while titlebars remain opaque. Test after logging back in.
   Check 100%, 125%, 150% scaling; check Wayland and X11 where supported.
7. Test Kickoff, notifications, tray, clock/calendar, OSD and desktop applets. Plasma versions and
   applet behavior differ; shared SVG theme assets cannot guarantee every applet-specific layout.
8. Return to Breeze and ensure no files/settings were overwritten. Report compilation errors and
   screenshots, including Fedora release and Plasma version.

If decoration causes issues, press Alt+F2 and open System Settings, select Breeze Window Decorations;
if session unusable, log out, use a TTY, run:
`kwriteconfig6 --file kwinrc --group org.kde.kdecoration2 --key library org.kde.breeze`
then log back into Plasma. Do not replace or remove Breeze.

## 0.1.2 regression checks
- The offscreen gallery smoke test now checks that unselected tabs paint no individual
  surface, selected tabs reach the pane edge in all four orientations, editable combo
  children do not repaint the parent and an editable combo icon has no separate square.
- In Dolphin, use Ctrl+L and Escape to switch between the address editor and breadcrumbs.
  The editable location should be a single filled surface, with one folder icon, dropdown
  and clear button. Open three tabs and check a continuous strip with a connected selected tab.
- Put two Dolphin windows side by side and alternate focus. The dark inactive header should
  be #555555 in both KWin and the toolbar, inactive content #3C3C3C, and theme-controlled
  neutral labels #B8B8B8. Verify the Places panel specifically as it uses a custom item
  renderer. Section headings may still use the renderer's secondary-text blending.
- Reapply the Light scheme and check that its 0.1.1 palette is unchanged. Check application
  and global color scheme changes, then switch away from Abstract and back to verify the
  view-local palette override and paint attributes are restored.

## 0.1.3 regression checks
- After reapplying each color scheme, compare the effective Header and WM colors in
  kdeglobals using the README commands. The Dark inactive header is #555555 with
  #B8B8B8 text; Light is #D2D2D2 with #A0A0A0 text.
- Switch focus between Dolphin, System Monitor, Discover and System Settings; verify
  the toolbar and title bar match in both states. The corrected Dark header in System
  Monitor has been confirmed by the user via the live configuration workaround.
- Check normal, secondary, link and semantic foregrounds in inactive windows, including
  KFilePlacesView and the Qt Widgets gallery. Active semantic colors must remain unchanged.
  Application-defined colors, icons and custom-painted controls may not honor these roles.

## 0.1.4 RPM release compatibility
- Run `python3 tests/test-rpm-policy.py` for the offline mock/rpm command-flow tests.
- Run `./build-rpm.sh 44 45` on Fedora with Mock and rpm installed. Both builds must use
  only the fedora release repo, a disabled root cache and separate verification roots.
  The download cache is enabled by default; `--clean` disables it for the entire run.
- Check verify-44/ and verify-45/ in the printed build directory for generated Requires,
  installation logs and exact installed versions. No package is published on an
  incompatible dependency or any other build/install failure.
- Install the matching 0.1.4 RPMs on the actual Fedora desktop and verify the style,
  decoration and theme. The dependency check is not a GUI runtime test.

## 0.1.5 inactive header application
- Offline asset validation requires the zero TintFactor key and disabled titlebar accent
  tinting on both generated schemes, with the original exact RGB palette unchanged.
- The Dark test scheme workaround was visually confirmed by the user on Fedora 45
  (Plasma 6.8.1). The packaged update and Light/Fedora 44 still require runtime testing.
- In System Settings select the accent from the current color scheme, apply Breeze and
  then Abstract Dark, then switch away and back again. Restart affected applications.
  Confirm the actual inactive Header and WM colors match using the README commands.
- Repeat with Abstract Light and check Discover, System Monitor, System Settings and
  Dolphin in both states. Check for any unintended color-space rounding changes.
- Re-run the 0.1.4 release-only RPM policy checks; the policy remains unchanged.

## 0.1.6 menu bar activation regression
- Widget smoke test simulates active and inactive top-level owners with menu bar
  paint options carrying the opposite State_Active bit, checking the panel,
  empty area and menu items (including disabled items) against a correct-state rendering.
- On Fedora, open Konsole and move focus between it and Dolphin. Check that the menu
  bar matches titlebar and toolbar in both states, without needing to hover or open
  a menu. Active Dark header #353535 and inactive #555555; active Light header
  #DEDEDE and inactive #D2D2D2. Check menu labels and disabled actions as well.
- Check keyboard navigation, mouse hover, menu opening and a second Qt Widgets app
  such as Kate. No palette or Kirigami workaround changes in this release.

## 0.2.0 transparency settings

Offline: `python3 tests/test-transparency.py` checks both palettes, default
SVG parity, custom opacity, floating panels, masks, solid variants, independent
surface edits and overwrite protection.

Native Fedora 44 and 45:
1. Build with the release-only RPM script and install the matching RPM(s) for the version under test (one RPM from 0.2.2 onward).
2. Launch `abstract-settings` from the application menu. Select Dark; save and apply
   the defaults. Kickoff and floating panel should retain the original appearance.
3. Disable launcher/shared popup transparency; apply and reopen Kickoff and tray
   popups. Confirm they become opaque; the panel should remain unchanged.
4. Enable popup transparency at 65%, then disable Plasma blur and apply. Verify
   the background stays translucent but is no longer blurred where Plasma uses
   the custom theme's blur hint. Re-enable blur.
5. Check panel opacity separately in normal and floating modes, then Plasma
   tooltips and OSD background. The latter depends on which asset Plasma uses.
   Plasma solid/opaque variants should stay opaque (except the default hidden OSD).
6. Repeat for Light; switch between the two custom styles. Reopen settings and
   confirm per-mode stored preferences. Restore defaults and save.
7. Test Abstract titlebar opaque, translucent with blur off, translucent with blur
   on, and back to opaque. Reload the decoration after each save. Confirm
   focus/activation changes still use correct colors. With opaque defaults,
   Dolphin, Konsole, Discover, System Monitor and Settings should retain previous
   header fixes. Client-area transparency is deliberately unchanged.
8. If Plasma keeps cached style assets, switch styles and back or log out and in.

## 0.2.1 Application Style integration

The RPM installs `kstyle_config/abstractstyleconfig.so` and registers
`ConfigPage=kstyle_config/abstractstyleconfig` in Abstract's themerc.
Plasma 6.8.1 loads the library with QLibrary/QPluginLoader and calls
`allocate_kstyle_config(QWidget*)`, then connects changed(bool), defaults()
and save(). The native offscreen CTest `abstract-config-smoke` exercises
this factory, verifies the expected Qt metaobject interface, checks that
Cancel/Defaults do not persist changes, and tests decoration-only saves
with an isolated XDG config directory.

On both Fedora releases, open System Settings → Colors & Themes →
Application Style, hover Abstract and click Configure Style. Confirm
the three tabs display correctly. Change a checkbox, cancel and reopen;
verify no change was saved. Edit both Plasma tabs, choose a custom variant
in Select on save, and confirm. Reopen the standalone app and confirm
both sets of saved controls match. Test Defaults followed by Cancel and
Defaults followed by OK. Confirm the previous palette/activation and RPM
regression checks still pass. Refresh Plasma style caches if needed.

## 0.2.2 unified package and refresh regression

- Build Fedora 44 and 45 separately or together. Each release must publish
  exactly one non-debug RPM named abstract; source/debug artifacts remain
  in Mock's work directory. Check actual Provides, Obsoletes and file
  ownership with rpm -qp --provides, rpm -qp --obsoletes and rpm -qpl.
- Test upgrading from a working split release (0.2.1 or earlier) on each
  Fedora target: install the single new matching RPM using DNF and confirm
  the transaction removes all three older subpackages. List actual package
  names with rpm -qa, not rpm --whatprovides (virtual names are retained).
  Check the appearance and launch the settings app after logging out/in
  once to load new native plugins. No configuration in the user's home
  directory should be removed by the transaction.
- Confirm superseded matching packages are archived only after all requested
  builds verify successfully. No old packages should be picked up by
  top-level install globs for the built target. Offline policy tests
  simulate missing/extra RPMs, missing metadata, missing files and failures.
- With Abstract decoration selected, change titlebar opacity/transparency,
  save once, and verify all already-open windows update without restarting
  the shell or KWin. Repeat several times to exercise atomic config-file
  replacement and re-watching. Test the first save when the config file
  does not yet exist.
- Select an Abstract custom Plasma style, change popup opacity and save
  while keeping the current theme; verify Kickoff and supported Plasma
  tooltips update after the original/custom style switch. Repeat for blur
  and Light/Dark. Existing client areas such as Dolphin's toolbar remain
  intentionally opaque in this release. Native/visual tests are still needed.

## 0.3.0 Dolphin regional transparency

New native offscreen test abstract-dolphin-smoke verifies default settings,
isolated per-region persistence, Dolphin widget classification (including
its nested graphics-view viewport), and replacement of alpha pixels rather
than repeated alpha blending. The configuration plugin smoke also checks
Dolphin settings persistence without changing Plasma settings.

Live verification on Fedora 44 and 45 (Plasma Wayland; test X11 only with
compositing enabled):
1. Install the single matching RPM, then select the Abstract application
   style and desired Abstract color scheme. Close every Dolphin window and
   ensure the Dolphin process exits before opening a fresh window.
2. First confirm all client surfaces remain unchanged with the defaults.
3. In Configure Style → Dolphin, enable one region at a time (75% is a useful
   starting opacity) and leave Blur checked. Save, fully exit Dolphin and
   reopen it. Test menu bar, toolbar, URL navigator, tabs, Places/Folders,
   actual file list viewport, status bar and popup menus separately.
4. Toggle each region's blur independently; verify the background is still
   translucent but not blurred. With two regions enabled, enable blur for
   only one. The remaining area must stay opaque.
5. Check split views, tabs, list/details/icon view modes, resizing, maximizing,
   opening/closing sidebars, focus transitions, popup menus and scrolling.
   Background may vary if an application draws its own opaque custom panel.
6. Verify selected files, text and icons remain readable and window decoration
   and earlier Plasma settings still work. Verify other KDE apps are unchanged.
7. Disable all Dolphin options, save and fully restart Dolphin. Verify that
   opaque defaults return. If an alpha surface could not be requested early
   enough, check stderr for "Abstract: Dolphin window already has a native
   opaque surface"; do not restart plasmashell for Dolphin client changes.

The offscreen tests run during a real Mock build; they do not prove compositor
blur or actual Dolphin rendering. Manual verification is still required.

## 0.3.1 Dolphin visual refinements

The native abstract-dolphin-smoke test additionally checks canonical pane
color even when the sidebar viewport palette is transparent, the actual
selected-tab paint path, a one-logical-pixel dark dock separator and
non-opaque adaptive button tint compositing over a glass background.
Pixel comparisons use exact eight-bit RGBA values, matching the test image
format rather than QColor's higher internal channel precision. Every test
failure reports its numbered assertion and description to CTest.

Live verification:
- Start with opaque defaults. Confirm file view, Places/Folders and selected
  tab use the same RGB color in active and inactive windows, in Light and
  Dark. Unselected tabs retain subtle contrast and no accent stripe.
- Enable the same opacity and blur on sidebar, file view and tab strip;
  verify matching backgrounds and check split-view modes. The one-pixel
  divider must remain visible and draggable. Test unequal opacity to
  confirm independent options still work.
- Enable toolbar transparency at 65% and again at 30%. Verify buttons
  no longer look opaque; normal, hover, pressed, checked, disabled and
  keyboard-focus states stay distinguishable. Confirm icons/text retain
  their original opacity and disabling toolbar transparency restores the
  previous button design.
- Verify Konsole's menu bar, other Qt applications and Plasma settings
  are unchanged. Native compositor tests require Fedora.

## 0.3.2 Dolphin separators

Offscreen checks verify that the entire tab-to-pane edge uses the pane
color, that the selected tab and inactive strip retain their existing tints,
and that the one-pixel sidebar divider is darker than the pane but lighter
than in 0.3.1. On Fedora check both light and dark schemes, active and
inactive windows, opacity matching, and sidebar resizing. Other apps retain
their existing tab seams.

## 0.3.3 glass edges

The offscreen checks now cover document-mode tab widget geometry, separator
alpha calculation and exact rendered width, and shared adaptive tint. On
Fedora test matched and unequal sidebar/files/tabs opacity, resize the sidebar,
open/close tabs, and test transparent and opaque titlebars with all button
states including close hover/press. Restart Dolphin after updating and log
out/in to load the new decoration plugin.

## 0.3.4 Konsole menubar

The widget smoke test now renders a real menubar on a Konsole-like main
window with an explicitly stale local palette through repeated focus changes.
On Fedora, fully exit Konsole and reopen after installing. Verify both themes
with a visible toolbar, focus transitions, menu actions, and the empty area.
For diagnostic output after a complete exit, use
`ABSTRACT_DEBUG_KONSOLE=1 konsole --separate` and move focus in and out.

## 0.3.5 scrollbar glass

Offscreen checks cover horizontal/vertical gutter enrollment, viewport-matched
track pixels in Dolphin and another Qt view, exact track alpha after repeated
painting, and progressively stronger neutral thumb tint on hover/drag.
On Fedora check Dolphin Places and file views separately, both orientations,
matched and unequal opacity, scroll and drag, and opaque apps such as Konsole
and Kate. Kirigami controls that delegate to the widget style should be checked
separately. Custom scrollbars may not use this style path.

## 0.3.6 Dolphin detail view

Tests verify AlternateBase propagation through view and scene palettes,
text preservation, restoration, and row/header alpha compositing. On Fedora
check Details mode with alternating rows on, selected rows, hovering, sorting
Name/Size/Modified, column resize and horizontal scrolling, focus changes,
split views and both opaque and translucent file views.


## 0.3.7 Dolphin control surfaces

- Upgrade from 0.3.6 with Files at 50%, confirm the three newly added bars
  inherit 50% and its blur option before saving; then set each independently.
- With contrasting wallpaper behind the window, open Search (Ctrl+F), show
  the filter bar and selection mode. Check both bars, fields, Here/Everywhere,
  filter options and selection-mode actions, including keyboard focus.
- In Details, Icons and Compact views select and hover different items,
  including multi-selection and drag rubber band. Check alpha, readable
  selected text, inactive palette and absence of opaque hover rectangles.
- Inspect sidebar item selections, menus and filter combo popup, status
  zoom slider, tab outline, normal progress controls, check/radio states.
- Repeat with independently opaque regions, all-transparent regions, motion,
  both color schemes, active/inactive windows and a second non-Dolphin app.
- Custom capacity bars, search popovers, information/preview panels and
  app-specific paint routines need a separate native visual audit.


## 0.4.0 shared Qt Widgets glass and Konsole

Run ctest including abstract-widgets-smoke (offscreen alpha capability
injected; it does not request native compositor blur). The existing Dolphin
and configuration smoke tests remain enabled.

- Upgrade from 0.3.7; check Dolphin has all prior settings and opaque/
  translucent pane behavior unchanged. Qt Widgets defaults must not
  turn anything else transparent until enabled.
- Enable the global menu/toolbar/tab/status/dock/popup rows, restart Kate,
  KWrite, Ark, Okular, Gwenview and KCalc. Check recognized standard chrome,
  independent opacity and blur, classic tabs, contrast and focus. A custom
  or missing widget may not use its corresponding setting.
- Check normal documents, image previews, editors and dialogs remain
  application-owned; unsupported apps (including Discover, System Monitor
  and System Settings) must not change.
- Konsole: set a different toolbar/tab/search opacity with an explicit
  override. Restart Konsole. Test Ctrl+Shift+F, new/closed tabs, tab
  placement, menu/toolbar toggles, separate popups, split terminals,
  different terminal opacity/blur profiles and changing the active profile.
  Disable the override to inherit global defaults. The profile remains
  authoritative for main-window blur, even if a global blur row is disabled.
- Confirm opaque controls remain unchanged outside the enrolled regions and
  icons, text, terminal output and images are not faded.
- Test both themes, active and inactive windows, Wayland and composited
  X11 if available; check opaque fallback with compositor unavailable.

## 0.4.1 Global Themes and resize edges

- Confirm Abstract Light / Dark appear under Global Theme. Apply appearance
  only; verify existing wallpaper, panels, icon theme, fonts, button layout
  and splash/login preferences are retained.
- Assign Light and Dark in Plasma's native appearance switcher, test manual
  and scheduled switching, check colors, widgets, decoration and Plasma style.
  Customize both Plasma variants, switch again and confirm respective
  opacity and blur settings survive; regenerate any old local style first.
- With independently enabled Sidebar and Files glass, resize the sidebar.
  The divider must be visibly neutral and blurred, never a clear wallpaper
  slit. Test both panes equal, unequal, one opaque, both opaque and both blur
  disabled, Light/Dark and active/inactive. The native drag hit zone must
  remain unchanged. The offscreen dock test checks the actual mask, alpha
  replacement and region tracking; a live KWin session is needed for blur.
- With a non-maximized decorated window, test all sides/corners; the cursor
  must become a resize cursor within three logical pixels outside the frame
  and on the visible edge, not over the outer shadow. Check active and
  inactive shadows, both palettes, display scaling and maximized behavior.

## 0.4.2 Qt Quick trial and Kickoff overlays

- In Abstract Settings → Kirigami enable one region at a time for Discover
  and System Monitor; restart each app completely. Verify the other app
  remains unchanged until opted in. Test Light/Dark, active/inactive,
  blur disabled/enabled, 30/65/95/100% opacity, navigation collapse/expand,
  page navigation, resize, maximize and multiple monitors.
- Check standard backgrounds and the whole client area for unintended
  transparent holes; app cards, lists, images, text, graphs and sensor
  animations must remain unchanged. No opacity is applied to an entire
  window or to a control's content. Turn off all region options and restart
  to confirm the normal unmodified appearance.
- The Qt Quick offscreen test exercises layer replacement alpha, blur mask
  precedence, config persistence, a QML ApplicationWindow fixture and
  background restore when the offscreen backend supports an alpha buffer.
  The actual Plasma apps and KWin effects require native interactive testing.
- Regenerate saved custom Plasma styles after upgrade. Open Kickoff, hover
  categories, type in search, switch Applications/Places, open Session and
  Power, and check the panel hover/active states with both palettes and blur
  on/off. Backgrounds should remain subtle tints rather than solid boxes.
  The actual shared dialog/panel backing alpha and blur masks are unchanged.


## 0.5.0 acceptance

Offline: `python3 tests/validate-assets.py`, `python3 tests/test-transparency.py`,
`python3 tests/test-rpm-policy.py`. The new managed-style migration test checks
preservation of the previous SVG opacity, honors explicit saved settings, and
leaves an unmanaged local style untouched. The added C++ profile smoke covers
legacy migration and independence; config smoke covers switching pending
profiles and saving both, Quick smoke covers exact layer alpha and a rounded
input fixture. Run the native CTest suite in both release-only Fedora roots.

Manual Fedora 44 and 45:
1. Apply the 0.4.2 build fix first. Build the patch and install the matching RPM.
2. Start the session helper (or log out/in). Confirm old local custom Plasma
   styles now have 0.5.0 metadata and reopened Kickoff uses the added control
   assets. Validate search, header/footer, category highlights, and buttons.
3. In Abstract Settings configure Dark and Light differently. Switch the client
   profile selector without saving, then save and reopen Settings. Check both
   profiles. Test reset selected profile and Cancel. Confirm existing custom
   titlebar values are not lost on upgrade.
4. Switch native global themes and restart clients. Check Discover, System
   Monitor, optional standalone Kirigami clients, Dolphin and Konsole, including
   hidden/shown drawers, list scroll, dynamic pages and active/inactive state.
   With KWin blur enabled confirm text/icons stay opaque; examine the backdrop
   behind rounded fields/cards and check selection/focus. Compare with disabled
   region controls. Confirm unsupported/custom content remains unchanged.
5. Check `kreadconfig6 --file kwinrc --group Effect-blur --key BlurStrength`
   after switching Dark (10) and Light (12), then leaving Abstract. Check that the
   previous KWin setting is restored and other effect settings were not changed.
6. Monitor CPU usage during continuous scrolling and resize; the new Qt Quick
   scan is bounded but its native performance and visual coverage need testing.

The preparation environment lacks CMake, Qt6/KF6 and KWin. The Python static
tests ran here; the C++ tests/RPM build and live Wayland verification did not.

## Union diagnostic (0.5.0 RPM release 2)

This opt-in experiment does not enable Union automatically or change existing
profiles. Install the existing local `abstract-union-alpha` diagnostic style
with `union-styletool` first. Completely exit the application before each run.

```sh
ABSTRACT_UNION_DIAGNOSTIC=1 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  plasma-discover 2>&1 | tee /tmp/abstract-union-discover.log
```

Repeat with `plasma-systemmonitor`. The experiment requests native window
alpha before window creation and full-client blur, but bypasses all of the
normal QuickGlass backing and item suppression. It only operates in the
existing allowlist of standalone Quick applications. Compare with the same
commands without `ABSTRACT_UNION_DIAGNOSTIC=1`. Keep per-region profile values
unchanged. Check that the log includes `native backing disabled` and nonzero
alpha bits. Report screenshots and lines containing `Abstract Union diagnostic`.
System Settings remains intentionally excluded from this test because embedded
Qt Quick widgets require a different host transparency mechanism.

## Union hybrid diagnostic (0.5.0 RPM release 3)

Use the same commands as the release 2 diagnostic, but set
`ABSTRACT_UNION_DIAGNOSTIC=2`. It leaves Union in charge of cards, headers,
sidebars and controls; it clears only direct, full-size, opaque plain
rectangles belonging to the window or a page inside its page stack when the
rectangle color exactly matches the current palette or original window color.
Custom-colored surfaces, gradients, content, and Union styled rectangles are
not changed. Check the log for `cleared direct neutral background` and compare
mode 2 against mode 1 using the same installed Union style. No saved profile
changes or new package dependency. System Settings remains excluded.

## Union table and detail diagnostics (0.5.0 RPM release 4)

Set `ABSTRACT_UNION_DIAGNOSTIC=3` with the same Union alpha style and
Qt style override. Mode 3 retains mode 2, clears the direct ScrollView
backing inside known ksysguard tables and reduces unselected cell
background opacity to 8% or 18% (even/odd). It restores full native
background opacity for hovered and selected rows without changing text,
charts, model data or color bindings. Scroll, select and deselect rows.
The table column header and face toolbar are not explicitly altered.

For Discover, mode 3 also reports large opaque rectangles in the loaded
ApplicationPage with type, geometry, color and ancestor type information.
No detail-banner modification is performed until its ownership is known.
Collect `Abstract Union diagnostic: detail rectangle` log lines.

## Targeted banner / late table diagnostic (0.5.0 RPM release 5)

Set `ABSTRACT_UNION_DIAGNOSTIC=4` using the previous locally installed
Union alpha theme. This mode combines the verified page/background fix
with a narrowly identified ApplicationPage information banner. Only the
Rectangle color alpha is adjusted, retaining its RGB, its Qt binding,
and the opacity of its children. The table discovery checks both QML
class ancestry and the known component properties, scans late-loaded
faces on child/loader events and performs three bounded startup passes.
No frame polling is performed. Other diagnostic modes are unchanged.
Collect `tinted detail banner`, `located table`, `located cell`,
`cell properties` and `adjusted table cell background` log entries.
System Settings remains excluded.

## Table chrome and embedded System Settings (0.5.0 RPM release 6)

Keep the locally installed `abstract-union-alpha` style. Close each application
completely before launching with mode 5:

```sh
ABSTRACT_UNION_DIAGNOSTIC=5 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  plasma-systemmonitor 2>&1 | tee /tmp/abstract-monitor.log

ABSTRACT_UNION_DIAGNOSTIC=5 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  systemsettings 2>&1 | tee /tmp/abstract-settings.log
```

This retains the verified mode 4 changes and tests the background-only alpha
for named table headers, header delegates, and an adjacent face toolbar.
Column text, icons, sort indicators, row hover and selection retain their own
opacity. If a column header is hovered/pressed its native background is
restored. The trace reports remaining unrecognized table chrome.

System Settings has a QWidget host and embedded QQuickWidgets. Mode 5 requests
the host alpha before native creation, configures the embedded clear color and
alpha format before scene graph initialization, and only cuts the normal
opaque host backing in the regions of enrolled Quick views. Native widget
KCMs outside those regions retain an opaque base. It preserves normal widget
stacking; no WA_AlwaysStackOnTop, winId call, global QML replacement, desktop
file change or saved profile edit is made. Late native opaque windows are
skipped. Root/structural QML fills are adjusted only if they are recognized
backgrounds. Unknown opaque rectangles are traced without changing content.

Test Overview, Applications and Processes in System Monitor; resize, sort,
scroll and select. In System Settings test the sidebar, Quick Settings and
switch between Qt Quick and widget-based KCMs. Check that the foreground remains
opaque, controls respond and dialogs/popups still stack normally. Screenshots
and these log lines help locate any remaining surfaces:

```sh
grep 'Abstract Union diagnostic:' /tmp/abstract-{monitor,settings}.log
```

Without the environment variable, the ordinary Abstract style and all saved
profiles are unchanged. Mode 4 is still available for the standalone apps.
Mode 5 is a maximum-transparency diagnostic, not final production opacity.

## Native System Settings modules (0.5.0 RPM release 7)

Release 6 was visually verified on Fedora 45: the whole System Monitor is
translucent and blurred; the System Settings Quick Settings page and sidebar
are also glass. Device Actions is an ordinary QWidget KCM, however, and
release 6 intentionally left its host backing and native item view opaque.

Use mode 6 for System Settings only:

```sh
ABSTRACT_UNION_DIAGNOSTIC=6 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  systemsettings 2>&1 | tee /tmp/abstract-settings.log
```

The existing host alpha is reused. Its central native region gets a 12%
diagnostic tint using source replacement, excluding the existing embedded
QuickWidget holes. Neutral layout background fills and ordinary item-view
viewports are adjusted separately; column headings and standard controls
use the native style with a low-alpha background. Original Qt autofill and
opaque-paint attributes are retained and restored on page switches or
unpolish. Text, icons, explicit colored model backgrounds, image previews,
custom-rendered areas, local style sheets and editor viewports are not
blanket-faded. The embedded QML structural background tint is also lowered
in mode 6 (4%/8%) to make hidden opaque layers easier to identify.

Close System Settings completely before launching this test. Open Quick
Settings, Device Actions, and at least one other native KCM. Switch back
and forth, resize, scroll, select and interact with rows and buttons.
Check for repaint artifacts and opaque remnants, and capture:

```sh
grep 'Abstract Union diagnostic:' /tmp/abstract-settings.log
```

In particular check for `settings native viewport` and
`settings remaining native surface`. Mode 5 remains available as a
fallback and is unchanged for Discover and System Monitor. Mode 6 does not
alter the saved Dark/Light profiles, global launch environment, titlebar or
unrelated applications. These low alpha values are diagnostic only.

## Shared KCM framework surfaces (0.5.0 RPM release 8)

Mode 7 extends the mode 6 System Settings diagnostic at the framework level,
not by selecting individual modules. KCMUtils.AbstractKCM provides a neutral
View-color rectangle inside its contentItem when framedView is false; both
ScrollViewKCM and GridViewKCM inherit this design. That is a distinct layer
from Page.background. The same rule handles standard list and grid modules
without changing their delegates. Explicit shared scroll-frame backgrounds
and Kirigami.InlineViewHeader fills are also eligible. The latter can have
a slightly mixed palette color and contain a separator; only its rectangle
color is changed. No foreground opacity, preview content, or titlebar change
is made. Unknown custom surfaces remain untouched.

Close System Settings and launch:
```sh
ABSTRACT_UNION_DIAGNOSTIC=7 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  systemsettings 2>&1 | tee /tmp/abstract-settings.log
```

Check any list, grid, native widget and simple form page. Verify that color
scheme and wallpaper previews retain their actual colors, text and icons
are sharp, and selection, scrolling, navigation and resizing work normally.
Look for shared surface diagnostics:

```sh
grep 'Abstract Union diagnostic:' /tmp/abstract-settings.log
```

Mode 6 remains available if a particular build has a regression. The
diagnostic intentionally uses exaggerated low-alpha values, not the saved
Dark/Light profiles. Standalone-mode 5 is unchanged.

Standard Qt Quick ComboBox fields use the same explicit-background rule,
including rounded fields. An open popup is enrolled only if it is an
ordinary in-scene popup with a recognized background. No native popup
window is forced to use alpha; separately rendered or custom dropdowns
may remain opaque. Image, map, framebuffer/RHI, 3D and web-rendered
subtrees are excluded from the new rules. The Date & Time map itself should
remain opaque, as should scheme previews and other actual content.

## Composed shared container surfaces (0.5.0 RPM release 9)

Mode 8 extends mode 7 only in System Settings. It recognizes consecutive
neutral page-sized backing rectangles before a KCM's actual content, a
neutral rectangle fully enclosing a shared scroll/grid/form container, and
explicit backgrounds of generic layout/form controls and standard
pane/stack controls. It tints rectangle colors without setting opacity on
the enclosing items. Image, map, preview/delegate and renderer exclusions
are preserved. Native QTabWidget pane frames enrolled by the shared host
also use a source-replacement fill. Standard Quick page-header classes
can use the same explicit-background rule.

The common System Settings native CustomTitle widget paints its own
Header palette color directly in paintEvent and reasserts it on palette
changes. It is intentionally not intercepted or given an opacity effect.
It and unsupported custom popup/rendering paths can remain opaque.

Close System Settings and launch:
```sh
ABSTRACT_UNION_DIAGNOSTIC=8 QT_STYLE_OVERRIDE=Abstract \
  QT_QUICK_CONTROLS_STYLE=org.kde.union UNION_STYLE_NAME=abstract-union-alpha \
  systemsettings 2>&1 | tee /tmp/abstract-settings.log
```

Check ordinary forms, nested lists/grids, preview selectors and native tab
panes. The images must remain unchanged, and text/forms must remain fully
interactive. Recheck Power Management, Wallpaper, Push Services,
Accessibility and Wi-Fi & Networking (no module-specific selector is used).
If there are remaining opaque regions, capture
`grep 'Abstract Union diagnostic:' /tmp/abstract-settings.log` after opening
those pages. Mode 7 remains available as a fallback. Discover, System
Monitor, titlebar and saved profile values are unchanged.

## Normal Kirigami profiles (0.5.0 RPM release 10)

The verified structural rules are no longer restricted to diagnostic launches.
Select **Abstract** as the application style, then open Abstract Settings >
Kirigami. Select Discover, System Monitor or System Settings and enable the
desired transparent regions for Dark and/or Light. Save and completely exit
and reopen each application normally. Saved values and the other profile are
not overwritten; a new System Settings profile starts with transparency off.

Abstract selects the installed Union Quick backend in these processes when
the respective profile is enabled and no explicit Quick Controls style has
been specified. It does not set a session-wide environment variable, change
the system's application style, or require the local abstract-union-alpha CSS.
An explicit diagnostic launch continues to use the original diagnostic
behavior (mode 5 or 8), so it remains useful for comparison.

The ordinary Quick backing uses profile-specific source-replacement layers
and recognizes the Union style-owned background item. The previously tested
Discover detail and ksysguard table rules share the diagnostic implementation.
System Settings uses the shared native/widget and embedded KCM container rules
from mode 8, including protected preview/map content. Its shared native
CustomTitle still paints its own palette, and unrecognized button, dropdown
popup and custom-rendered surfaces can stay opaque. No decoration/titlebar,
global color scheme or system QML files are changed. Restart System Settings
after changing profiles, including switching Dark/Light.

Validate with:
- No environment variables in the launch command.
- For each of the three applications, toggle the saved Page, Toolbar and
  Navigation switches separately, restart, and check opacity and blur.
- Check Discover application pages and System Monitor table rows, hover,
  selection, scrolling and headers.
- Check regular and native System Settings modules, Wi-Fi, preview grids,
  the time-zone map, and closed/open dropdowns.
- Switch to the Light profile and verify its saved values independently.
- Disable all transparency and restart to verify the original opaque path.

The managed-settings and managed-monitor smoke tests use the saved profile,
without ABSTRACT_UNION_DIAGNOSTIC. Real Union and Wayland compositor output
must still be checked on Fedora.

## Abstract Settings usability (0.5.0 RPM release 11)

- In the standalone settings and Application Style configuration, type and
  paste a valid opacity instead of using the spin arrows. Apply should enable
  immediately; clicking it must save the typed value without requiring Enter
  or a focus change first. Check that Enter in a numeric editor commits
  the value rather than closing the standalone dialog.
- Select each page, type a bulk opacity and press Override all. Every opacity
  on that page changes, including disabled regions; blur and transparency
  flags stay as they were. Other pages and the other profile are unchanged.
- Click Enable all on a mixed page; verify every region is enabled. Click
  again, verify all are disabled but the opacity and blur values are retained.
  Re-enable individual rows. Konsole's global inheritance remains separate.
- Change Dark values, switch to Light, make other changes and switch back.
  Verify both pending profiles, including Plasma, decoration and remembered
  bulk inputs; Apply, reopen and check persistence. Cancel must discard
  unapplied changes. Reset selected profile must not affect the other one.
- Verify old shared decoration flags remain effective until a Dark or Light
  titlebar setting is saved. Check independent titlebar transparency and blur.
- The offscreen config and profile smoke tests cover keyboard editing, dirty
  tracking, bulk scope, profile switching, persistence and titlebar migration.
  Restart affected clients after applying regional transparency changes.

## Direct numeric entry and full Kirigami opacity range (0.5.0 RPM release 12)

- In each application scope and both theme profiles, use Ctrl+A, type a value,
  then click Override all directly. Repeat by pasting a numeric value. Do
  not press Enter or use an arrow first. Verify the value is retained and
  every opacity on that page updates; Apply, reopen and check persistence.
- Test the Kirigami fields and bulk values at 0, 5, 15, 29 and 100 percent.
  Confirm the actual stored values and normal restarted applications, not
  just the sliders/labels. At 0%, protected graphics and text must remain
  visible; visible borders and control-state tint may remain. An opaque
  underlying surface can still limit the effective glass transparency.
- Test native System Settings zero-percent page/viewport backgrounds and
  sub-30-percent headers, including switching away and back. The new
  abstract-managed-settings-zero-smoke case exercises zero marker enrollment
  and restoration. The Widgets smoke test checks actual zero-alpha header
  painting, and the config/profile smoke tests exercise keyboard entry,
  paste, focus loss and low-value round trips in both modes.
- Other existing minimums (Dolphin, Qt Widgets, decoration) remain unchanged.

## Normal Union backend selection (0.5.0 RPM release 13)

On Fedora the previous release could leave qqc2desktopstyle active despite
the transparency profile. Setting only QT_QUICK_CONTROLS_STYLE after the
platform selected its default was insufficient. Abstract now explicitly
selects the installed Union module with QQuickStyle before Controls types
are registered, while retaining the process-local preference for KDE's
subsequent application initialization. Explicit environment selections,
disabled profiles, unsupported applications and absent Union installations
are not overridden.

- The new offscreen backend smoke cases simulate a preselected Basic
  backend and an installed QML style module. Verify the actual imported
  Button implementation, not just the style name. Test explicit Basic
  selection and disabled glass separately.
- Completely exit Discover and System Monitor. Enable the appropriate
  stored profile, restart normally, and check the loaded libraries
  with pidof and /proc/<pid>/maps. Expect Union-related libraries in the
  process instead of the qqc2desktopstyle implementation.
- Compare normally launched System Monitor and Discover with the earlier
  Union tests, including sidebars, headers, cards, tables and detail pages.
  No diagnostic alpha stylesheet is installed or selected by this patch.
  Real Union output must be verified on Fedora.

### Union native fills (Discover and System Monitor)

The managed launch derives a local Union style from the installed
`union/styles/breeze` package using the application's selected Dark/Light
opacity profile. An existing explicit `UNION_STYLE_NAME` is never overwritten.
The generated variant is selected within the application process, not through
desktop entries or a session-wide environment setting. Only normal-state
fill declarations of cards, group boxes, headers, persistent drawers and
scrollbars are edited. Borders, text, thumbnails, chart content, warning
colors and interactive state declarations are left intact. Structural
window/page backing and blur remain managed by Abstract. Native fills
source-over their structural backing, so they cannot make an already
opaque parent transparent. Scrollbar thumbs retain a minimum 30% fill alpha;
the input-fields setting controls scrollbar tint. Restart each application
after editing its profile, including switching between Dark and Light.

Generated variants are immutable, content-addressed directories under the
user's generic data path (`~/.local/share/union/styles/abstract-glass-*` by
default). Identical variants are reused; old variants are not automatically
deleted. Remove obsolete generated variants only when no applications are
using them. The system Breeze installation and selected global Union
style are never modified. If the style cannot be generated, the existing
managed glass rules continue to operate.

- `abstract-union-css-smoke` tests the background-only CSS transformation,
  state exclusions, profile disabling, style generation, and asset copying
  in an isolated data directory.
- On Fedora with Union installed, use Abstract Settings to set all Discover
  and System Monitor regions to 30%, Apply, then restart both applications
  normally. Check both drawers, Discover cards and detail pages, System
  Monitor Overview/Applications/Processes/edit mode, and internal
  horizontal/vertical scrollbars. Card outlines should remain visible at
  equal card/page opacity. Hover, selection, dragging, preview content,
  graphs and modal dialog readability must remain intact.
- Repeat with mixed opacities and with all regions disabled. Verify the
  other theme profile is preserved.

### Shared System Settings native fills and table toolbar

- System Settings now also uses an application-local Union CSS variant
  for ordinary supported controls, in addition to its mixed QWidget/QML
  surface rules. The Input fields region controls closed combo boxes,
  spin boxes, ordinary buttons and text fields where supported. Open
  popup backgrounds and deliberate preview content remain native.
- Check Device Actions, Display Configuration, Screen Edges and Quick
  Settings as examples of shared rules, not as special-cased modules.
  Confirm the Time Zone map, theme previews and wallpaper thumbnails
  remain readable and intact. Check hover, focus, selection and disabled
  states in both Dark and Light profiles.
- In System Monitor, enter and exit Edit Page repeatedly and inspect
  the Applications face toolbar and search field. The toolbar's
  explicit rectangle fill must be translucent while its separator and
  foreground remain intact. The managed monitor smoke fixture exercises
  a toolbar whose custom background contains a separator.
- Restart each application normally after Apply. No extra environment
  variables or system QML edits are needed.


### Shared toolbar, title and input-state refinements

- Ordinary text inputs in Discover now use the same Union input fill rules
  as System Monitor and System Settings, including focused fields. Native
  focus outlines, foregrounds, popups and selected item delegates are retained.
- Checked tool buttons retain a minimum 35% overlay tint so their selected
  state is visible, even at zero configured input opacity. Hover/pressed
  fills remain native. Check the process-tree toggle and search field in
  System Monitor; repeat with the Input fields region disabled.
- A neutral explicit toolbar background can contain anonymous edge separator
  rectangles as well as named separators. If a custom toolbar cannot be
  suppressed, don't force an opaque extra backing beneath its own fill.
  Check the nested Applications face in both Overview and Edit Page.
- Check standard native page titles (including Device Actions) with a
  separate header palette and on switching between native and Quick modules.
  Avoid changing stylesheet-owned or custom graphics surfaces.

### Mixed-framework titles and shared control indicators

- Check native framework page titles that overlap an embedded Quick view,
  and that hiding them restores their original backing. Device Actions is
  a representative real-world case; no module-name exceptions are used.
- Verify a table's immediately adjacent toolbar in a larger layout, where
  the bounded table-face search cannot reach it. In System Monitor, check
  Overview and Edit Page, including the toolbar separator and search field.
- With low Input fields opacity, check checkbox/radio indicator backgrounds,
  switch tracks, slider tracks and handles. The normal selected indicator
  and drag handle retain at least 35% overlay tint; checkmark/dot masks,
  slider fill and tick marks, borders, hover/pressed states, menu delegates
  and changed-value indicators keep their native appearance. Repeat with
  Input fields disabled and with different Dark/Light settings.


### Native module title role

- Recognize System Settings' shared CustomTitle for legacy QWidget KCMs.
  Verify Device Actions, any other native settings modules, palette changes,
  and switching to QML modules. The title must follow Toolbar opacity, not
  the page or text opacity; no module-specific selectors are introduced.
- The managed Settings fixture exercises CustomTitle with a distinct Header
  palette and a separate overlapping KPageView title.
