#!/usr/bin/env bash
# Install only data files into the current user's home. Does not activate the theme.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
install -d "$data/color-schemes" "$data/plasma/desktoptheme" "$data/plasma/look-and-feel"
install -m 644 "$root"/assets/colors/*.colors "$data/color-schemes/"
for t in Abstract-Light Abstract-Dark; do
  mkdir -p "$data/plasma/desktoptheme/$t"
  cp -a "$root/assets/plasma/$t/." "$data/plasma/desktoptheme/$t/"
done
# Do not replace a saved custom variant; only refresh a pristine fallback
# created by this installer. The native Settings generator replaces it later.
for mode in Light Dark; do
  t="Abstract-$mode-Custom"
  dest="$data/plasma/desktoptheme/$t"
  if [[ ! -L "$dest" ]] && { [[ ! -e "$dest" ]] || [[ -f "$dest/.abstract-fallback" && "$(cat "$dest/.abstract-fallback")" == AbstractDefaultFallback ]]; }; then
    mkdir -p "$dest"
    cp -a "$root/assets/plasma/$t/." "$dest/"
  fi
done
for t in org.abstract.light org.abstract.dark; do
  mkdir -p "$data/plasma/look-and-feel/$t"
  cp -a "$root/assets/look-and-feel/$t/." "$data/plasma/look-and-feel/$t/"
done
echo 'Installed Abstract data assets. Select the Global Theme or components in System Settings.'
