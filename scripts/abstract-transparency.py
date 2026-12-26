#!/usr/bin/env python3
"""Build a user-local Abstract Plasma style from the installed pristine assets."""
import argparse
import configparser
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
import xml.etree.ElementTree as ET

PARTS = ('topleft', 'top', 'topright', 'left', 'center', 'right',
         'bottomleft', 'bottom', 'bottomright')
SURFACES = {'panel': 'widgets/panel-background.svg',
            'popup': 'dialogs/background.svg', 'tooltip': 'widgets/tooltip.svg',
            'osd': 'dialogs/osd.svg'}
OWNER = 'AbstractTransparencySettings'

def change_background(path, opacity, prefixes=('',)):
    """Modify only the generated fill opacity, not borders, hints or other groups."""
    source = path.read_text()
    for prefix in prefixes:
        for part in PARTS:
            group = prefix + part
            pattern = r'(<g id="' + re.escape(group) + r'">[^\n]*?fill-opacity=")([^"]+)(")'
            source, count = re.subn(pattern, lambda m: m[0] if float(m[2]) == opacity / 100 else m[1] + str(opacity / 100) + m[3], source)
            if count != 1:
                raise ValueError(f'Unexpected asset format: {path}: {group}')
    path.write_text(source)

def generate(source_root, target_root, mode, values, blur):
    if mode not in ('Light', 'Dark') or set(values) != set(SURFACES):
        raise ValueError('Invalid style or surface list')
    if any(not isinstance(v, int) or not 0 <= v <= 100 for v in values.values()):
        raise ValueError('Opacity must be 0–100')
    source = source_root / ('Abstract-' + mode)
    dest = target_root / ('Abstract-' + mode + '-Custom')
    if not source.is_dir():
        raise ValueError(f'Install the Abstract RPM first: {source}')
    target_root.mkdir(parents=True, exist_ok=True)
    if dest.is_symlink() or (dest.exists() and
       (not dest.is_dir() or not (dest / '.abstract-generated').is_file()
        or (dest / '.abstract-generated').read_text() != OWNER)):
        raise ValueError(f'Refusing to overwrite an unmanaged style: {dest}')
    with tempfile.TemporaryDirectory(prefix='.abstract-stage-', dir=target_root) as tmp:
        stage = Path(tmp) / 'new'
        shutil.copytree(source, stage)
        for variant in ('', 'translucent', 'opaque', 'solid'):
            for surface, relative in SURFACES.items():
                opacity = values[surface]
                # Plasma may request the non-composited/solid variant; never
                # introduce translucency there. Keep original hidden OSD default.
                if variant in ('opaque', 'solid'):
                    opacity = 0 if surface == 'osd' and opacity == 0 else 100
                file = stage / variant / relative
                change_background(file, opacity, ('', 'floating-') if surface == 'panel' else ('',))
                if surface == 'osd':
                    # Preserve the hidden OSD behavior when explicitly set to zero.
                    change_background(file, 100 if opacity else 0, ('mask-',))
        meta_file = stage / 'metadata.json'
        meta = json.loads(meta_file.read_text())
        # Version the generated asset content so Plasma's on-disk SVG cache
        # can distinguish different settings under the same custom theme ID.
        digest = hashlib.sha256(json.dumps({'opacity': values, 'blur': blur},
                                           sort_keys=True).encode()).hexdigest()
        version = meta['KPlugin']['Version'] + '.' + str(int(digest[:7], 16))
        meta['KPlugin'].update(Id=dest.name, Name=f'Abstract {mode} (Custom)', Version=version)
        meta_file.write_text(json.dumps(meta, indent=2) + '\n')
        rc = stage / 'plasmarc'
        config = configparser.ConfigParser(interpolation=None)
        config.optionxform = str
        config.read(rc)
        config['BlurBehindEffect']['enabled'] = str(blur).lower()
        with rc.open('w') as stream:
            config.write(stream, space_around_delimiters=False)
        (stage / '.abstract-generated').write_text(OWNER)
        # Keep the previous working variant if publishing the new one fails.
        backup = Path(tmp) / 'old'
        if dest.exists():
            dest.rename(backup)
        try:
            stage.rename(dest)
        except OSError:
            if backup.exists():
                backup.rename(dest)
            raise
    return dest

def refresh_managed(source_root, target_root, config_path):
    """Upgrade only Abstract-owned stale user variants. Never touch unmanaged
    themes or regenerate an already current version."""
    refreshed = []
    config = configparser.ConfigParser(interpolation=None)
    config.optionxform = str
    config.read(config_path)
    for mode in ('Dark', 'Light'):
        dest = target_root / ('Abstract-' + mode + '-Custom')
        if dest.is_symlink() or not (dest / '.abstract-generated').is_file():
            continue
        if (dest / '.abstract-generated').read_text() != OWNER:
            continue
        base = source_root / ('Abstract-' + mode)
        new_version = json.loads((base / 'metadata.json').read_text())['KPlugin']['Version']
        old_version = json.loads((dest / 'metadata.json').read_text())['KPlugin']['Version']
        if old_version == new_version or old_version.startswith(new_version + '.'):
            continue
        old = {}
        # Read the actual saved SVG alpha if no setting is available; this
        # also preserves custom styles created directly using the helper.
        for key, rel in SURFACES.items():
            root = ET.parse(dest / rel).getroot()
            node = root.find('.//{http://www.w3.org/2000/svg}g[@id="center"]')
            old[key] = round(float(node[0].attrib['fill-opacity']) * 100)
        rc = configparser.ConfigParser()
        rc.read(dest / 'plasmarc')
        blur = rc.getboolean('BlurBehindEffect', 'enabled', fallback=True)
        fallback = (dest / '.abstract-fallback').is_file()
        if fallback:
            # Pristine fallbacks follow the installed asset defaults; only
            # actual user-generated styles preserve their old rendered values.
            for key, rel in SURFACES.items():
                root = ET.parse(base / rel).getroot()
                node = root.find('.//{http://www.w3.org/2000/svg}g[@id="center"]')
                old[key] = round(float(node[0].attrib['fill-opacity']) * 100)
        if config.has_section(mode):
            for key in SURFACES:
                enabled = config.getboolean(mode, key+'Enabled', fallback=not fallback or key != 'tooltip')
                default = 45 if fallback and key == 'tooltip' else old[key]
                old[key] = config.getint(mode, key+'Opacity', fallback=default) if enabled else 100
            blur = config.getboolean(mode, 'Blur', fallback=blur)
        generate(source_root, target_root, mode, old, blur)
        refreshed.append(dest.name)
    return refreshed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['Light', 'Dark', 'refresh-managed'])
    parser.add_argument('--source-root', type=Path, required=True)
    for surface in SURFACES:
        parser.add_argument('--' + surface, type=int)
    parser.add_argument('--blur', choices=['on', 'off'])
    args = parser.parse_args()
    target = Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local/share') / 'plasma/desktoptheme'
    try:
        if args.mode == 'refresh-managed':
            config_path = Path(os.environ.get('XDG_CONFIG_HOME') or Path.home() / '.config') / 'Abstract/transparency.ini'
            print('\n'.join(refresh_managed(args.source_root, target, config_path)))
            return
        if any(getattr(args, s) is None for s in SURFACES) or args.blur is None:
            parser.error('All surface opacities and --blur are required for generation')
        print(generate(args.source_root, target, args.mode,
                       {s: getattr(args, s) for s in SURFACES}, args.blur == 'on'))
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f'{error}\n')

if __name__ == '__main__':
    main()
