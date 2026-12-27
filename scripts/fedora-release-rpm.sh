#!/usr/bin/env bash
# Shared Fedora RPM compatibility policy. Source from a set -euo pipefail caller.
# Build and validate the entire binary package set before publishing any files.
fedora_release_build() {
    local release=$1 spec=$2 sources=$3 work=$4
    local use_package_cache=${5:-true}
    local config="fedora-${release}-x86_64"
    local srpmdir="$work/srpm-$release" rpmdir="$work/rpm-$release"
    local verifydir="$work/verify-$release"
    local unique="release-$(basename "$work")-$$"
    local rpmfile name ver rel arch label
    local -a srpms=() rpms=() labels=()
    # Allowlist the release repo even if the user's Mock defaults enable updates,
    # testing, COPRs or third-party repos. Do not restore an updated root or image.
    # Cache only the downloaded packages and repository metadata, never a
    # populated buildroot. Mock shares its download cache by the base Fedora
    # configuration while --uniqueext keeps build and verification roots apart.
    local cache_flag=--enable-plugin=yum_cache
    if [[ "$use_package_cache" == false ]]; then
        cache_flag=--disable-plugin=yum_cache
        echo "Package download cache: disabled for Fedora $release (--clean)"
    else
        echo "Package download cache: enabled for Fedora $release"
    fi
    local -a policy=(-r "$config" '--disablerepo=*' --enablerepo=fedora
        --disable-plugin=root_cache "$cache_flag" --no-bootstrap-image)
    local -a build=(mock "${policy[@]}" "--uniqueext=$unique-build")
    # Use the Fedora host package manager only to resolve/install in the isolated
    # target root; no bootstrap mount is needed for paths to local binary RPMs.
    local -a verify=(mock "${policy[@]}" "--uniqueext=$unique-verify" --no-bootstrap-chroot)
    mkdir -p "$srpmdir" "$rpmdir" "$verifydir"
    echo "Building $config using only the Fedora release repository"
    "${build[@]}" --buildsrpm --spec "$spec" --sources "$sources" --resultdir "$srpmdir"
    srpms=("$srpmdir"/*.src.rpm)
    [[ ${#srpms[@]} -eq 1 && -f "${srpms[0]}" ]] || {
        echo "Expected exactly one SRPM for $config" >&2; return 1;
    }
    "${build[@]}" --rebuild "${srpms[0]}" --resultdir "$rpmdir"
    for rpmfile in "$rpmdir"/*.rpm; do
        [[ -f "$rpmfile" ]] || continue
        case "$rpmfile" in *.src.rpm|*.nosrc.rpm|*-debuginfo-*|*-debugsource-*) continue;; esac
        # Inspect actual RPM headers, not only the filename.
        read -r name ver rel arch < <(rpm -qp --qf '%{NAME} %{VERSION} %{RELEASE} %{ARCH}\n' "$rpmfile")
        if [[ "$rel" != *".fc$release" || ( "$arch" != x86_64 && "$arch" != noarch ) ]]; then
            echo "Wrong Fedora release or architecture: $name-$ver-$rel.$arch" >&2; return 1
        fi
        label="$name-$ver-$rel.$arch"
        # Accept only RPM-safe label characters before passing to the shell.
        [[ "$label" =~ ^[a-zA-Z0-9._+~^:-]+$ ]] || {
            echo "Unexpected RPM label: $label" >&2; return 1;
        }
        rpms+=("$rpmfile")
        labels+=("$label")
    done
    ((${#rpms[@]}>0)) || { echo "No binary RPMs produced for $config" >&2; return 1; }
    # Keep the actual ELF-generated Requires, including symbol versions, for audit.
    for rpmfile in "${rpms[@]}"; do
        rpm -qpR "$rpmfile" > "$verifydir/$(basename "$rpmfile").requires.txt"
    done
    echo "Verifying all ${#rpms[@]} RPMs in a fresh release-only $config root"
    "${verify[@]}" --init --resultdir "$verifydir"
    # A real DNF transaction is needed: sibling RPMs must be available together,
    # and every automatically generated ELF ABI requirement must resolve.
    "${verify[@]}" --install "${rpms[@]}" 2>&1 | tee "$verifydir/install.log"
    # Confirm even locally supplied packages were not silently skipped.
    "${verify[@]}" --chroot "rpm -q -- ${labels[*]}" 2>&1 | tee "$verifydir/installed.log"
    "${verify[@]}" --clean
    "${build[@]}" --clean
    # Stage only verified binaries. The caller publishes after all targets pass.
    mkdir -p "$work/verified"
    cp -v -- "${rpms[@]}" "$work/verified/"
}
