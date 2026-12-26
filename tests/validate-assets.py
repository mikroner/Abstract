#!/usr/bin/env python3
"""Offline validation of generated theme metadata and exact neutral palette."""
from pathlib import Path
import xml.etree.ElementTree as ET
import configparser,json,hashlib,subprocess,sys
import shutil,struct,tempfile,zlib
ROOT=Path(__file__).resolve().parents[1]
def check(cond,msg):
    if not cond: raise AssertionError(msg)
def read_scheme(mode):
    p=configparser.ConfigParser(interpolation=None)
    p.optionxform=str
    p.read(ROOT/'assets/colors'/f'Abstract{mode}.colors')
    return p
expected={
    'Light':dict(window='237,237,237',view='255,255,255',raised='222,222,222',
                 text='38,38,38',secondary='98,98,98',alternate='247,247,247',
                 inactive_window='225,225,225',inactive_view='243,243,243',
                 inactive_raised='210,210,210',inactive_alternate='235,235,235',
                 inactive_text='160,160,160',inactive_selection='213,228,237'),
    'Dark':dict(window='37,37,37',view='28,28,28',raised='53,53,53',
                text='237,237,237',secondary='181,181,181',alternate='34,34,34',
                inactive_window='69,69,69',inactive_view='60,60,60',
                inactive_raised='85,85,85',inactive_alternate='66,66,66',
                inactive_text='184,184,184',inactive_selection='73,97,111'),
}
slices={'center','top','bottom','left','right','topleft','topright','bottomleft','bottomright'}
count=0
for mode,p in expected.items():
    c=read_scheme(mode)
    # Plasma 6.7+ tests key presence, not the numerical tint factor. It
    # otherwise substitutes the active Window group for the inactive Header.
    check(c['General']['TintFactor']=='0',f'{mode}: explicit inactive Header requires zero TintFactor')
    check(c['General']['TitlebarIsAccentColored']=='false',f'{mode}: do not accent-tint titlebars')
    for group,normal,alternate in [
        ('Window','window','raised'),('View','view','alternate'),
        ('Button','raised','window'),('Tooltip','raised','window'),('Header','raised','window')]:
        for suffix,prefix in [('', ''),('][Inactive','inactive_')]:
            section='Colors:'+group+suffix
            # ConfigParser sees the nested syntax as the section "Colors:Header][Inactive".
            check(c[section]['BackgroundNormal']==p[prefix+normal],f'{mode}: {section}/BackgroundNormal')
            check(c[section]['BackgroundAlternate']==p[prefix+alternate],f'{mode}: {section}/BackgroundAlternate')
            check(c[section]['ForegroundNormal']==p[prefix+'text'],f'{mode}: {section}/ForegroundNormal')
            check(c[section]['ForegroundInactive']==p['inactive_text' if prefix else 'secondary'],
                  f'{mode}: {section}/ForegroundInactive')
    for group in ('Window','View','Button','Tooltip','Header','Selection','Complementary'):
        section='Colors:'+group+'][Inactive'
        for role in ['ForegroundNormal','ForegroundInactive','ForegroundActive',
                     'ForegroundLink','ForegroundVisited','ForegroundNegative',
                     'ForegroundNeutral','ForegroundPositive']:
            check(c[section][role]==p['inactive_text'],f'{mode}: {section}/{role}')
    for suffix,state in [('', 'active'),('][Inactive','inactive')]:
        header=c['Colors:Header'+suffix]
        check(header['BackgroundNormal']==c['WM'][state+'Background'],
              f'{mode}: {state} header must match titlebar background')
        check(header['ForegroundNormal']==c['WM'][state+'Foreground'],
              f'{mode}: {state} header must match titlebar foreground')
    check(c['Colors:Selection][Inactive']['BackgroundNormal']==p['inactive_selection'],'Inactive selection')
    for key,value in [('activeBackground',p['raised']),('activeBlend',p['raised']),
                      ('inactiveBackground',p['inactive_raised']),('inactiveBlend',p['inactive_raised']),
                      ('activeForeground',p['text']),('inactiveForeground',p['inactive_text'])]:
        check(c['WM'][key]==value,f'{mode}: WM/{key}')
    check(c['ColorEffects:Inactive']['Enable']=='false','Do not alter explicit inactive palette with global effects')
    check(c['ColorEffects:Inactive']['ChangeSelectionColor']=='false','Use the explicit selection group')
    root=ROOT/'assets/plasma'/('Abstract-'+mode)
    meta=json.loads((root/'metadata.json').read_text())
    check(meta['KPlugin']['Id']==root.name,'Theme ID mismatch')
    check(meta['KPlugin']['Version']=='0.5.0.19','Theme asset revision')
    for svg in root.rglob('*.svg'):
        x=ET.parse(svg).getroot()
        ids=[a.attrib['id'] for a in x.iter() if 'id' in a.attrib]
        check(len(ids)==len(set(ids)),f'Duplicate IDs: {svg}')
        if svg.name in ['background.svg','panel-background.svg','tooltip.svg','osd.svg']:
            check(slices<=set(ids),f'Incomplete 9-slice: {svg}')
            check({'mask-'+n for n in slices}<=set(ids),f'Incomplete mask: {svg}')
        if svg.name=='tasks.svg':
            for state in ('normal','focus','hover','attention','minimized'):
                check({state+'-'+n for n in slices}<=set(ids),f'Missing task state {state}')
        count+=1
    # Kickoff control surfaces are tints on top of the original popup
    # backdrop and must not introduce opaque blocks or alter blur masks.
    overlays={
        'lineedit':{'base':.065,'focus':0,'hover':.03},
        'button':{'normal':.03,'hover':.085,'pressed':.16,'toolbutton-pressed':.16,
                  'toolbutton-hover':.085,'toolbutton-focus':.03},
        'viewitem':{'normal':0,'hover':.10,'selected':.14,'selected+hover':.18},
        'tabbar':{side+'-active-tab':.12 for side in ('north','east','south','west')},
        'tasks':{'focus':.12,'hover':.07,'attention':.14,'progress':.25},
        'plasmoidheading':{'header':.03,'footer':.03},
        'toolbar':{'':.03},
        'menubaritem':{'normal':0,'hover':.10,'pressed':.16},
        'listitem':{'normal':0,'hover':.10,'pressed':.16,'section':.03},
    }
    for asset,states in overlays.items():
        doc=ET.parse(root/'widgets'/f'{asset}.svg').getroot()
        groups={e.attrib['id']:e for e in doc.iter() if 'id' in e.attrib}
        for state,alpha in states.items():
            prefix=state+'-' if state else ''
            for part in slices:
                element=groups[prefix+part][0]
                check(float(element.attrib['fill-opacity'])==alpha,
                      f'{mode} {asset}: {prefix+part} must be an adaptive overlay')
    for variant in ('','translucent','opaque','solid'):
        for rel,prefixes in [('dialogs/background.svg',('mask-',)),
                             ('widgets/panel-background.svg',('mask-','floating-mask-'))]:
            doc=ET.parse(root/variant/rel).getroot()
            groups={e.attrib['id']:e for e in doc.iter() if 'id' in e.attrib}
            for prefix in prefixes:
                for part in slices:
                    check(float(groups[prefix+part][0].attrib['fill-opacity'])==1,
                          f'{mode} {variant} {rel}: blur mask must be independent of opacity')
    # Appearance-only native Global Themes refer to a stable configurable
    # style ID, not an ephemeral user-generated package.
    custom=root.with_name(root.name+'-Custom')
    custom_meta=json.loads((custom/'metadata.json').read_text())
    check(custom_meta['KPlugin']['Id']==custom.name,'Custom fallback ID')
    check(custom_meta['KPlugin']['Version']==meta['KPlugin']['Version'],'Custom fallback version')
    check((custom/'.abstract-fallback').read_text()=='AbstractDefaultFallback','Fallback ownership marker')
    check((custom/'.abstract-generated').read_text()=='AbstractTransparencySettings','Generator ownership marker')
    check({f.relative_to(root) for f in root.rglob('*.svg')}==
          {f.relative_to(custom) for f in custom.rglob('*.svg')},'Custom fallback asset coverage')
    for f in root.rglob('*.svg'):
        check((custom/f.relative_to(root)).read_bytes()==f.read_bytes(),'Fallback SVG differs from baseline')
    check((custom/'plasmarc').read_bytes()==(root/'plasmarc').read_bytes(),'Fallback blur defaults')
    package=ROOT/'assets/look-and-feel'/('org.abstract.'+mode.lower())
    m=json.loads((package/'metadata.json').read_text())
    check(m['KPackageStructure']=='Plasma/LookAndFeel','Global Theme package structure')
    check(m['KPlugin']['Id']==package.name and m['KPlugin']['Version']=='0.5.0','Global Theme identity')
    defaults=configparser.ConfigParser(interpolation=None)
    defaults.optionxform=str
    defaults.read(package/'contents/defaults')
    check(dict((section,dict(defaults[section])) for section in defaults.sections())=={
        'kdeglobals][General':{'ColorScheme':'Abstract'+mode},
        'kdeglobals][KDE':{'widgetStyle':'Abstract'},
        'plasmarc][Theme':{'name':custom.name},
        'kwinrc][org.kde.kdecoration2':{'library':'org.kde.abstract','theme':'Abstract','NoPlugin':'false'}
    },'Global Theme must change only the four appearance components')
    check((package/'contents/colors').read_bytes()==(ROOT/'assets/colors'/f'Abstract{mode}.colors').read_bytes(),
          'Global Theme embedded colors differ from installed scheme')
    check((package/'contents/previews/preview.png').read_bytes()[:8]==b'\x89PNG\r\n\x1a\n','Preview PNG')
    check({str(f.relative_to(package)) for f in package.rglob('*') if f.is_file()}==
          {'metadata.json','contents/defaults','contents/colors','contents/previews/preview.png'},
          'Global Theme contains non-appearance payload')
# PNG encoders (including zlib-compatible backends) can produce different
# DEFLATE streams from identical input pixels. Require exact RGB rows and
# dimensions for our two filter-0 previews; every other asset stays byte-exact.
def preview_fingerprint(path):
    data=path.read_bytes()
    check(data[:8]==b'\x89PNG\r\n\x1a\n',f'Invalid PNG signature: {path}')
    offset=8
    chunks=[]
    while offset<len(data):
        check(offset+12<=len(data),f'Truncated PNG chunk: {path}')
        length,tag=struct.unpack_from('>I4s',data,offset)
        end=offset+12+length
        check(end<=len(data),f'Truncated PNG data: {path}')
        body=data[offset+8:end-4]
        crc=struct.unpack_from('>I',data,end-4)[0]
        check(zlib.crc32(tag+body)&0xffffffff==crc,f'Invalid PNG checksum: {path}')
        chunks.append((tag,body))
        offset=end
    check(len(chunks)>=3 and chunks[0][0]==b'IHDR' and chunks[-1]==(b'IEND',b'')
          and all(tag==b'IDAT' for tag,_ in chunks[1:-1]),f'Unexpected PNG chunk layout: {path}')
    header=chunks[0][1]
    check(header==struct.pack('>IIBBBBB',480,270,8,2,0,0,0),f'Unexpected preview format: {path}')
    decoder=zlib.decompressobj()
    rows=decoder.decompress(b''.join(body for _,body in chunks[1:-1]))+decoder.flush()
    stride=1+480*3
    check(decoder.eof and not decoder.unused_data and len(rows)==270*stride
          and all(rows[y*stride]==0 for y in range(270)),f'Invalid RGB preview rows: {path}')
    return hashlib.sha256(header+rows).hexdigest()

previews={f'assets/look-and-feel/org.abstract.{mode}/contents/previews/preview.png'
          for mode in ('light','dark')}
def snapshot(root):
    result={}
    for path in (root/'assets').rglob('*'):
        if path.is_file():
            rel=path.relative_to(root).as_posix()
            result[rel]=preview_fingerprint(path) if rel in previews else hashlib.sha256(path.read_bytes()).hexdigest()
    return result

# Regenerate in an isolated copy, never rewrite the checked/installed tree.
before=snapshot(ROOT)
with tempfile.TemporaryDirectory(prefix='abstract-assets-') as tmp:
    target=Path(tmp)
    shutil.copytree(ROOT/'assets',target/'assets')
    (target/'scripts').mkdir()
    shutil.copyfile(ROOT/'scripts/generate-assets.py',target/'scripts/generate-assets.py')
    subprocess.run([sys.executable,str(target/'scripts/generate-assets.py')],check=True)
    after=snapshot(target)
    changed=sorted(name for name in before.keys()|after.keys() if before.get(name)!=after.get(name))
    check(not changed,'Asset generation is not reproducible: '+', '.join(changed))
print(f'PASS: exact neutral palette, native Global Themes, fallback styles, {count} base SVG files, nine-slice/mask IDs, deterministic content (pixel-exact PNG previews)')
