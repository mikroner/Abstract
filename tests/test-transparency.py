#!/usr/bin/env python3
"""Offline regression: custom variants, independent surface opacity and masks."""
import configparser
import importlib.util
import json
import os
import subprocess
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('transparency', ROOT / 'scripts/abstract-transparency.py')
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)
SOURCE = ROOT / 'assets/plasma'
NS = {'s': 'http://www.w3.org/2000/svg'}

def opacity(path, group):
    node = ET.parse(path).find(f'.//s:g[@id="{group}"]', NS)
    return float(node[0].attrib['fill-opacity'])

class TransparencyTest(unittest.TestCase):
    def test_defaults_and_custom(self):
        for mode in ('Light', 'Dark'):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as temp:
                target = Path(temp)
                source = SOURCE / ('Abstract-' + mode)
                original = {f.relative_to(source): f.read_bytes() for f in source.rglob('*') if f.is_file()}
                defaults = dict(panel=25, popup=45, tooltip=100, osd=45)
                dest = helper.generate(SOURCE, target, mode, defaults, True)
                for rel, content in original.items():
                    if rel.suffix == '.svg':
                        self.assertEqual((dest / rel).read_bytes(), content, str(rel))
                for variant in ('', 'translucent', 'solid', 'opaque'):
                    for surface, relative in helper.SURFACES.items():
                        expected = 1 if variant in ('solid', 'opaque') else defaults[surface] / 100
                        self.assertEqual(opacity(source / variant / relative, 'center'), expected)
                        if surface == 'panel':
                            self.assertEqual(opacity(source / variant / relative, 'floating-center'), expected)
                old_version = json.loads((dest / 'metadata.json').read_text())['KPlugin']['Version']
                values = dict(panel=51, popup=100, tooltip=42, osd=55)
                self.assertEqual(helper.generate(SOURCE, target, mode, values, False), dest)
                self.assertNotEqual(json.loads((dest / 'metadata.json').read_text())['KPlugin']['Version'], old_version)
                for variant in ('', 'translucent', 'solid', 'opaque'):
                    for surface, relative in helper.SURFACES.items():
                        path = dest / variant / relative
                        expected = 1 if variant in ('solid', 'opaque') else values[surface] / 100
                        self.assertEqual(opacity(path, 'center'), expected)
                        self.assertEqual(opacity(path, 'mask-center'), 1)
                        if surface == 'panel':
                            self.assertEqual(opacity(path, 'floating-center'), expected)
                            self.assertEqual(opacity(path, 'floating-mask-center'), 1)
                config = configparser.ConfigParser()
                config.read(dest / 'plasmarc')
                self.assertFalse(config.getboolean('BlurBehindEffect', 'enabled'))
                self.assertEqual(json.loads((dest / 'metadata.json').read_text())['KPlugin']['Id'], dest.name)
                self.assertEqual((dest / 'widgets/background.svg').read_bytes(), original[Path('widgets/background.svg')])
                helper.generate(SOURCE, target, mode, defaults, True)
                self.assertEqual(json.loads((dest / 'metadata.json').read_text())['KPlugin']['Version'], old_version)
                for rel, content in original.items():
                    if rel.suffix == '.svg':
                        self.assertEqual((dest / rel).read_bytes(), content, str(rel))
                    self.assertEqual((source / rel).read_bytes(), content, str(rel))

    def test_global_theme_custom_fallback_preserves_saved_preferences(self):
        with tempfile.TemporaryDirectory() as temp:
            data=Path(temp)
            env=dict(os.environ,XDG_DATA_HOME=str(data))
            install=lambda: subprocess.run(['bash',str(ROOT/'scripts/install-assets.sh')],env=env,check=True)
            install()
            target=data/'plasma/desktoptheme'
            for mode in ('Light','Dark'):
                dest=target/('Abstract-'+mode+'-Custom')
                self.assertTrue((dest/'.abstract-fallback').is_file())
                values=dict(panel=56,popup=42,tooltip=65,osd=40)
                self.assertEqual(helper.generate(SOURCE,target,mode,values,False),dest)
                self.assertFalse((dest/'.abstract-fallback').exists())
                original={f.relative_to(dest):f.read_bytes() for f in dest.rglob('*') if f.is_file()}
                install()
                self.assertEqual(original,{f.relative_to(dest):f.read_bytes() for f in dest.rglob('*') if f.is_file()})
                package=data/'plasma/look-and-feel'/('org.abstract.'+mode.lower())
                self.assertIn('name='+dest.name,(package/'contents/defaults').read_text())
                self.assertEqual(opacity(dest/'widgets/panel-background.svg','center'),.56)

    def test_refresh_managed_upgrade_preserves_values(self):
        with tempfile.TemporaryDirectory() as temp:
            target = Path(temp)
            old = dict(panel=73, popup=54, tooltip=95, osd=0)
            dest = helper.generate(SOURCE, target, 'Dark', old, True)
            metadata = dest / 'metadata.json'
            data = json.loads(metadata.read_text())
            data['KPlugin']['Version'] = '0.4.2.123'
            metadata.write_text(json.dumps(data))
            (dest/'widgets/listitem.svg').unlink()
            # Simulate another local user style with the same base name.
            unmanaged = target / 'Abstract-Light-Custom'
            unmanaged.mkdir()
            (unmanaged / 'personal').write_text('keep')
            self.assertEqual(helper.refresh_managed(SOURCE, target, target/'absent.ini'), [dest.name])
            self.assertTrue((dest/'widgets/listitem.svg').is_file())
            self.assertEqual(opacity(dest/'dialogs/background.svg', 'center'), .54)
            self.assertEqual(opacity(dest/'widgets/panel-background.svg', 'center'), .73)
            self.assertEqual((unmanaged/'personal').read_text(), 'keep')
            self.assertEqual(helper.refresh_managed(SOURCE, target, target/'absent.ini'), [])
            # Explicit old settings override the existing rendered opacity.
            data = json.loads(metadata.read_text())
            data['KPlugin']['Version'] = '0.4.2.124'
            metadata.write_text(json.dumps(data))
            cfg=target/'settings.ini'
            cfg.write_text('[Dark]\npopupEnabled=true\npopupOpacity=42\nBlur=false\n')
            helper.refresh_managed(SOURCE, target, cfg)
            self.assertEqual(opacity(dest/'dialogs/background.svg', 'center'), .42)
            self.assertEqual(opacity(dest/'widgets/panel-background.svg', 'center'), .73)
            rc=configparser.ConfigParser(); rc.read(dest/'plasmarc')
            self.assertFalse(rc.getboolean('BlurBehindEffect', 'enabled'))

    def test_refresh_pristine_fallback_defaults(self):
        import shutil
        with tempfile.TemporaryDirectory() as temp:
            target = Path(temp)
            for mode in ('Dark', 'Light'):
                dest = target / ('Abstract-' + mode + '-Custom')
                shutil.copytree(SOURCE / dest.name, dest)
                metadata = dest / 'metadata.json'
                data = json.loads(metadata.read_text())
                data['KPlugin']['Version'] = '0.5.0'
                metadata.write_text(json.dumps(data))
                helper.change_background(dest / helper.SURFACES['panel'], 75, ('', 'floating-'))
                helper.change_background(dest / helper.SURFACES['popup'], 90)
                helper.change_background(dest / helper.SURFACES['osd'], 0)
            cfg = target / 'settings.ini'
            cfg.write_text('[Light]\npopupOpacity=63\npopupEnabled=true\n')
            self.assertEqual(len(helper.refresh_managed(SOURCE, target, cfg)), 2)
            for mode in ('Dark', 'Light'):
                dest = target / ('Abstract-' + mode + '-Custom')
                self.assertEqual(opacity(dest / helper.SURFACES['panel'], 'center'), .25)
                self.assertEqual(opacity(dest / helper.SURFACES['panel'], 'floating-center'), .25)
                self.assertEqual(opacity(dest / helper.SURFACES['popup'], 'center'), .45 if mode == 'Dark' else .63)
                self.assertEqual(opacity(dest / helper.SURFACES['tooltip'], 'center'), 1)
                self.assertEqual(opacity(dest / helper.SURFACES['osd'], 'center'), .45)

    def test_unmanaged_and_invalid(self):
        with tempfile.TemporaryDirectory() as temp:
            target = Path(temp)
            dest = target / 'Abstract-Dark-Custom'
            dest.mkdir()
            (dest / 'personal').write_text('keep')
            values = dict(panel=75, popup=65, tooltip=100, osd=0)
            with self.assertRaises(ValueError):
                helper.generate(SOURCE, target, 'Dark', values, True)
            self.assertEqual((dest / 'personal').read_text(), 'keep')
            with self.assertRaises(ValueError):
                helper.generate(SOURCE, target, 'Dark', dict(values, panel=101), True)

if __name__ == '__main__':
    unittest.main()
