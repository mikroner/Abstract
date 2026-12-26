#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run in a disposable, unprivileged Fedora container, with /input mounted
# read-only and /output as a dedicated artifact directory.
# The separate native build-rpm.sh/Mock path remains the release authority.
set -euo pipefail
mode=${1:-}
release=${2:-}
[[ "$mode" == build || "$mode" == verify ]] || exit 2
[[ "$release" == 44 || "$release" == 45 ]] || exit 2
# shellcheck disable=SC1091
source /etc/os-release
[[ "$ID" == fedora && "$VERSION_ID" == "$release" && "$(uname -m)" == x86_64 ]] || {
    echo "Expected a Fedora $release x86_64 container." >&2; exit 1;
}
spec=/input/abstract.spec
version=$(awk '/^Version:/ {print $2; exit}' "$spec")
pkg_release=$(awk '/^Release:/ {sub(/%.*/, "", $2); print $2; exit}' "$spec")
[[ "$version" =~ ^[0-9][a-zA-Z0-9._+-]*$ && "$pkg_release" =~ ^[0-9]+$ ]]
expected="abstract-$version-$pkg_release.fc$release.x86_64"
dnf_cmd=(dnf -y '--disablerepo=*' --enablerepo=fedora)
if [[ "$mode" == build ]]; then
    "${dnf_cmd[@]}" install rpm-build redhat-rpm-config dnf5-plugins tar gzip shadow-utils util-linux
    "${dnf_cmd[@]}" builddep "$spec"
    useradd --create-home --shell /bin/bash abstractbuild
    top=/home/abstractbuild/rpmbuild
    mkdir -p "$top"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}
    install -m 0644 "/input/Abstract-$version.tar.gz" "$top/SOURCES/"
    install -m 0644 "$spec" "$top/SPECS/abstract.spec"
    chown -R abstractbuild:abstractbuild "$top"
    # Run the entire spec, including its %check tests, as a non-root user.
    runuser -u abstractbuild -- rpmbuild -bb --define "_topdir $top" "$top/SPECS/abstract.spec"
    shopt -s nullglob
    packages=()
    for package in "$top"/RPMS/*/*.rpm; do
        case "$package" in *-debuginfo-*|*-debugsource-*) continue;; esac
        packages+=("$package")
    done
    [[ ${#packages[@]} == 1 && "${packages[0]##*/}" == "$expected.rpm" ]] || {
        echo "Expected exactly one monolithic binary RPM for Fedora $release." >&2; exit 1;
    }
    label=$(rpm -qp --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}' "${packages[0]}")
    [[ "$label" == "$expected" ]]
    cp -- "${packages[0]}" /output/
    rpm -qpR "/output/$expected.rpm" > "/output/$expected.requires.txt"
else
    # Fresh container, no build dependencies or other Abstract installation.
    "${dnf_cmd[@]}" install "/output/$expected.rpm"
    label=$(rpm -q --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}' abstract)
    [[ "$label" == "$expected" ]]
    for path in \
        /usr/bin/abstract-settings \
        /usr/bin/abstract-profile-sync \
        /usr/lib64/qt6/plugins/styles/libabstractstyle.so \
        /usr/lib64/qt6/plugins/kstyle_config/abstractstyleconfig.so \
        /usr/lib64/qt6/plugins/org.kde.kdecoration3/org.kde.abstract.so \
        /etc/xdg/autostart/abstract-profile-sync.desktop; do
        test -f "$path"
    done
    rpm -q abstract
fi
