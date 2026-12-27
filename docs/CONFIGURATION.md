# Configuration and troubleshooting

The native edition requires Abstract as the active Application Style and a
matching Abstract color scheme. Use the same profile when editing opacity
and when testing an application.

## Appearance profiles

Abstract Dark and Light are independent. Switch the selected profile in
Abstract Settings to edit the corresponding values. All pages have an editable
bulk override and a page-level master switch (window decoration has its own
transparency switch). Using Override all changes only that page's opacity
values, including disabled rows; it does not change blur or enable switches.
Plasma's KWin blur-strength setting is independent.

| Scope | Opacity range |
| --- | ---: |
| Plasma and Kirigami | 0–100% |
| Window decoration | 45–100% |
| Dolphin and Qt Widgets | 30–100% |

Reset selected profile resets all pages in the selected mode, including their
enable/blur defaults. Defaults resets both modes. Apply/OK commits pending
changes; Cancel discards unsaved edits. The defaults are 45% opacity except
the Plasma panel (25%), and 65% KWin blur strength. Experimental client and
titlebar transparency remains off unless enabled.

Plasma's panel/popup backgrounds use a shared blur setting. The tooltip is
opaque by default until its transparency is enabled. Some OSD implementations
use other assets. A solid panel setting overrides translucency.
KWin's 15-step blur scale maps 65% to step 10. Abstract's session helper sets
the chosen global strength only while an Abstract color scheme is active and
restores the previous value on leaving Abstract if it was not manually changed.
It does not automatically enable KWin's global blur effect.

## Custom color schemes

Starting with native release 0.5.0-20, additional compatible KDE color schemes
work without a new RPM or a source-code change for every variant. They share
the existing independent Dark and Light opacity and blur profiles.

### Required naming convention

The color scheme ID must follow one of these patterns:

- `Abstract<Name>Dark` — uses the Dark transparency profile.
- `Abstract<Name>Light` — uses the Light transparency profile.

The optional variant name may use letters, digits, hyphens or underscores.
The filename without `.colors`, the file's `[General] ColorScheme` value,
and the ID selected by KDE must agree. The display name is independent and
may contain spaces. For example, a file named `AbstractRedDark.colors`
should contain the following entries in its existing General section:

```ini
[General]
Name=Abstract Red Dark
ColorScheme=AbstractRedDark
```

This is only the naming portion of a color scheme, not a complete file.
`AbstractRedLight.colors`, `AbstractGreenDark.colors` and other names
following the same convention also work; these examples need not be bundled.
A name such as `RedDark.colors` or `AbstractRed.colors` does not meet the
required convention.

### Create and activate a compatible scheme

1. Copy the installed `AbstractDark.colors` or `AbstractLight.colors`
   from `/usr/share/color-schemes/` to `~/.local/share/color-schemes/`,
   using your new filename.
2. Update the General entries and edit the palette colors. Retain the KDE
   Window, View, Button, Header and Selection color sets, and keep the
   corresponding inactive color sets and WM titlebar colors consistent.
   Abstract reads the scheme's own header and inactive colors. Missing
   inactive colors have derived fallbacks.
3. Select the scheme in **System Settings → Colors**. Keep Abstract as
   Application Style and window decoration.
4. In Abstract Settings, select the Dark or Light profile matching the
   filename suffix, enable the desired transparency regions, and apply.
5. Close and reopen Discover, System Monitor and other affected applications.
   Log out and back in if needed to reload the KWin decoration or helper.

If a newly created scheme is not recognized, check the selected KDE scheme ID:

```bash
kreadconfig6 --file kdeglobals --group General --key ColorScheme
```

For the example above, the expected result is `AbstractRedDark`. Check that
the matching file exists in your local or system color-schemes directory and
that its palette is the one actually applied. Abstract retains protections
for custom application palettes and backgrounds; a compatible ID alone does
not force every surface to become transparent.

Color schemes alone do not install or recolor separate Plasma SVG styles,
icons or Global Themes. The original Abstract Dark and Light schemes and
saved transparency values remain unchanged.

## Applying Plasma and application changes

Choose Abstract Dark/Light (Custom) in **Select on save** to generate and
activate an editable Plasma style. The native Global Themes select the
matching custom ID (a pristine installed fallback is used if no local
custom style exists). Generated copies live in the user's data directory.
No system QML module or installed KDE asset is overwritten. On login,
`abstract-profile-sync` refreshes older managed custom styles and synchronizes
blur strength. If an updated custom style appears stale, select it on save
again or switch to the original and back.

Close every window of each affected client and reopen normally after changing
its regional settings. Normal supported Kirigami launches need no command-line
environment hooks; the style selects the installed Union backend when
appropriate. An explicitly forced Quick Controls style can prevent that.
Unrecognized/custom surfaces may remain opaque.

Dolphin's sidebar, file view and selected tabs are most visually continuous
with matching opacity and blur. The independent settings remain available.
For Konsole, configure terminal opacity and main-window blur in Konsole's
own profile, not in Abstract. Abstract's optional override only affects
supported chrome and popups.

## Upgrade notes

- Saved independent profiles and legacy preference fallbacks are retained.
  If old settings should be replaced by factory defaults, select the profile,
  reset it and Apply. This also resets transparency/blur switches.
- Reapply an updated Abstract color scheme after upgrading (switch temporarily
  to Breeze if needed) so KDE copies the new palette groups.
- If you previously used the per-user asset installer, update those local asset
  copies as well; they can shadow system-installed assets.
- Fully restart applications after replacing the native style plugin. Log out
  and back in to load a new KWin decoration plugin.

## Where settings live

Paths below use the usual XDG defaults for the home directory.

| File | Purpose |
| --- | --- |
| `~/.config/Abstract/transparency.ini` | Plasma surface settings and KWin strength |
| `~/.config/Abstract/dolphin.ini` | Dolphin regions |
| `~/.config/Abstract/widgets.ini` | Qt Widgets and Konsole override |
| `~/.config/Abstract/kirigami.ini` | Kirigami app profiles |
| `~/.config/Abstract/opacity-overrides.ini` | Remembered bulk entry values |
| `~/.config/abstractdecorationrc` | Window decoration settings |
| `~/.config/Abstract/style.ini` | Additional Qt style settings |
| `~/.local/share/plasma/desktoptheme/Abstract-*-Custom/` | Generated local Plasma themes |

Normally edit these through Abstract Settings. Back up files before manual
editing, and do not share them publicly without checking for personal values.

The optional decoration geometry settings in `abstractdecorationrc` are:

```ini
[Decoration]
TitleHeight=32
CornerRadius=6
BorderWidth=1
Elevation=2
ActiveShadowOpacity=38
InactiveShadowOpacity=19
TitleAlignment=Center
```

The opacity and transparency keys are profile-specific (DarkOpacity,
LightOpacity, DarkTransparent, LightTransparent, DarkBlur, LightBlur).
Legacy unscoped transparency/blur flags are used only as fallback.
Rounded bottom client corners depend on the available KDecoration3 API.

Set `ScrollbarWidth=12` in the `[General]` group of
`~/.config/Abstract/style.ini` to customize the optional scrollbar width.
Restart the application after editing.

## When something is still opaque

Make sure the correct Abstract color scheme and native Application Style are
selected, the relevant region is enabled in the matching profile, and the client
was restarted. Confirm that KWin compositing and Blur are enabled. Verify
Plasma Union is installed if the problem involves the Qt Quick backend.
The Device Actions title header and some custom-painted controls are known
limitations; do not modify system QML or run permanent command-line hooks
to try to force them.

For developers, [testing](TESTING.md) contains detailed diagnostic and
regression steps. The [archived development notes](DEVELOPMENT-HISTORY.md)
preserve earlier design and troubleshooting discussions; the historical
commands are not the current installation procedure.

## Returning to Breeze

Choose Breeze in the Global Theme settings or select its color scheme,
Application Style, window decoration and Plasma style individually. Log out
and back in before removing native plugins. Refer to the
[distribution guide](DISTRIBUTION.md) for safe uninstall instructions.
