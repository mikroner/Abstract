# Changelog

Abstract is currently in development preview. Packaging releases distinguish
incremental builds of the same upstream version (for example, 0.5.0-19).

## Unreleased — GitHub publication preparation

- Document current installation, configuration, compatibility and known limitations.
- Add source archive creation, contributor and release guidance, issue/PR
  templates and validation workflows.
- No changes to theme rendering, default values or saved profiles.

## 0.5.0 series

The main changes are independent Dark/Light settings, integrated native Union
handling for Discover, System Monitor and System Settings, and a more usable
settings editor. Release 19 sets the default opacity to 45% (panel 25%) and blur
strength to 65% for both profiles. Some native/custom surfaces remain opaque.

### 0.5.0-20 — Dec 26 2026

- Recognize installed Abstract-compatible KDE color schemes by a shared naming
  convention and their actual palette roles, including custom color variants.
- Read header and inactive colors from the selected scheme, rather than adding
  hardcoded RGB presets for Discover, System Monitor or native widgets.
- Share the existing independent Dark/Light opacity and KWin blur profiles.
- Preserve custom background protections and existing neutral assets/defaults.
- Decode KDE RGB/RGBA entries through ConfigCore without relying on optional
  GUI color-conversion registration; keep all native regression tests enabled.

### 0.5.0-19 — Dec 25 2026

- Default both profiles to 45% opacity, with 25% Plasma panels and 65% KWin blur strength
- Update pristine Plasma assets and preserve saved profile values

### 0.5.0-18 — Dec 20 2026

- Recognize the shared native System Settings CustomTitle header

### 0.5.0-17 — Dec 20 2026

- Cover adjacent table toolbars, mixed native page titles and shared checkable/slider fills

### 0.5.0-16 — Dec 20 2026

- Cover shared text inputs and checked tool buttons; remove opaque toolbar fallback and handle native page titles

### 0.5.0-15 — Dec 20 2026

- Extend native Union control fills to System Settings and table action fields

### 0.5.0-14 — Dec 20 2026

- Derive native Union background-only glass rules from saved profiles; retain card outlines and cover headers, drawers and scrollbars

### 0.5.0-13 — Dec 20 2026

- Select Union explicitly before QML registration instead of relying on a late environment change

### 0.5.0-12 — Dec 20 2026

- Replace numeric spin boxes with direct-entry fields and support 0–100 percent Kirigami opacity

### 0.5.0-11 — Dec 20 2026

- Add profile-specific page-wide enable and opacity overrides, robust text entry and independent titlebar flags

### 0.5.0-10 — Dec 20 2026

- Integrate verified mixed Qt Quick/widget surface rules with persistent Kirigami profiles

### 0.5.0-9 — Dec 20 2026

- Extend shared KCM rules to stacked fills, view wrappers, generic forms and native tab frames

### 0.5.0-8 — Dec 20 2026

- Handle shared KCM framework view fills and inline view headers in mode 7

### 0.5.0-7 — Dec 20 2026

- Add isolated native QWidget KCM glass diagnostic in System Settings

### 0.5.0-6 — Dec 20 2026

- Add opt-in Union table chrome and embedded System Settings alpha diagnostic

### 0.5.0-5 — Dec 20 2026

- Adjust verified Discover banner color and discover late-loaded ksysguard table controls

### 0.5.0-4 — Dec 20 2026

- Add opt-in ksysguard table background and detail-page banner diagnostics

### 0.5.0-3 — Dec 20 2026

- Add opt-in hybrid diagnostic to clear verified opaque page backgrounds behind Union

### 0.5.0-2 — Dec 20 2026

- Add opt-in standalone Union alpha/blur diagnostic without native QuickGlass backing

### 0.5.0-1 — Dec 20 2026

- Independent Dark and Light client opacity profiles and KWin blur strength
- Extend Kirigami background recognition and refresh managed Plasma styles


## Earlier releases

### 0.4.2-1 — Dec 20 2026

- Add opt-in regional Qt Quick glass for Discover and Plasma System Monitor
- Blend Plasma applet control backgrounds with their frosted popup backing

### 0.4.1-1 — Dec 20 2026

- Provide native Light and Dark Global Themes with configurable Plasma-style fallbacks
- Paint and blur Dolphin's actual masked one-pixel dock separators

### 0.4.0-1 — Dec 20 2026

- Generalize client glass to supported Qt Widgets chrome with a Konsole override and preserved native profile blur

### 0.3.7-1 — Dec 19 2026

- Add independently configurable search, filter and selection mode glass and adaptive controls

### 0.3.6-1 — Dec 19 2026

- Blend Dolphin detail-view alternating rows and column header with file glass

### 0.3.5-1 — Dec 19 2026

- Flatten scrollbar tracks across Qt applications and blend thumbs and Dolphin gutters with glass

### 0.3.4-1 — Dec 19 2026

- Synchronize Konsole menu palette with its main toolbar and repaint on activation

### 0.3.3-1 — Dec 19 2026

- Eliminate Dolphin document-mode tab margins and blend dock and titlebar controls with glass

### 0.3.2-1 — Dec 19 2026

- Remove Dolphin tab-to-file-view seam and soften the sidebar divider

### 0.3.1-1 — Dec 19 2026

- Blend Dolphin toolbar buttons and unify pane and selected-tab colors

### 0.3.0-1 — Dec 19 2026

- Add opt-in regional Dolphin transparency and blur with a native settings tab

### 0.2.2-1 — Dec 19 2026

- Merge all components into one RPM and obsolete legacy split packages

### 0.2.1-1 — Dec 19 2026

- Integrate Abstract settings with the native Plasma Application Style dialog

### 0.2.0-1 — Dec 19 2026

- Add native settings for Plasma surfaces and optional titlebar transparency

### 0.1.6-1 — Dec 19 2026

- Paint Qt menu bars using their real top-level window activation state

### 0.1.5-1 — Dec 19 2026

- Preserve explicit inactive headers when Plasma applies Abstract color schemes

### 0.1.4-1 — Dec 19 2026

- Build and verify all binary RPMs in separate release-only Fedora roots

### 0.1.3-1 — Dec 19 2026

- Enforce matching active/inactive headers for Qt Quick and mute inactive foreground roles

### 0.1.2-1 — Dec 19 2026

- Connected tabs, single-surface editable controls and brighter inactive Dark palette

### 0.1.1-1 — Dec 19 2026

- Unified opaque headers, subtle buttons and exact inactive palettes

### 0.1.0-1 — Dec 19 2026

- Initial experimental source release
