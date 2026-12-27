#!/usr/bin/env python3
"""Offline tests for RPM publication logic; mock/rpm here are test doubles, not Fedora."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
MOCK = r'''#!/usr/bin/env python3
import json, os, pathlib, sys
a=sys.argv[1:]
release=a[a.index('-r')+1].split('-')[1]
with open(os.environ['COMMAND_LOG'], 'a') as f:
    f.write(json.dumps(a)+'\n')
required=['--disablerepo=*','--enablerepo=fedora','--disable-plugin=root_cache',
          '--no-bootstrap-image']
assert all(opt in a for opt in required), a
expected_cache=os.environ['EXPECTED_CACHE']
assert expected_cache in a, a
assert sum(opt in a for opt in ('--enable-plugin=yum_cache','--disable-plugin=yum_cache'))==1, a
assert '--enable-plugin=root_cache' not in a and '--offline' not in a, a
assert not any('updates' in x for x in a), a
if '--resultdir' in a:
    out=pathlib.Path(a[a.index('--resultdir')+1])
    out.mkdir(parents=True,exist_ok=True)
if '--buildsrpm' in a:
    (out/f'abstract-0.5.0-20.fc{release}.src.rpm').touch()
elif '--rebuild' in a:
    names=['abstract','abstract-debuginfo']
    if os.environ.get('FAIL_MODE')=='extra': names.append('abstract-style')
    if os.environ.get('FAIL_MODE')=='missing': names.remove('abstract')
    for name in names:
        dist='99' if name=='abstract' and os.environ.get('FAIL_MODE')=='wrong-dist' else release
        (out/f'{name}-0.5.0-20.fc{dist}.x86_64.rpm').touch()
elif '--install' in a:
    assert '--no-bootstrap-chroot' in a
    files=[pathlib.Path(x) for x in a[a.index('--install')+1:]]
    assert all(p.is_file() for p in files)
    assert not any('debuginfo' in str(p) or '.src.rpm' in str(p) for p in files)
    if os.environ.get('FAIL_MODE')=='install' and release=='45':
        print('nothing provides libQt6Core.so.6(Qt_6.12)(64bit)',file=sys.stderr)
        sys.exit(1)
elif '--chroot' in a:
    assert 'rpm -q -- ' in a[-1]
    if os.environ.get('FAIL_MODE')=='query' and release=='45':
        sys.exit(1)
'''
RPM = r'''#!/usr/bin/env python3
import os, pathlib, sys
file=pathlib.Path(sys.argv[-1]).name
nevra, arch, _=file.rsplit('.',2)
name, version, rel=nevra.rsplit('-',2)
old=('abstract-style','abstract-decoration','abstract-theme')
mode=os.environ.get('FAIL_MODE')
if '-qpR' in sys.argv:
    print('libQt6Core.so.6(Qt_6.11)(64bit)')
elif '--obsoletes' in sys.argv:
    for item in old:
        if mode!='obsoletes' or item!='abstract-theme':
            print(f'{item} < 0.2.2')
elif '--provides' in sys.argv:
    for item in old:
        if mode!='provides' or item!='abstract-theme':
            print(f'{item} = {version}-{rel}')
elif '-qpl' in sys.argv:
    paths=['/usr/lib64/qt6/plugins/styles/libabstractstyle.so', '/usr/lib64/qt6/plugins/kstyle_config/abstractstyleconfig.so', '/usr/lib64/qt6/plugins/org.kde.kdecoration3/org.kde.abstract.so', '/usr/bin/abstract-settings', '/usr/bin/abstract-gallery', '/usr/libexec/abstract-transparency', '/usr/share/applications/abstract-settings.desktop', '/usr/share/kstyle/themes/abstract.themerc', '/usr/share/color-schemes/AbstractLight.colors', '/usr/share/color-schemes/AbstractDark.colors', '/usr/share/plasma/desktoptheme/Abstract-Light/metadata.json', '/usr/share/plasma/desktoptheme/Abstract-Dark/metadata.json', '/usr/share/plasma/desktoptheme/Abstract-Light-Custom/metadata.json', '/usr/share/plasma/desktoptheme/Abstract-Dark-Custom/metadata.json', '/usr/share/plasma/look-and-feel/org.abstract.light/metadata.json', '/usr/share/plasma/look-and-feel/org.abstract.light/contents/defaults', '/usr/share/plasma/look-and-feel/org.abstract.dark/metadata.json', '/usr/share/plasma/look-and-feel/org.abstract.dark/contents/defaults']
    for item in paths:
        if mode!='contents' or not item.endswith('abstractstyleconfig.so'):
            print(item)
else:
    print(name,version,rel,arch)
'''

class PolicyTests(unittest.TestCase):
    def exercise(self, mode='', args=()):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d); project=base/'project'
            project.mkdir()
            for filename in ('build-rpm.sh','scripts/fedora-release-rpm.sh','packaging/abstract.spec'):
                dst=project/filename; dst.parent.mkdir(exist_ok=True,parents=True)
                shutil.copy2(ROOT/filename,dst)
            (project/'Dists').mkdir()
            (project/'Dists/previous.rpm').touch()
            for release in ('44','45'):
                for name in ('abstract','abstract-style','abstract-decoration','abstract-theme'):
                    arch='noarch' if name=='abstract-theme' else 'x86_64'
                    (project/f'Dists/{name}-0.2.1-1.fc{release}.{arch}.rpm').touch()
            binpath=base/'bin'; binpath.mkdir()
            for name, program in [('mock',MOCK),('rpm',RPM)]:
                p=binpath/name;p.write_text(program);p.chmod(0o755)
            log=base/'commands.jsonl'
            tmp=base/'tmp';tmp.mkdir()
            env=dict(os.environ,PATH=str(binpath)+os.pathsep+os.environ['PATH'],
                     COMMAND_LOG=str(log),FAIL_MODE=mode,TMPDIR=str(tmp),
                     EXPECTED_CACHE=('--disable-plugin=yum_cache' if '--clean' in args
                                     else '--enable-plugin=yum_cache'))
            res=subprocess.run(['bash','build-rpm.sh',*args],cwd=project,env=env,
                               stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
            commands=[json.loads(line) for line in log.read_text().splitlines()] if log.exists() else []
            published=sorted(p.name for p in (project/'Dists').glob('*.rpm'))
            archived=sorted(p.name for p in (project/'Dists/archive').rglob('*.rpm'))
            return res,commands,published,archived

    def test_both_targets_default(self):
        result,cmds,published,archived=self.exercise()
        self.assertEqual(result.returncode,0,result.stdout)
        self.assertEqual(published,['abstract-0.5.0-20.fc44.x86_64.rpm','abstract-0.5.0-20.fc45.x86_64.rpm','previous.rpm'])
        self.assertEqual(len(archived),8)
        self.assertIn('previous.rpm',published)
        for release in ('44','45'):
            relevant=[c for c in cmds if f'fedora-{release}-x86_64' in c]
            build=next(c for c in relevant if '--rebuild' in c)
            verify=next(c for c in relevant if '--init' in c)
            install=next(c for c in relevant if '--install' in c)
            self.assertNotEqual(next(x for x in build if x.startswith('--uniqueext=')),
                                next(x for x in verify if x.startswith('--uniqueext=')))
            self.assertLess(relevant.index(verify),relevant.index(install))
            self.assertEqual(len(install[install.index('--install')+1:]),1)

    def test_release_flag_still_accepted(self):
        result,cmds,published,archived=self.exercise(args=('45','--release-repos','45'))
        self.assertEqual(result.returncode,0,result.stdout)
        self.assertEqual(sum('--rebuild' in c for c in cmds),1)
        self.assertEqual(len(published),6)
        self.assertEqual(len(archived),4)
        self.assertTrue(all('.fc45.' in item for item in archived))

    def test_clean_skips_package_cache_everywhere(self):
        result,cmds,published,archived=self.exercise(args=('45','--clean'))
        self.assertEqual(result.returncode,0,result.stdout)
        self.assertTrue(cmds)
        self.assertTrue(all('--disable-plugin=yum_cache' in c for c in cmds))
        self.assertTrue(all('--disable-plugin=root_cache' in c for c in cmds))
        self.assertEqual(sum('--rebuild' in c for c in cmds),1)
        self.assertEqual(len(published),6)
        self.assertEqual(len(archived),4)
        build=next(c for c in cmds if '--rebuild' in c)
        verify=next(c for c in cmds if '--init' in c)
        self.assertNotEqual(next(x for x in build if x.startswith('--uniqueext=')),
                            next(x for x in verify if x.startswith('--uniqueext=')))

    def test_failure_does_not_publish_even_first_successful_target(self):
        for mode in ('install','query','wrong-dist','missing','extra','obsoletes','provides','contents'):
            with self.subTest(mode=mode):
                result,cmds,published,archived=self.exercise(mode)
                self.assertNotEqual(result.returncode,0,result.stdout)
                self.assertEqual(len(published),9)
                self.assertFalse(any('0.5.0' in item for item in published))
                self.assertEqual(archived,[])

if __name__=='__main__':
    unittest.main()
