from pathlib import Path
import importlib.util,json,os,sys,tempfile,unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'launcher/linux'))
import installation,update,support
spec=importlib.util.spec_from_file_location('managed',Path(__file__).resolve().parents[1]/'launcher/recomplauncher.py')
managed=importlib.util.module_from_spec(spec);spec.loader.exec_module(managed)
from test_release_update import Updates,p,publisher

class Managed(unittest.TestCase):
    def test_windows_profile(self):
        profile=json.loads(Path(managed.__file__).with_name('recomplauncher.json').read_text())
        self.assertNotIn('repo',profile)
        self.assertEqual(profile['start']['opens'],'game')
        self.assertEqual(profile['start']['args'][-1],'play')
        self.assertEqual(profile['folders']['game'],[{'path':'{data}/assets'}])
        self.assertTrue(profile['settings'])
        self.assertEqual(profile['saves'],['{data}/GameData/hdd','{data}/GameData/settings.toml'])

    def test_local_library_data(self):
        with tempfile.TemporaryDirectory() as temp:
            package=Path(temp).resolve()
            with patch.dict(os.environ,{'RECOMPLAUNCHER':'1','RECOMPLAUNCHER_DATA':str(package/'recompdata')}):
                self.assertEqual(managed.managed_root(package),package/'recompdata')
                for unsafe in (package,package.parent,package/'tools',package/'GameData'):
                    os.environ['RECOMPLAUNCHER_DATA']=str(unsafe)
                    with self.assertRaises(ValueError):managed.managed_root(package)

    def test_clean_upgrade_failure_and_preservation(self):
        with tempfile.TemporaryDirectory() as temp:
            base=Path(temp);package=base/'package';receipt=Updates().release(package,'0.1.1');root=base/'managed';root.mkdir()
            with patch.dict(os.environ,{'RECOMPLAUNCHER':'1','RECOMPLAUNCHER_DATA':str(root)}):
                self.assertEqual(managed.managed_root(package),root.resolve())
                self.assertIsNone(update.check(root))
            with patch.dict(os.environ,{'RECOMPLAUNCHER':'0'}):
                with self.assertRaises(ValueError):managed.managed_root(package)
            def import_iso(root,game,*args):
                (root/'assets').mkdir();(root/'assets/game.iso').write_bytes(game.read_bytes())
            iso=base/'selected.iso';iso.write_bytes(b'synthetic-disc')
            def helper():
                cache=root/'GameData/cache';cache.mkdir(exist_ok=True);(cache/'shader-install-v1.txt').write_text('v1:fixture');return 0
            with patch.object(installation,'validate'),patch.object(installation,'import_iso',side_effect=import_iso) as importer:
                managed.prepare(package,root,iso,helper);self.assertEqual(importer.call_count,1)
                keep=['assets/game.iso','GameData/hdd/save','GameData/settings.toml','GameData/textures/replacement/a.dds','GameData/cache/user-cache']
                for name in keep[1:]:
                    f=root/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(b'keep-'+name.encode())
                hashes={name:p.digest(root/name) for name in keep}
                (package/'Precog Edition Launcher.exe').write_bytes(b'updated');(package/p.MANIFEST).unlink();publisher.ledger(package,'0.1.2',receipt)
                with self.assertRaises(ValueError):managed.play(package,root)
                with self.assertRaises(ValueError):managed.prepare(package,root,None,lambda:1)
                self.assertFalse((root/'GameData/recomplauncher-ready.json').exists())
                managed.prepare(package,root,None,helper);self.assertEqual(importer.call_count,1)
                self.assertEqual(hashes,{name:p.digest(root/name) for name in keep})
                with patch.object(managed.subprocess,'call',return_value=0) as call:
                    self.assertEqual(managed.play(package,root),0);self.assertEqual(call.call_args.kwargs['cwd'],root/'GameData')
                (package/'GameData/MinorityReport.exe').write_bytes(b'corrupt')
                before=p.digest(root/'GameData/MinorityReport.exe')
                with self.assertRaises(ValueError):managed.sync(package,root)
                self.assertEqual(before,p.digest(root/'GameData/MinorityReport.exe'))
                self.assertGreaterEqual((root/'GameData/MinorityReport.dll').stat().st_mtime_ns,(root/'GameData/MinorityReport.exe').stat().st_mtime_ns)
    def test_support_report(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);(root/'GameData').mkdir()
            for name in ['MinorityReport.exe','MinorityReport.dll']:(root/'GameData'/name).write_bytes(b'fixture')
            code=support.run(root,[sys.executable,'-c','print("support fixture");raise SystemExit(7)'],dict(os.environ))
            self.assertEqual(code,7);report=next((root/'GameData/logs').glob('support-*')).read_text()
            self.assertIn('support fixture',report);self.assertIn('Exit 7',report);self.assertIn('SHA256',report)
            import io
            class FullDisk(io.StringIO):
                def write(self,text):
                    if 'flood' in text:raise OSError('synthetic full disk')
                    return super().write(text)
            original=Path.open
            def open_file(path,*args,**kwargs):
                return FullDisk() if path.name.startswith('support-') else original(path,*args,**kwargs)
            with patch.object(Path,'open',open_file):
                with self.assertRaisesRegex(OSError,'diagnostic report could not be completed'):
                    support.run(root,[sys.executable,'-c','print("flood"*500000)'],dict(os.environ))

if __name__=='__main__':unittest.main()
