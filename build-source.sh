#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Produce a source-only archive from the checked-in tree, not the working directory.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
cd "$root"
command -v git >/dev/null || { echo "Git is required to create a source release." >&2; exit 1; }
top="$(git rev-parse --show-toplevel 2>/dev/null)" || {
    echo "Initialize the Abstract Git repository and commit the source first." >&2; exit 1;
}
[[ "$(cd "$top" && pwd -P)" == "$root" ]] || {
    echo "This script must be in the root of the Abstract Git repository." >&2; exit 1;
}
if [[ -n "$(git status --porcelain --untracked-files=normal)" ]]; then
    echo "Commit the intended source changes (or remove unrelated untracked files) before creating the archive." >&2
    exit 1
fi
version=$(awk '/^Version:/ {print $2; exit}' packaging/abstract.spec)
release=$(awk '/^Release:/ {sub(/%.*/, "", $2); print $2; exit}' packaging/abstract.spec)
[[ "$version" =~ ^[0-9][a-zA-Z0-9._+-]*$ && "$release" =~ ^[0-9]+$ ]] || {
    echo "Invalid version/release in packaging/abstract.spec." >&2; exit 1;
}
mkdir -p Dists
filename="Abstract-$version-$release-source.tar.gz"
tmp=$(mktemp "Dists/.source-XXXXXXXX")
trap 'rm -f -- "$tmp"' EXIT
git archive --format=tar --prefix="Abstract-$version/" HEAD | gzip -n > "$tmp"
# mktemp creates mode 0600; make the completed source archive normally readable.
chmod 644 "$tmp"
mv -f -- "$tmp" "Dists/$filename"
(cd Dists && sha256sum "$filename" > "$filename.sha256")
printf '%s\n' "Dists/$filename" "Dists/$filename.sha256"
