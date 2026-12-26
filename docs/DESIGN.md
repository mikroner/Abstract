# Abstract 0.5.0 — approved design baseline

This file is the design authority; image mockups are not normative.

## Application style
- Push buttons A Modern Subtle; tool buttons A4 Filled Subtle (not A3).
- Tabs A2 Soft Raised: a continuous flat strip, only the selected tab raised and joined to the pane. Regular labels, no accent stripe.
- Inputs and combos A4 Filled Subtle. One surface for an editable combo with its text editor and icon; KUrlNavigator owns its shared frame.
- Check/radio A3 Filled Subtle; accent for selected.
- Scrollbars A1 Modern Subtle, 12px extent, 30px minimum thumb, neutral, always visible when scrollable.
- Sliders/progress A4 Filled Subtle, 18px thumb, 6px slider track, 8px progress track.
- Menus, toolbar/menu bars, tree/list/table views and tooltips A4 Filled Subtle.
- Splitters A4 Grip Handle (8px interaction area, thin visible line).
- 6px corners, 1px ordinary borders where required, 30px minimum control height, 28px minimum menu height.
- Native system fonts, original Breeze icons, no gradients. Keyboard focus must remain visible.
- Titlebar, menu bar and toolbars share the exact opaque header color in each focus state.
  No horizontal divider at their boundary. Normal tool-button fill is a 3% blend toward neutral
  text, 6px radius, no permanent outline and 4px toolbar spacing. Native menu geometry and
  interaction remain, with one trailing menu indicator and one label/symbol.

## KWin decoration
A4.1 Subtle Raised title bar with upper highlight only, no lower relief/separator, 32px base height;
A4 Filled Subtle controls: 23.4px painted square / 5.4px radius, 26px original hit target,
3% normal fill toward the neutral text color, red close only on hover/press;
A4 Combined Subtle active/inactive focus; A4 Balanced Rounded 6px corners / 1px neutral frame;
A3 Defined Elevation shadow: active 18px falloff, 5px down, 38%; inactive 12px / 3px / 19%.
A1 Seamless maximized and tiled windows: flat titlebar, square corners, no border or shadow.
Titlebar opaque by default; Plasma panels and popups retain their existing blur.
The old explicit titlebar blur opt-in remains available but is not part of this design.

## Pure Neutral palette
| Role | Light active | Light inactive | Dark active | Dark inactive |
|---|---|---|---|---|
| Window | #EDEDED | #E1E1E1 | #252525 | #454545 |
| Content | #FFFFFF | #F3F3F3 | #1C1C1C | #3C3C3C |
| Alternate content | #F7F7F7 | #EBEBEB | #222222 | #424242 |
| Header / elevated | #DEDEDE | #D2D2D2 | #353535 | #555555 |
| Border reference | #BDBDBD | #B1B1B1 | #505050 | #707070 |
| Normal text | #262626 | #A0A0A0 | #EDEDED | #B8B8B8 |
| Secondary text | #626262 | #A0A0A0 | #B5B5B5 | #B8B8B8 |

Inactive Light surfaces are 12 RGB levels darker; inactive Dark surfaces are 32 levels lighter.
All theme-controlled text roles use one inactive grey, including normal, secondary,
placeholder and selected text. Inactive selections retain a muted blue tint (#D5E4ED Light,
#49616F Dark) rather than the saturated active selection. Link and semantic foreground colors also use the inactive grey; active semantic colors remain distinct.
The active and inactive Header color sets explicitly match the corresponding WM title bar colors.
For Plasma 6.7+ both palettes specify zero TintFactor and disable accent-colored titlebars
to prevent ColorsApplicator from substituting the active Window palette for inactive Header.
Use the accent from the current color scheme; custom/wallpaper accents may override WM colors.
Disabled controls retain the separately defined disabled state; applications that draw their own
explicit colors may not obey the theme. The approved inactive light text is intentionally low
contrast. The native Qt style additionally supplies exact inactive palette roles for matching
Abstract palettes, and KDE's explicit nested Inactive color sets serve other KDE components.

Default accent is a contrast-conscious blue, adjustable in KDE. Base greys are strictly neutral.

## Plasma
A1.1 Modern Flat Blurred panel (80% light / 75% dark); A6 task manager (neutral running line,
accent focused line plus neutral fill); A6 Combined Kickoff; A5 Combined tray, notifications,
calendar (70%/65% frosted neutral outer); A6 Borderless desktop widgets and OSD; A3 Filled
Subtle opaque desktop tooltips. Native Breeze icon themes, tray icons, SDDM and splash unchanged.
Applets with own rendering may require dedicated QML treatment. Usual KDE settings must remain usable.

## Version 0.1.6 status
Source alpha. This is not a full upstream Breeze fork: the QStyle wraps the installed Breeze
style via QProxyStyle, retaining its original behavior where not overridden. Native KDecoration3
frame uses the public API rather than vendored Breeze C++ source. Data assets use the documented
Plasma SVG naming contract. This isolates initial work and avoids altering installed Breeze.
The dedicated config GUI/global theme, Qt Quick parity, exact animations/selection geometry,
live compositor reconfiguration and fine-grained Plasma applet treatments are follow-up work.

## Version 0.2.0 transparency configuration

The native settings application generates per-user Plasma styles from the
installed assets. Individual surface opacity is available for panels, shared
dialog backgrounds, tooltips and the dedicated OSD asset. Plasma blur is
style-wide; separate Kickoff blur from tray popup blur is not possible with
these shared assets alone. The original styles and color schemes remain
unchanged. Titlebar opacity and blur are optional and independently adjustable.
Regional application client translucency is deferred pending Qt Widgets and
Kirigami surface/blur implementation and live Wayland validation.

## Version 0.2.1 settings integration

Expose the existing settings through Plasma's native Application Style
configuration plugin interface, using one shared Qt Widgets editor for the
standalone application and KDE dialog. Pending edits to both Plasma modes
and decoration are kept until save; activating a custom Plasma style is
an explicit selection. Application-client transparency remains unchanged.

## Version 0.2.2 packaging and refresh

A single native RPM owns all Abstract components and replaces the old split
packages via versioned Obsoletes and compatibility Provides. Old artifacts
for successful targets are archived outside install globs. Existing KWin
decorations share a debounced configuration-file watcher that re-arms after
atomic replacement; Plasma generated asset versions distinguish settings,
and the active custom style is reselected through the original style to
request refresh. No forced restart of the shell or compositor.

## Version 0.3.0 Dolphin client surfaces (experimental)

Only Dolphin using the Abstract widget style is affected. Per-region
transparency, opacity and blur are stored in Abstract/dolphin.ini; defaults
remain opaque. The style requests an alpha-capable native surface before
creation, explicitly replaces background alpha on each supported widget,
and passes a clipped union of blurred rectangles to KWindowEffects.
The file view is a nested QGraphicsView viewport; the Places/Folders views
are item-view viewports inside Dolphin docks. Existing menu/toolbar painting
retains its active/inactive colors. Controls, selection, text and icons
are not globally faded. Floating docks, terminal emulators, app-provided
custom backgrounds, dialogs and other apps remain outside this first pass.
Dolphin must restart when changing the options because window alpha format
is chosen before mapping. Native compositor/visual verification is pending.

## Version 0.3.1 Dolphin surface continuity

Dolphin uses the main window's Window palette role as the common sidebar,
file view and selected-tab color; the Places viewport's transparent brush
is not itself a usable tint. The regular tab strip is slightly darker.
The Qt dock-area separator is one logical pixel and darker than the pane.
On translucent toolbars, paint button tint using SourceOver: 4.5% normal,
15% hover, 22% pressed, 25% checked, 1.5% disabled (using the active or
inactive foreground color); retain the original opaque toolbar styling.
The regions' independent opacity and blur choices remain independent.

## Version 0.3.2 Dolphin separators

The tab-to-file-view edge has no drawn seam; its overlap pixel uses the pane
color. The sidebar retains a one-logical-pixel neutral separator with
reduced contrast (darkening factors 128 in dark palettes and 115 in light
palettes). Independent regional opacity and blur settings remain unchanged.

## Version 0.3.3 glass edges and decoration buttons

Dolphin document-mode tab pages meet the actual tab bar bounds without the
inherited Breeze contents margin. The pane-facing pixel uses Files opacity.
The dock divider uses the mean of Sidebar and Files opacity. Titlebar buttons
use the shared adaptive foreground tints when translucent; close hover/press
uses red at 65/80% alpha, opaque titlebars retain legacy appearance.

## Version 0.3.4 Konsole menu activation

Konsole menubars derive their header background and foreground from the
main toolbar (or owner palette if there is no visible toolbar). The window
and menu event filters request repaint on activation and palette changes.
No Konsole preferences, shared color scheme or Dolphin settings are changed.

## Version 0.3.5 adaptive scrollbars

Replace the second rounded track with a flat viewport-matched background,
paint one rounded neutral thumb with source-over alpha tint (28/38/48/15%
normal/hover/pressed/disabled), preserve native geometry and interactions.
Applies to all Abstract-style scrollbars. Dolphin scroll areas, scrollbar
containers and corners share the corresponding pane opacity/blur.

## Version 0.3.6 Dolphin details glass

Override only AlternateBase in the enrolled file-view graphics view and
scene; use low-alpha foreground tints instead of opaque custom row fills.
Restore original brushes on style removal. Header sections, padding and thin
seam use the file pane opacity with neutral contrast and normal sorting.


## Version 0.3.7 Dolphin glass controls

Search, filter and selection mode bars have independently configurable alpha and blur.
Missing keys inherit the file view settings during migration; explicitly saved
settings (and Restore Defaults) override the inheritance. Popup dropdowns use
the popup menu settings when their native window is created with alpha.
Within enabled regions the child widget paint path uses low-alpha adaptive
foreground/accent overlays, rather than reducing widget opacity or dimming
icons and labels. Hover, selection and focus must remain distinguishable.
Custom-painted widgets such as KCapacityBar, application alerts, previews and
terminal content may require a separate integration.


## Version 0.4.0 shared Qt Widgets glass

The original Dolphin region engine is now called WidgetGlass. It retains
Dolphin's settings, layout refinements and graphics-view integration. The
new opt-in global chrome settings cover standard menu bars, toolbars, tabs,
status bars, plain docked item views, and owned menu/combo popups in Konsole,
Kate, KWrite, Ark, Okular, Gwenview and KCalc, when a QMainWindow is present.
The Konsole search bar is an additional recognized surface. Unsupported
application types and custom content are not enrolled.

Qt Widgets settings are separate from Plasma, decorations and Dolphin.
The Konsole override is optional; otherwise it inherits global values.
Konsole's main native surface and blur request remain owned by Konsole
and the selected terminal profile. Only owned popup windows have
independent Abstract blur. Terminal colors, scrollbars, native alpha,
documents, editors and images are not replaced by this integration.
New settings default to opaque. Existing native-alpha main windows in
other supported applications are left alone.

## Version 0.4.1 native themes and resize fixes

Two appearance-only Global Themes select the Light or Dark palette and
the corresponding stable Custom Plasma style ID, plus Abstract widget style
and native decoration. RPM-installed pristine fallback styles make these
IDs available before user customization; user-local variants override them.
Do not bundle or impose a desktop layout, wallpaper, icon theme, font,
login screen or splash screen. The decoration's resize-only margins are
three logical pixels, independent of the visual shadow. Dolphin's existing
one-pixel dock separator uses the actual Qt extended-splitter mask for
painting and blur, preserving the wider resize hit target.

## Version 0.4.2 opt-in Kirigami glass and Plasma overlays

Discover and System Monitor have separate Quick regional settings. Reserve
alpha before the native application window is created; a single backdrop
uses source composition and a final region-based blur mask. Adopt only
recognised flat neutral structural backgrounds; application content and
foregrounds remain native. No global scene opacity, private Qt ABI, QML file
replacement, app launcher changes or System Settings QQuickWidget workaround.

Kickoff search, button, selection, tab and task states use low-alpha neutral
tints instead of opaque blocks; add native heading/footer, toolbar and menu
item overlays. Actual panel/popup transparency, blur masks and Breeze icons
remain unchanged.


## Version 0.5.0

Incremental change: preserve the Qt Widgets rendering, active/inactive colors,
window decoration geometry and Plasma design. Separate client settings by
Dark/Light with legacy-value fallback and an independent selected-profile reset.
Use the opacity defaults in README; keep existing enable switches.
Keep titlebar transparency explicitly user-controlled. Add a compensating
SourceOver path only to known neutral Kirigami control backgrounds and to
the optional Dolphin alternating row override. Avoid patching application QML.
Use session-only KWin synchronization rather than replacing the compositor.
