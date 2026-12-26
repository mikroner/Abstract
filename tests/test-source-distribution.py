#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import importlib.util
import json
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
def load(name, file):
    spec = importlib.util.spec_from_file_location(name, ROOT / "scripts" / file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module
installer = load("source_install", "source-install.py")
store = load("store_assets", "build-store-assets.py")
FILES = [
    "usr/bin/abstract-settings", "usr/bin/abstract-gallery", "usr/bin/abstract-profile-sync",
    "usr/libexec/abstract-transparency", "etc/xdg/autostart/abstract-profile-sync.desktop",
    "usr/lib64/qt6/plugins/styles/libabstractstyle.so",
    "usr/lib/qt6/plugins/kstyle_config/abstractstyleconfig.so",
    "usr/lib/x86_64-linux-gnu/qt6/plugins/org.kde.kdecoration3/org.kde.abstract.so",
    "usr/share/color-schemes/AbstractDark.colors", "usr/share/color-schemes/AbstractLight.colors",
    "usr/share/plasma/look-and-feel/org.abstract.dark/metadata.json",
    "usr/share/doc/Abstract/README.md",
]
def fake_stage(stage, version="1"):
    for file in FILES:
        path = stage / file
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(version)
class InstallerTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name)
        self.stage, self.root = self.base / "stage", self.base / "system"
        fake_stage(self.stage)
    def tearDown(self):
        self.temp.cleanup()
    def test_install_upgrade_remove(self):
        installer.apply_stage(self.stage, self.root)
        self.assertEqual(len(installer.read_manifest(self.root)), len(FILES))
        fake_stage(self.stage, "2")
        installer.apply_stage(self.stage, self.root)
        self.assertEqual((self.root / FILES[0]).read_text(), "2")
        self.assertTrue(installer.remove_install(self.root))
        self.assertEqual(installer.read_manifest(self.root), {})
        self.assertTrue(all(not (self.root / f).exists() for f in FILES))
    def test_refuse_existing_and_preserve_edited(self):
        path = self.root / FILES[0]
        path.parent.mkdir(parents=True)
        path.write_text("rpm-owned")
        with self.assertRaises(ValueError):
            installer.apply_stage(self.stage, self.root)
        self.assertEqual(path.read_text(), "rpm-owned")
        path.unlink()
        installer.apply_stage(self.stage, self.root)
        path.write_text("user-modified")
        with self.assertRaises(ValueError):
            installer.apply_stage(self.stage, self.root)
        self.assertFalse(installer.remove_install(self.root))
        self.assertEqual(path.read_text(), "user-modified")
        self.assertEqual(set(installer.read_manifest(self.root)), {FILES[0]})
    def test_failed_upgrade_rolls_back(self):
        installer.apply_stage(self.stage, self.root)
        fake_stage(self.stage, "2")
        original_copy = installer.copy_atomic
        count = 0
        def fail_second(source, dest, mode=None):
            nonlocal count
            count += 1
            if count == 2:
                raise OSError("simulated write failure")
            original_copy(source, dest, mode)
        with patch.object(installer, "copy_atomic", side_effect=fail_second):
            with self.assertRaises(OSError):
                installer.apply_stage(self.stage, self.root)
        self.assertTrue(all((self.root / f).read_text() == "1" for f in FILES))
        self.assertTrue(all(installer.digest(self.root / f) == sha
                            for f, sha in installer.read_manifest(self.root).items()))

    def test_refuse_unsafe_path_and_symlink(self):
        bad = self.stage / "usr/bin/other"
        bad.write_text("unexpected")
        with self.assertRaises(ValueError):
            installer.stage_files(self.stage)
        bad.unlink()
        external = self.base / "external"
        external.mkdir()
        (self.root / "usr").parent.mkdir(parents=True)
        (self.root / "usr").symlink_to(external, target_is_directory=True)
        with self.assertRaises(ValueError):
            installer.apply_stage(self.stage, self.root)
        self.assertEqual(list(external.iterdir()), [])
class StoreTest(unittest.TestCase):
    def test_store_uploads_are_data_only_and_reproducible(self):
        with tempfile.TemporaryDirectory() as d:
            output = Path(d)
            bundle = store.build(output)
            original = bundle.read_bytes()
            self.assertEqual(store.build(output).read_bytes(), original)
            with zipfile.ZipFile(bundle) as z:
                self.assertEqual(len(z.namelist()), 10)
            for mode in ("Dark", "Light"):
                style_id = f"Abstract-{mode}-Assets"
                global_id = f"org.abstract.{mode.lower()}.assets"
                for key in (style_id, global_id):
                    with tarfile.open(output / (key + ".tar.gz")) as archive:
                        self.assertTrue(all(m.name == key or m.name.startswith(key + "/")
                                            for m in archive.getmembers()))
                        self.assertTrue(all(m.isdir() or (m.isfile() and m.mode == 0o644)
                                            for m in archive.getmembers()))
                        meta = json.load(archive.extractfile(key + "/metadata.json"))
                        self.assertEqual(meta["KPlugin"]["Id"], key)
                        if key == global_id:
                            defaults = archive.extractfile(key + "/contents/defaults").read().decode()
                            self.assertIn(f"name={style_id}", defaults)
                            self.assertIn(f"ColorScheme=Abstract{mode}Assets", defaults)
                            self.assertNotIn("widgetStyle", defaults)
                            self.assertNotIn("kdecoration", defaults)
                            self.assertEqual(archive.extractfile(key + "/contents/colors").read(),
                                             (output / f"Abstract{mode}Assets.colors").read_bytes())
if __name__ == "__main__":
    unittest.main()
