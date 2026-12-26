#!/usr/bin/env python3
"""Build standalone, data-only Plasma 6 downloads for KDE Store."""
# SPDX-License-Identifier: GPL-3.0-or-later
import argparse
import gzip
import io
import json
from pathlib import Path, PurePosixPath
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
def write_tar(path, package, entries):
    # Reproducible, one top-level package directory; no symlinks or executables.
    with path.open("wb") as stream, gzip.GzipFile(filename="", mode="wb", fileobj=stream, mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode="w") as archive:
            root = tarfile.TarInfo(package)
            root.type = tarfile.DIRTYPE
            root.mode = 0o755
            archive.addfile(root)
            directories = {str(parent) for name in entries for parent in PurePosixPath(name).parents
                           if str(parent) != "."}
            for name in sorted(directories):
                folder = tarfile.TarInfo(package + "/" + name)
                folder.type = tarfile.DIRTYPE
                folder.mode = 0o755
                archive.addfile(folder)
            for name, data in sorted(entries.items()):
                member = tarfile.TarInfo(package + "/" + name)
                member.size = len(data)
                member.mode = 0o644
                archive.addfile(member, io.BytesIO(data))

def tree(path):
    if any(p.is_symlink() for p in path.rglob("*")):
        raise ValueError(f"Unexpected symlink in {path}")
    return {p.relative_to(path).as_posix(): p.read_bytes() for p in path.rglob("*") if p.is_file()}

def metadata(data, identifier, mode, description):
    doc = json.loads(data)
    doc["KPlugin"].update(Id=identifier, Name=f"Abstract {mode} (Assets)", Description=description)
    return (json.dumps(doc, indent=2, ensure_ascii=False) + "\n").encode()

def build(output):
    output.mkdir(parents=True, exist_ok=True)
    license_text = (ROOT / "LICENSE").read_bytes()
    downloads = []
    for mode in ("Dark", "Light"):
        style_id = f"Abstract-{mode}-Assets"
        color_id = f"Abstract{mode}Assets"
        global_id = f"org.abstract.{mode.lower()}.assets"
        color = (ROOT / "assets/colors" / f"Abstract{mode}.colors").read_text()
        color = color.replace(f"Name=Abstract {mode}\n", f"Name=Abstract {mode} (Assets)\n", 1)
        color = color.replace(f"ColorScheme=Abstract{mode}\n", f"ColorScheme={color_id}\n", 1).encode()
        color_file = output / (color_id + ".colors")
        color_file.write_bytes(color)
        downloads.append(color_file)
        style = tree(ROOT / "assets/plasma" / f"Abstract-{mode}")
        style["metadata.json"] = metadata(style["metadata.json"], style_id, mode,
            "Abstract frosted Plasma surfaces; data-only edition, no native plugins")
        style["LICENSE"] = license_text
        style_file = output / (style_id + ".tar.gz")
        write_tar(style_file, style_id, style)
        downloads.append(style_file)
        global_theme = tree(ROOT / "assets/look-and-feel" / f"org.abstract.{mode.lower()}")
        global_theme["metadata.json"] = metadata(global_theme["metadata.json"], global_id, mode,
            "Abstract color scheme and Plasma style; install the matching Assets style first")
        global_theme["contents/colors"] = color
        global_theme["contents/defaults"] = (f"[kdeglobals][General]\nColorScheme={color_id}\n\n"
                                              f"[plasmarc][Theme]\nname={style_id}\n").encode()
        global_theme["LICENSE"] = license_text
        global_file = output / (global_id + ".tar.gz")
        write_tar(global_file, global_id, global_theme)
        downloads.append(global_file)
        preview = output / f"Abstract-{mode}-preview.png"
        preview.write_bytes(global_theme["contents/previews/preview.png"])
        downloads.append(preview)
    readme = output / "STORE-README.txt"
    readme.write_text("""Abstract 0.5.0 — Assets edition for KDE Plasma 6
==================================================
These are separate uploads, not one installable KDE Store package.

Upload each AbstractDarkAssets.colors / AbstractLightAssets.colors under
Color Schemes. Upload Abstract-Dark-Assets.tar.gz / Abstract-Light-Assets.tar.gz
under Plasma Styles. Upload org.abstract.dark.assets.tar.gz /
org.abstract.light.assets.tar.gz under Global Themes.

Description for each listing:
Original neutral KDE Plasma 6 theme, with Light and Dark palettes and frosted
Plasma surfaces. This free data-only edition does not include Abstract's native
Qt application style, KWin decoration, configuration application or per-app
transparency controls. For the full edition, install Abstract from source
or use its matching Fedora RPM. This edition does not change window
decorations, application style, wallpaper, icons or panel layout.

For each Global Theme, install the matching Assets Plasma Style and color scheme
first. Apply it in System Settings > Colors & Themes > Global Theme. The global
theme includes a copy of the color palette. The matching style must be installed
separately. Once actual KDE Store listing IDs exist, verified dependency links can
be added to metadata; this export does not fabricate listing IDs or downloads.
Distinct Assets IDs prevent these files from shadowing the full edition.

Preview PNGs are the original theme's illustrated previews, not live screenshots.
Use actual Plasma screenshots for the finished listing if available.
License: GPL-3.0-or-later. See LICENSE. No binaries or installation scripts.
""", encoding="utf-8")
    (output / "LICENSE").write_bytes(license_text)
    downloads.extend([readme, output / "LICENSE"])
    # Convenience upload kit; individual members are the Store payloads.
    bundle = output / "Abstract-0.5.0-KDE-Store.zip"
    with zipfile.ZipFile(bundle, "w", compression=zipfile.ZIP_DEFLATED) as z:
        for path in sorted(downloads):
            info = zipfile.ZipInfo(path.name, date_time=(2026, 12, 25, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, path.read_bytes())
    return bundle

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "Dists" / "KDE-Store")
    args = parser.parse_args()
    print(build(args.output))
