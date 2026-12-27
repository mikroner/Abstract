#!/usr/bin/env python3
"""Build Abstract as the current user; manage only explicitly installed files."""
# SPDX-License-Identifier: GPL-3.0-or-later
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shlex
import shutil
import stat
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
STATE = "var/lib/abstract-source"
MANIFEST = "install-manifest.json"
DEPENDENCIES = {
    "fedora": ("dnf", "install", "gcc-c++", "cmake", "ninja-build", "extra-cmake-modules",
               "qt6-qtbase-devel", "qt6-qtdeclarative-devel", "kf6-kcoreaddons-devel",
               "kf6-kwindowsystem-devel", "kf6-kconfig-devel", "kdecoration-devel", "plasma-breeze-qt6",
               "plasma-workspace", "python3"),
    "arch": ("pacman", "-S", "--needed", "base-devel", "cmake", "ninja", "extra-cmake-modules",
             "qt6-base", "qt6-declarative", "kcoreaddons", "kwindowsystem", "kconfig", "kdecoration",
             "breeze", "plasma-workspace", "python"),
    "debian": ("apt-get", "install", "build-essential", "cmake", "ninja-build", "extra-cmake-modules",
               "qt6-base-dev", "qt6-base-dev-tools", "qt6-declarative-dev", "libkf6coreaddons-dev",
               "libkf6windowsystem-dev", "libkf6config-dev", "libkdecorations3-dev", "kde-style-breeze",
               "plasma-workspace", "python3"),
}
def distro():
    data = {}
    try:
        for line in Path("/etc/os-release").read_text().splitlines():
            if "=" in line and not line.startswith("#"):
                key, value = line.split("=", 1)
                data[key] = value.strip("\"'")
    except OSError:
        pass
    ids = [data.get("ID", "")] + data.get("ID_LIKE", "").split()
    family = next((f for f in ids if f in DEPENDENCIES), None)
    if family is None and "ubuntu" in ids:
        family = "debian"
    return data.get("PRETTY_NAME", "Unknown Linux distribution"), family

def run(args, **kwargs):
    print("+", shlex.join(str(a) for a in args), flush=True)
    subprocess.run([str(a) for a in args], check=True, **kwargs)

def privileged(args):
    return ([] if os.geteuid() == 0 else ["sudo"]) + list(args)

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def allowed(path):
    """Fixed ownership scope, independent of distro libdir/multiarch layout."""
    p = PurePosixPath(path)
    if p.is_absolute() or ".." in p.parts or p.as_posix() != path:
        return False
    if path == "etc/xdg/autostart/abstract-profile-sync.desktop":
        return True
    if path in {"usr/bin/abstract-settings", "usr/bin/abstract-gallery",
                "usr/bin/abstract-profile-sync", "usr/share/kstyle/themes/abstract.themerc",
                "usr/share/applications/abstract-settings.desktop",
                "usr/share/color-schemes/AbstractDark.colors", "usr/share/color-schemes/AbstractLight.colors"}:
        return True
    if re.fullmatch(r"usr/(?:lib[^/]*/)*libexec/abstract-transparency", path):
        return True
    if re.fullmatch(r"usr/lib(?:64)?/(?:[^/]+/)*qt6/plugins/(?:styles/libabstractstyle\.so|kstyle_config/abstractstyleconfig\.so|org\.kde\.kdecoration3/org\.kde\.abstract\.so)", path):
        return True
    prefixes = ("usr/share/plasma/desktoptheme/Abstract-Light/",
                "usr/share/plasma/desktoptheme/Abstract-Dark/",
                "usr/share/plasma/desktoptheme/Abstract-Light-Custom/",
                "usr/share/plasma/desktoptheme/Abstract-Dark-Custom/",
                "usr/share/plasma/look-and-feel/org.abstract.light/",
                "usr/share/plasma/look-and-feel/org.abstract.dark/",
                "usr/share/doc/Abstract/")
    return any(path.startswith(prefix) for prefix in prefixes)

def checked_path(root, relative):
    if not allowed(relative):
        raise ValueError(f"Unexpected installation path: {relative}")
    path = root / relative
    # Refuse symlink redirection at the final file or any parent below root.
    if any(p.is_symlink() for p in (path, *path.parents) if p != root and root in p.parents):
        raise ValueError(f"Symlink in installation path: {path}")
    if path.exists() and not path.is_file():
        raise ValueError(f"Not a regular file: {path}")
    return path

def stage_files(stage):
    entries = {}
    for path in sorted(stage.rglob("*")):
        if path.is_symlink():
            raise ValueError(f"Symlink in staged installation: {path}")
        if path.is_dir():
            continue
        if not path.is_file():
            raise ValueError(f"Not a regular staged file: {path}")
        rel = path.relative_to(stage).as_posix()
        if not allowed(rel):
            raise ValueError(f"Unrecognized staged file: {rel}")
        entries[rel] = digest(path)
    essentials = {"abstract-settings", "abstract-gallery", "abstract-profile-sync",
                  "abstract-transparency", "abstract-profile-sync.desktop",
                  "libabstractstyle.so", "abstractstyleconfig.so", "org.kde.abstract.so",
                  "AbstractDark.colors", "AbstractLight.colors"}
    if not essentials <= {PurePosixPath(p).name for p in entries}:
        raise ValueError("Incomplete staged installation")
    return entries

def read_manifest(root):
    path = root / STATE / MANIFEST
    if path.is_symlink() or any(p.is_symlink() for p in path.parents if p != root and root in p.parents):
        raise ValueError("Symlink in installer state path")
    if not path.exists():
        return {}
    doc = json.loads(path.read_text())
    if doc.get("format") != 1 or not isinstance(doc.get("files"), dict):
        raise ValueError("Unrecognized Abstract manifest")
    files = doc["files"]
    for rel, sha in files.items():
        if not allowed(rel) or not isinstance(sha, str) or not re.fullmatch(r"[a-f0-9]{64}", sha):
            raise ValueError("Invalid manifest entry")
    return files

def copy_atomic(source, target, mode=None):
    target.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix=".abstract-", dir=target.parent)
    os.close(fd)
    tmp = Path(name)
    try:
        shutil.copyfile(source, tmp)
        os.chmod(tmp, mode if mode is not None else (0o755 if source.stat().st_mode & 0o111 else 0o644))
        os.replace(tmp, target)
    finally:
        tmp.unlink(missing_ok=True)

def write_manifest(root, entries):
    path = root / STATE / MANIFEST
    # read_manifest() has already verified the state path.
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix=".manifest-", dir=path.parent)
    try:
        with os.fdopen(fd, "w") as stream:
            json.dump({"format": 1, "files": entries}, stream, indent=2, sort_keys=True)
            stream.write("\n")
        os.chmod(name, 0o644)
        os.replace(name, path)
    finally:
        Path(name).unlink(missing_ok=True)

def apply_stage(stage, root=Path("/")):
    new = stage_files(stage)
    old = read_manifest(root)
    touched = sorted(set(new) | set(old))
    destinations = {rel: checked_path(root, rel) for rel in touched}
    for rel, dest in destinations.items():
        if dest.exists() and (rel not in old or digest(dest) != old[rel]):
            raise ValueError(f"Existing unmanaged or modified file: {dest}\n"
                             "Remove the distro-managed Abstract package first, or resolve the conflict manually.")
    with tempfile.TemporaryDirectory(prefix="abstract-rollback-") as backup_name:
        backup = Path(backup_name)
        modes = {}
        for rel, dest in destinations.items():
            if dest.exists():
                b = backup / rel
                b.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(dest, b)
                modes[rel] = stat.S_IMODE(dest.stat().st_mode)
        done = []
        try:
            for rel, dest in destinations.items():
                if rel in new:
                    copy_atomic(stage / rel, dest)
                    done.append(rel)
                elif dest.exists():
                    dest.unlink()
                    done.append(rel)
            write_manifest(root, new)
        except Exception:
            for rel in reversed(done):
                dest = destinations[rel]
                if rel in modes:
                    copy_atomic(backup / rel, dest, modes[rel])
                else:
                    dest.unlink(missing_ok=True)
            raise
    print(f"Installed {len(new)} files; existing user appearance settings were not changed.")

def remove_install(root=Path("/")):
    old = read_manifest(root)
    if not old:
        print("No source-installed Abstract files recorded. Native packages must be removed with their package manager.")
        return True
    keep = {}
    for rel, sha in sorted(old.items()):
        try:
            dest = checked_path(root, rel)
            if dest.exists():
                if digest(dest) != sha:
                    raise ValueError("contents changed since installation")
                dest.unlink()
        except (ValueError, OSError) as exc:
            print(f"Preserved {rel}: {exc}", file=sys.stderr)
            keep[rel] = sha
    if keep:
        write_manifest(root, keep)
        return False
    (root / STATE / MANIFEST).unlink(missing_ok=True)
    print("Source-installed files removed. User settings and custom themes in your home directory were preserved.")
    return True

def package_installed():
    probes = (("rpm", ["rpm", "-q", "abstract"]),
              ("dpkg-query", ["dpkg-query", "-W", "-f=${db:Status-Abbrev}", "abstract"]),
              ("pacman", ["pacman", "-Q", "abstract"]))
    for tool, cmd in probes:
        if not shutil.which(tool):
            continue
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode == 0 and (tool != "dpkg-query" or result.stdout.startswith("ii")):
            return True
    return False

def find_qt_plugins():
    for candidate in ("qtpaths6", "qtpaths-qt6", "/usr/lib/qt6/bin/qtpaths",
                      "/usr/lib64/qt6/bin/qtpaths", "qtpaths"):
        exe = shutil.which(candidate)
        if not exe:
            continue
        result = subprocess.run([exe, "--query", "QT_INSTALL_PLUGINS"], capture_output=True, text=True)
        if result.returncode == 0:
            p = Path(result.stdout.strip())
            if p.is_absolute() and p.is_dir() and "qt6" in p.parts:
                # The full native plugin falls back to the installed Breeze style.
                if not any("breeze" in file.name.lower() and file.suffix == ".so"
                           for file in (p / "styles").glob("*.so")):
                    raise ValueError(f"Breeze Qt6 style is not installed in {p / 'styles'}")
                return p
    raise ValueError("Could not locate the system Qt6 plugins via qtpaths6. Install the Qt6 development tools.")

def build_install(args):
    name, family = distro()
    print(f"Target: {name} ({os.uname().machine})")
    deps = DEPENDENCIES.get(family)
    if deps:
        print("Dependency command (if needed):", shlex.join(privileged(deps)))
    else:
        print("Install C++20, CMake >= 3.24, Ninja, Qt >= 6.8 (Widgets, Quick, QuickWidgets, QuickControls2, Qml, DBus), "
              "ECM, KF6 CoreAddons/WindowSystem, KDecoration3, Plasma 6 and the Qt6 Breeze style with your distro's package manager.")
    if args.deps:
        return
    if os.geteuid() == 0:
        raise ValueError("Run install.sh as your normal user. Only the final file installation requires sudo.")
    if args.install_deps:
        if not deps:
            raise ValueError("No automatic dependency recipe for this distro; install prerequisites manually.")
        if not shutil.which(deps[0]):
            raise ValueError(f"Missing package manager: {deps[0]}")
        run(privileged(deps))  # never silently approve package-manager prompts
    if not args.build_only and not args.check and package_installed():
        raise ValueError("A distro-managed Abstract package is installed. Remove it first or use build-rpm.sh instead.")
    for tool in ("cmake", "ninja", "c++", "ctest"):
        if not shutil.which(tool):
            raise ValueError(f"Missing build tool: {tool}. Use ./install.sh --deps for guidance.")
    plugins = find_qt_plugins()
    build = (ROOT / "build-source").resolve()
    run(["cmake", "-S", ROOT, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
         "-DCMAKE_INSTALL_PREFIX=/usr", "-DKDE_INSTALL_QTPLUGINDIR=" + str(plugins),
         "-DABSTRACT_AUTOSTART_DIR=/etc/xdg/autostart", "-DBUILD_TESTING=ON"])
    if args.check:
        print("CMake configuration completed; no theme files installed.")
        return
    run(["cmake", "--build", build, "--parallel", str(args.jobs)])
    for test in ("validate-assets.py", "test-transparency.py", "test-source-distribution.py"):
        run([sys.executable, ROOT / "tests" / test])
    run(["ctest", "--test-dir", build, "--output-on-failure"])
    if args.build_only:
        print(f"Build and tests completed in {build}; nothing installed.")
        return
    with tempfile.TemporaryDirectory(prefix="abstract-stage-") as tmp:
        stage = Path(tmp)
        run(["cmake", "--install", build], env={**os.environ, "DESTDIR": str(stage)})
        new = stage_files(stage)
        print(f"Ready to install {len(new)} files into system directories. No active theme or user profile will be changed.")
        if not args.yes and input("Continue with installation? [y/N] ").strip().lower() not in ("y", "yes"):
            print("Installation cancelled.")
            return
        run(privileged(["python3", str(Path(__file__).resolve()), "_apply", str(stage)]))

def main():
    if sys.version_info < (3, 11):
        print("Abstract source installation requires Python 3.11 or newer.", file=sys.stderr)
        return 1
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    p = sub.add_parser("install")
    p.add_argument("--deps", action="store_true", help="Print dependency guidance and exit")
    p.add_argument("--install-deps", action="store_true", help="Run the known distro package manager recipe")
    p.add_argument("--check", action="store_true", help="Check build prerequisites by configuring CMake")
    p.add_argument("--build-only", action="store_true", help="Build and test without installing")
    p.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    p.add_argument("--yes", action="store_true", help="Skip the final source-install confirmation")
    q = sub.add_parser("uninstall")
    q.add_argument("--yes", action="store_true")
    h = sub.add_parser("_apply", help=argparse.SUPPRESS)
    h.add_argument("stage", type=Path)
    sub.add_parser("_remove", help=argparse.SUPPRESS)
    args = parser.parse_args()
    try:
        if args.action == "install":
            if args.jobs < 1:
                raise ValueError("--jobs must be positive")
            build_install(args)
        elif args.action == "uninstall":
            print("Before uninstalling, select Breeze or another installed application style, decoration and Global Theme. "
                  "Close affected applications; log out and back in after removal.")
            if args.yes or input("Remove the source-installed system files? [y/N] ").strip().lower() in ("y", "yes"):
                run(privileged(["python3", str(Path(__file__).resolve()), "_remove"]))
        else:
            if os.geteuid() != 0:
                raise ValueError("System installation/removal requires administrator permission")
            if args.action == "_apply":
                if package_installed():
                    raise ValueError("A distro-managed Abstract package is installed")
                apply_stage(args.stage.resolve())
            else:
                if package_installed():
                    raise ValueError("A distro-managed Abstract package is installed; use its package manager")
                if not remove_install():
                    return 1
        return 0
    except (ValueError, OSError, RuntimeError, EOFError, subprocess.CalledProcessError) as exc:
        print(f"Abstract: {exc}", file=sys.stderr)
        return 1
if __name__ == "__main__":
    sys.exit(main())
