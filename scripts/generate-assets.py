#!/usr/bin/env python3
"""Generate the original neutral KDE palette and Plasma nine-slice SVG assets."""
from pathlib import Path
import json
import shutil
import struct
import zlib
from xml.sax.saxutils import escape

ROOT=Path(__file__).resolve().parents[1]
ASSETS=ROOT/'assets'
def write(path, data):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(data,encoding='utf-8')
def rgb(h):
    return ','.join(str(int(h[i:i+2],16)) for i in (0,2,4))
PALETTES={
    'Light':dict(window='EDEDED',view='FFFFFF',elevated='DEDEDE',inactive='D2D2D2',inactive_text='A0A0A0',inactive_selection='D5E4ED',border='BDBDBD',text='262626',secondary='626262',alternate='F7F7F7',accent='247CB3',accenttext='FFFFFF',link='166C9D',negative='B92D3B',positive='20753E',neutral='9D5500',visited='77479A'),
    'Dark':dict(window='252525',view='1C1C1C',elevated='353535',inactive='555555',inactive_text='B8B8B8',inactive_selection='49616F',border='505050',text='EDEDED',secondary='B5B5B5',alternate='222222',accent='3DAEE9',accenttext='171717',link='6CCBFF',negative='F07885',positive='6FCE8F',neutral='F6B65F',visited='CE9AF1')
}
def scheme(mode,p):
    def group(group,bg,alt,fg=None,sec=None,inactive=False):
        fg=fg or p['text'];sec=sec or p['secondary']
        # Inactive windows have one neutral ink, even for links and semantic text.
        def semantic(role):
            return rgb(p['inactive_text'] if inactive else p[role])
        return '\n'.join([f'[Colors:{group}]'+('[Inactive]' if inactive else ''),
            'BackgroundNormal='+rgb(bg),'BackgroundAlternate='+rgb(alt),
            'ForegroundNormal='+rgb(fg),'ForegroundInactive='+rgb(sec),
            'ForegroundActive='+semantic('link'),'ForegroundLink='+semantic('link'),
            'ForegroundVisited='+semantic('visited'),'ForegroundNegative='+semantic('negative'),
            'ForegroundNeutral='+semantic('neutral'),'ForegroundPositive='+semantic('positive'),
            'DecorationFocus='+rgb(p['accent']),'DecorationHover='+rgb(p['accent'])])+'\n\n'
    s='# SPDX-License-Identifier: GPL-3.0-or-later\n\n'
    s+='[ColorEffects:Disabled]\nColor=128,128,128\nColorAmount=0\nColorEffect=0\nContrastAmount=0.55\nContrastEffect=1\nIntensityAmount=0\nIntensityEffect=0\n\n'
    s+='[ColorEffects:Inactive]\nEnable=false\nChangeSelectionColor=false\n\n'
    for k,b,a in [('Window','window','elevated'),('View','view','alternate'),('Button','elevated','window'),('Tooltip','elevated','window')]:
        s+=group(k,p[b],p[a])
    # Header colors are shared with the WM title bar, not derived independently.
    s+=group('Header',p['elevated'],p['window'],p['text'])
    s+=group('Complementary','252525','353535','EDEDED','B5B5B5')
    s+=group('Selection',p['accent'],p['accent'],p['accenttext'],p['accenttext'])
    # KColorScheme understands a nested Inactive subgroup for every color set.
    # Do not use global fading effects: each neutral role has an exact RGB value.
    delta=-12 if mode=='Light' else 32
    def shift(h):
        return ''.join(f'{max(0,min(255,int(h[i:i+2],16)+delta)):02X}' for i in (0,2,4))
    ink=p['inactive_text']
    for k,b,a in [('Window','window','elevated'),('View','view','alternate'),
                  ('Button','elevated','window'),('Tooltip','elevated','window')]:
        s+=group(k,shift(p[b]),shift(p[a]),ink,ink,inactive=True)
    s+=group('Header',p['inactive'],shift(p['window']),ink,ink,inactive=True)
    s+=group('Complementary',shift('252525'),shift('353535'),ink,ink,inactive=True)
    s+=group('Selection',p['inactive_selection'],p['inactive_selection'],ink,ink,inactive=True)
    # Plasma 6.7+ ColorsApplicator (KDE bug 516396) otherwise copies the
    # active Window palette over the explicit inactive Header palette.
    # TintFactor's presence selects the custom-palette branch, with zero tint.
    # Use the scheme accent (no global accent override) to preserve WM colors.
    s+=f'[General]\nName=Abstract {mode}\nColorScheme=Abstract{mode}\nshadeSortColumn=false\nTintFactor=0\nTitlebarIsAccentColored=false\n\n[KDE]\ncontrast=4\n\n[WM]\n'
    for k,v in [('activeBackground','elevated'),('activeBlend','elevated'),('activeForeground','text'),('inactiveBackground','inactive'),('inactiveBlend','inactive'),('inactiveForeground','inactive_text')]:
        s+=k+'='+rgb(p[v])+'\n'
    return s
# Every frame consists of nine independent SVG elements. Use an oversized
# canvas and place frames in separate rows so no ID is visually obscured.
def frame(prefix,y,fill,alpha=1,r=6,border=None,underline=None,margin=6,mask=False):
    pre=f'{prefix}-' if prefix else ''
    x=8;w=66;h=34;c=max(r,1)
    # nine slice geometry: 6px corners, expandable center.
    parts={'topleft':(x,y,c,c),'top':(x+c,y,w-2*c,c),'topright':(x+w-c,y,c,c),
        'left':(x,y+c,c,h-2*c),'center':(x+c,y+c,w-2*c,h-2*c),'right':(x+w-c,y+c,c,h-2*c),
        'bottomleft':(x,y+h-c,c,c),'bottom':(x+c,y+h-c,w-2*c,c),'bottomright':(x+w-c,y+h-c,c,c)}
    el=[]
    # Independent paths keep QtSvg/KSvg element bounds accurate.
    for name,(px,py,pw,ph) in parts.items():
        corner=name in ('topleft','topright','bottomleft','bottomright') and r>0
        if corner:
            d={
             'topleft':f'M {px},{py+c} Q {px},{py} {px+c},{py} L {px+c},{py+c} Z',
             'topright':f'M {px},{py} Q {px+c},{py} {px+c},{py+c} L {px},{py+c} Z',
             'bottomleft':f'M {px},{py} L {px+c},{py} L {px+c},{py+c} Q {px},{py+c} {px},{py} Z',
             'bottomright':f'M {px},{py} L {px+c},{py} Q {px+c},{py+c} {px},{py+c} Z'}[name]
            body=f'<path d="{d}" fill="{fill}" fill-opacity="{alpha}"/>'
        else:
            body=f'<rect x="{px}" y="{py}" width="{pw}" height="{ph}" fill="{fill}" fill-opacity="{alpha}"/>'
        if border and name=='top':
            body+=f'<rect x="{px}" y="{py}" width="{pw}" height="1" fill="{border}" opacity=".72"/>'
        if underline and name=='bottom':
            body+=f'<rect x="{px}" y="{py+ph-2}" width="{pw}" height="2" rx="1" fill="{underline}"/>'
        el.append(f'<g id="{pre+name}">{body}</g>')
    # margin hint dimensions are interpreted by FrameSvg.
    if not mask:
        for i,k in enumerate(('top','right','bottom','left')):
            el.append(f'<rect id="{pre}hint-{k}-margin" x="{90+i*12}" y="{y}" width="{margin}" height="{margin}" fill="#ff00ff"/>')
    return '\n'.join(el)
def svg(frames, extra=''):
    return '<svg xmlns="http://www.w3.org/2000/svg" width="160" height="{}" viewBox="0 0 160 {}">\n{}\n{}\n</svg>\n'.format(50*len(frames)+12,50*len(frames)+12,'\n'.join(frame(y=8+i*50,**f) for i,f in enumerate(frames)),extra)
def f(prefix,fill,alpha=1,r=6,border=None,underline=None,margin=6,mask=False):
    return dict(prefix=prefix,fill='#'+fill,alpha=alpha,r=r,border='#'+border if border else None,underline='#'+underline if underline else None,margin=margin,mask=mask)
def make_theme(mode,p):
    root=ASSETS/'plasma'/('Abstract-'+mode)
    if root.exists(): shutil.rmtree(root)
    write(root/'metadata.json',json.dumps({'KPlugin':{'Id':'Abstract-'+mode,'Name':'Abstract '+mode,'Description':'Pure Neutral frosted Plasma surfaces','Version':'0.5.0.19','License':'GPL-3.0-or-later','EnabledByDefault':True},'X-Plasma-API':'5.0'},indent=2)+'\n')
    write(root/'plasmarc','[Settings]\nFallbackTheme=default\n\n[BlurBehindEffect]\nenabled=true\n\n[ContrastEffect]\nenabled=false\n')
    # Deliberately omit a Plasma colors file: KDE accent and palette stay authoritative.
    panel=.25
    popup=.45
    for directory,opaque in [(root,False),(root/'opaque',True),(root/'translucent',False),(root/'solid',True)]:
        def save(rel,frames,extra=''):
            if directory!=root and rel not in ('widgets/panel-background.svg','widgets/tooltip.svg','dialogs/background.svg','dialogs/osd.svg'): return
            write(directory/rel,svg(frames,extra))
        pa=1 if opaque else panel; po=1 if opaque else popup
        save('widgets/panel-background.svg',[
            f('',p['window'],pa,0,p['border'],margin=2),
            f('mask','FFFFFF',1,0,mask=True),
            f('floating',p['window'],pa,6,p['border'],margin=4),
            f('floating-mask','FFFFFF',1,6,mask=True)
        ],'<rect id="hint-stretch-borders" x="125" y="12" width="2" height="2" fill="#ff00ff"/>')
        save('dialogs/background.svg',[f('',p['window'],po,6,p['border'],margin=8),f('mask','FFFFFF',1,6,mask=True)])
        save('widgets/background.svg',[f('',p['window'],0,0,margin=2),f('mask','FFFFFF',0,0,mask=True)])
        save('widgets/tooltip.svg',[f('',p['elevated'],1,6,p['border'],margin=8),f('mask','FFFFFF',1,6,mask=True)])
        save('widgets/translucentbackground.svg',[f('',p['window'],0,0,margin=2),f('mask','FFFFFF',0,0,mask=True)])
        # OSD support is version dependent; preserve generic dialog fallback.
        save('dialogs/osd.svg',[f('',p['window'],1 if opaque else .45,0,margin=6),f('mask','FFFFFF',1,0,mask=True)])
        save('widgets/tasks.svg',[
            f('normal',p['window'],0,6,underline=p['secondary'],margin=4),
            f('launcher',p['window'],0,6,margin=4),
            f('minimized',p['window'],0,6,underline=p['border'],margin=4),
            f('focus',p['text'],.12,6,underline=p['accent'],margin=4),
            f('hover',p['text'],.07,6,margin=4),
            f('attention',p['text'],.14,6,underline=p['neutral'],margin=4),
            f('progress',p['accent'],.25,6,margin=4),
            ], ''.join(f'<path id="group-expander-{d}" transform="translate({100+i*12},12)" d="M0 0 L6 0 L3 4 Z" fill="#{p["text"]}"/>' for i,d in enumerate(('top','right','bottom','left'))))
        if directory==root:
            # These are overlays on the actual dialog/panel backing, not
            # independent surfaces. Solid controls used to punch opaque
            # rectangles into Kickoff and similar frosted applets.
            ink=p['text']
            save('widgets/lineedit.svg',[f('base',ink,.065,6,margin=6),f('focus',ink,0,6,p['accent'],margin=6),f('hover',ink,.03,6,margin=6)])
            save('widgets/tabbar.svg',[f(d+'-active-tab',ink,.12,6,margin=5) for d in ('north','east','south','west')])
            save('widgets/viewitem.svg',[f('normal',ink,0,4),f('hover',ink,.10,4),f('selected',ink,.14,4),f('selected+hover',ink,.18,4)])
            # Avoid an opaque Breeze fallback on popup heading/footer bands,
            # menus and embedded toolbars. Keep all geometry hints valid.
            save('widgets/plasmoidheading.svg',[f('header',ink,.03,0,margin=8),f('footer',ink,.03,0,margin=8)],
                 ''.join(f'<rect id="hint-{side}-margin" x="{90+i*12}" y="98" width="8" height="8" fill="#ff00ff"/>' for i,side in enumerate(('top','right','bottom','left'))))
            save('widgets/toolbar.svg',[f('',ink,.03,0,margin=4)])
            save('widgets/menubaritem.svg',[f('normal',ink,0,4),f('hover',ink,.10,4),f('pressed',ink,.16,4)])
            # PlasmaExtras.Highlight may use listitem/margins-highlight rather
            # than viewitem. Supply all published listitem states instead of
            # falling back to a solid Breeze highlight.
            save('widgets/listitem.svg',[f('normal',ink,0,4),f('hover',ink,.10,4),
                 f('pressed',ink,.16,4),f('section',ink,.03,0)],
                 f'<rect id="separator" x="90" y="12" width="32" height="1" fill="#{ink}" fill-opacity=".12"/>'
                 '<rect id="hint-stretch-borders" x="130" y="12" width="2" height="2" fill="#ff00ff"/>')
            # This asset is not a FrameSvg: four corner margin triangles and
            # one fill element, as required by the Plasma theme specification.
            write(directory/'widgets/margins-highlight.svg',
                  '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">\n'
                  + ''.join(f'<path id="{name}" d="{path}" fill="#{ink}" fill-opacity=".10"/>'
                            for name,path in [('topleft','M0 6 L6 0 L6 6 Z'),('topright','M26 0 L32 6 L26 6 Z'),
                                              ('bottomleft','M0 26 L6 26 L6 32 Z'),('bottomright','M26 26 L32 26 L26 32 Z')])
                  + f'<rect id="fill" x="6" y="6" width="20" height="20" fill="#{ink}" fill-opacity=".10"/></svg>\n')
            # Button mask states are geometry masks and must remain opaque.
            save('widgets/button.svg',[f('normal',ink,.03,6),f('pressed',ink,.16,6),
                 f('hover',ink,.085,6),f('focus',ink,0,6,p['accent']),f('shadow',ink,0,6),
                 f('toolbutton-pressed',ink,.16,6),f('toolbutton-hover',ink,.085,6),f('toolbutton-focus',ink,.03,6,p['accent']),
                 f('mask-normal','FFFFFF',1,6,mask=True),f('mask-pressed','FFFFFF',1,6,mask=True)])
def package_preview(path,p):
    """Original palette illustration for Plasma's theme selector (RGB PNG)."""
    width,height=480,270
    pixels=bytearray(width*height*3)
    def rect(x,y,w,h,color):
        ink=bytes.fromhex(color)
        for row in range(y,y+h):
            offset=(row*width+x)*3
            pixels[offset:offset+w*3]=ink*w
    # Muted desktop gradient, one file-manager-like window and a floating panel.
    for y in range(height):
        t=y/(height-1)
        bg=bytes(round(a*(1-t)+b*t) for a,b in zip(bytes.fromhex('486878'),bytes.fromhex('253943')))
        pixels[y*width*3:(y+1)*width*3]=bg*width
    rect(53,34,374,198,'34434A')
    rect(57,30,366,198,p['window'])
    rect(57,30,366,43,p['elevated'])
    rect(146,73,277,155,p['view'])
    rect(145,73,1,155,p['border'])
    for x in (382,394,406):
        rect(x,36,7,7,p['secondary'])
    for x in (67,87,107):
        rect(x,54,13,12,p['window'])
        rect(x+4,58,5,4,p['secondary'])
    rect(130,53,250,13,p['window'])
    for i in range(6):
        rect(67,83+20*i,8,8,p['secondary'])
        rect(83,85+20*i,44 if i%2 else 50,4,p['secondary'])
    for i in range(6):
        x=167+84*(i%3)
        y=86+62*(i//3)
        rect(x+4,y,20,5,p['accent'])
        rect(x,y+5,37,23,p['accent'])
        rect(x-2,y+34,42,3,p['secondary'])
    rect(94,242,292,20,p['elevated'])
    for x in range(104,180,17):
        rect(x,247,10,10,p['accent'] if x==104 else p['secondary'])
    for x in (343,356,369):
        rect(x,249,7,6,p['secondary'])
    def chunk(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data)&0xffffffff)
    rows=b''.join(b'\x00'+pixels[y*width*3:(y+1)*width*3] for y in range(height))
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,2,0,0,0))+
                     chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))

def make_global_theme(mode,p):
    # A stable style ID resolves a previously generated user-local variant,
    # or the RPM's pristine fallback when the user has not customized it.
    base=ASSETS/'plasma'/('Abstract-'+mode)
    custom=base.with_name(base.name+'-Custom')
    if custom.exists(): shutil.rmtree(custom)
    shutil.copytree(base,custom)
    meta=json.loads((custom/'metadata.json').read_text())
    meta['KPlugin'].update(Id=custom.name,Name=f'Abstract {mode} (Custom)')
    write(custom/'metadata.json',json.dumps(meta,indent=2)+'\n')
    write(custom/'.abstract-generated','AbstractTransparencySettings')
    write(custom/'.abstract-fallback','AbstractDefaultFallback')
    root=ASSETS/'look-and-feel'/('org.abstract.'+mode.lower())
    if root.exists(): shutil.rmtree(root)
    meta={'KPackageStructure':'Plasma/LookAndFeel','KPlugin':{
        'Id':root.name,'Name':'Abstract '+mode,
        'Description':'Abstract neutral appearance with configurable frosted surfaces',
        'Version':'0.5.0','License':'GPL-3.0-or-later'}}
    write(root/'metadata.json',json.dumps(meta,indent=2)+'\n')
    # Appearance only. Do not provide wallpaper, icon themes, fonts, button
    # placement, desktop layout, splash, or login screen settings.
    write(root/'contents/defaults',f"""[kdeglobals][General]
ColorScheme=Abstract{mode}

[kdeglobals][KDE]
widgetStyle=Abstract

[plasmarc][Theme]
name=Abstract-{mode}-Custom

[kwinrc][org.kde.kdecoration2]
library=org.kde.abstract
theme=Abstract
NoPlugin=false
""")
    # Also provide a self-contained scheme for native light/dark classification.
    shutil.copyfile(ASSETS/'colors'/f'Abstract{mode}.colors',root/'contents/colors')
    package_preview(root/'contents/previews/preview.png',p)

for mode,p in PALETTES.items():
    write(ASSETS/'colors'/f'Abstract{mode}.colors',scheme(mode,p))
    make_theme(mode,p)
    make_global_theme(mode,p)
