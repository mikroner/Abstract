#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
version=0.5.0
for tool in mock rpm; do
    command -v "$tool" >/dev/null || {
        echo "Install mock and rpm and configure mock group access first." >&2; exit 1;
    }
done
source "$root/scripts/fedora-release-rpm.sh"
releases=()
use_package_cache=true
for arg in "$@"; do
    case "$arg" in
      44|45) [[ " ${releases[*]} " == *" $arg "* ]] || releases+=("$arg");;
      --clean) use_package_cache=false ;; # Ignore the download cache for this invocation.
      --release-repos) ;; # Compatibility with older invocations; now mandatory.
      *) echo "Usage: $0 [44] [45] [--clean] [--release-repos]" >&2; exit 2;;
    esac
done
(("${#releases[@]}")) || releases=(44 45)
work="$(mktemp -d)"
trap 'echo "Build logs, source and verification RPMs: $work"' EXIT
mkdir -p "$work/Abstract-$version" "$work/sources"
tar -C "$root" --exclude=.git --exclude=Dists --exclude=build --exclude='build-*' --exclude=__pycache__ -cf - . |
    tar -C "$work/Abstract-$version" -xf -
tar -C "$work" -czf "$work/sources/Abstract-$version.tar.gz" "Abstract-$version"
shopt -s nullglob
verified=()
for release in "${releases[@]}"; do
    fedora_release_build "$release" "$root/packaging/abstract.spec" "$work/sources" "$work" "$use_package_cache"
    # Exactly one non-debug binary per release, and it must be the monolithic RPM.
    matches=("$work/verified/"*.fc"$release".*.rpm)
    (("${#matches[@]}" == 1)) || {
        echo "Expected exactly one binary RPM for Fedora $release" >&2; exit 1;
    }
    package="${matches[0]}"
    read -r name ver rel arch < <(rpm -qp --qf '%{NAME} %{VERSION} %{RELEASE} %{ARCH}\n' "$package")
    [[ "$name" == abstract && "$ver" == "$version" && "$arch" == x86_64 ]] || {
        echo "Unexpected binary package: $name-$ver-$rel.$arch" >&2; exit 1;
    }
    # Verify the actual migration metadata, rather than trusting spec text.
    obsoletes=$(rpm -qp --obsoletes "$package")
    provides=$(rpm -qp --provides "$package")
    for old in abstract-style abstract-decoration abstract-theme; do
        grep -Fxq "$old < 0.2.2" <<< "$obsoletes" || {
            echo "Missing legacy Obsoletes: $old" >&2; exit 1;
        }
        grep -Fxq "$old = $ver-$rel" <<< "$provides" || {
            echo "Missing legacy Provides: $old" >&2; exit 1;
        }
    done
    files=$(rpm -qpl "$package")
    for path in \
        /usr/lib64/qt6/plugins/styles/libabstractstyle.so \
        /usr/lib64/qt6/plugins/kstyle_config/abstractstyleconfig.so \
        /usr/lib64/qt6/plugins/org.kde.kdecoration3/org.kde.abstract.so \
        /usr/bin/abstract-settings \
        /usr/bin/abstract-gallery \
        /usr/libexec/abstract-transparency \
        /usr/share/applications/abstract-settings.desktop \
        /usr/share/kstyle/themes/abstract.themerc \
        /usr/share/color-schemes/AbstractLight.colors \
        /usr/share/color-schemes/AbstractDark.colors \
        /usr/share/plasma/desktoptheme/Abstract-Light/metadata.json \
        /usr/share/plasma/desktoptheme/Abstract-Dark/metadata.json \
        /usr/share/plasma/desktoptheme/Abstract-Light-Custom/metadata.json \
        /usr/share/plasma/desktoptheme/Abstract-Dark-Custom/metadata.json \
        /usr/share/plasma/look-and-feel/org.abstract.light/metadata.json \
        /usr/share/plasma/look-and-feel/org.abstract.light/contents/defaults \
        /usr/share/plasma/look-and-feel/org.abstract.dark/metadata.json \
        /usr/share/plasma/look-and-feel/org.abstract.dark/contents/defaults; do
        grep -Fxq "$path" <<< "$files" || {
            echo "Merged RPM is missing $path" >&2; exit 1;
        }
    done
    verified+=("$package")
done
# No newly produced RPMs reach Dists unless every requested target passed.
# Keep previous RPMs for rollback, but outside the top-level install glob.
mkdir -p "$root/Dists"
archive=""
for release in "${releases[@]}"; do
    for old in abstract abstract-style abstract-decoration abstract-theme; do
        for previous in "$root/Dists/$old-"[0-9]*.fc"$release".x86_64.rpm \
                        "$root/Dists/$old-"[0-9]*.fc"$release".noarch.rpm; do
            # Retain/rebuild the exact current filename without duplicating it.
            skip=false
            for package in "${verified[@]}"; do
                if [[ "${previous##*/}" == "${package##*/}" ]]; then skip=true; break; fi
            done
            "$skip" && continue
            if [[ -z "$archive" ]]; then
                mkdir -p "$root/Dists/archive"
                archive=$(mktemp -d "$root/Dists/archive/previous-XXXXXXXX")
            fi
            mv -v -- "$previous" "$archive/"
        done
    done
done
cp -v -- "${verified[@]}" "$root/Dists/"
