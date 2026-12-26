#!/usr/bin/env python3
"""Source archives contain the committed project, not local build products."""
# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SourceArchiveTest(unittest.TestCase):
    def test_committed_tree_only_and_dirty_refusal(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shutil.copy2(ROOT / "build-source.sh", root)
            shutil.copy2(ROOT / ".gitignore", root)
            (root / "packaging").mkdir()
            (root / "packaging/abstract.spec").write_text(
                "Name: abstract\nVersion: 0.5.0\nRelease: 19%{?dist}\n"
            )
            (root / "LICENSE").write_text("Test license\n")
            (root / "src").mkdir()
            (root / "src/source.txt").write_text("Tracked source\n")
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            subprocess.run(["git", "-C", str(root), "add", "."], check=True)
            subprocess.run(
                ["git", "-C", str(root), "-c", "user.name=Abstract Test",
                 "-c", "user.email=abstract-test@example.invalid", "commit", "-qm", "fixture"],
                check=True,
            )
            # Local build outputs and ignored user files must not leak into archives.
            (root / "build").mkdir()
            (root / "build/object.bin").write_bytes(b"binary")
            (root / "Dists").mkdir()
            (root / "Dists/old.rpm").write_bytes(b"old")
            (root / ".env").write_text("PRIVATE=example\n")
            command = ["bash", str(root / "build-source.sh")]
            subprocess.run(command, cwd=root, check=True, capture_output=True)
            archive = root / "Dists/Abstract-0.5.0-19-source.tar.gz"
            self.assertTrue(archive.is_file())
            data = archive.read_bytes()
            digest = archive.with_name(archive.name + ".sha256").read_text()
            self.assertEqual(digest.split()[0], hashlib.sha256(data).hexdigest())
            with tarfile.open(archive, "r:gz") as tar:
                names = set(tar.getnames())
                self.assertIn("Abstract-0.5.0/LICENSE", names)
                self.assertIn("Abstract-0.5.0/src/source.txt", names)
                self.assertIn("Abstract-0.5.0/build-source.sh", names)
                self.assertFalse(any("/Dists" in n or "/build/" in n or n.endswith("/.env") or "/.git/" in n for n in names))
            subprocess.run(command, cwd=root, check=True, capture_output=True)
            self.assertEqual(archive.read_bytes(), data)
            (root / "src/source.txt").write_text("Uncommitted change\n")
            self.assertNotEqual(subprocess.run(command, cwd=root, capture_output=True).returncode, 0)
            self.assertEqual(archive.read_bytes(), data)
            (root / "src/source.txt").write_text("Tracked source\n")
            (root / "extra.txt").write_text("Untracked file\n")
            self.assertNotEqual(subprocess.run(command, cwd=root, capture_output=True).returncode, 0)
            self.assertEqual(archive.read_bytes(), data)


if __name__ == "__main__":
    unittest.main()
