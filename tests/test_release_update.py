from pathlib import Path
import importlib.util,json,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('publisher',ROOT/'tools/prepare_release_update.py')
publisher=importlib.util.module_from_spec(spec);spec.loader.exec_module(publisher)
p=publisher.protocol

class Updates(unittest.TestCase):
    def release(self,root,version):
        root.mkdir();(root/'GameData').mkdir()
        for name in ['Play Precog Edition.exe','Precog Edition Launcher.exe','GameData/Precog Update.exe','GameData/MinorityReport.exe','GameData/MinorityReport.dll','GameData/Precog Shader Prep.exe']:(root/name).write_text(name+('new' if version=='0.2.0' and name.endswith('Launcher.exe') else 'same'))
        evidence=root/'evidence.log';evidence.write_text('fixture verification')
        proof=dict(build_passed=True,windows_startup_passed=True,scope='Synthetic test only',verified_exe_sha256=p.digest(root/'GameData/MinorityReport.exe'),verified_dll_sha256=p.digest(root/'GameData/MinorityReport.dll'),build_log=dict(path=str(evidence),sha256=p.digest(evidence)),startup_log=dict(path=str(evidence),sha256=p.digest(evidence)))
        receipt=root/'receipt.json';receipt.write_text(json.dumps(proof));publisher.ledger(root,version,receipt)
        return receipt

    def test_delta_and_failures(self):
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);old=base/'old';new=base/'new';self.release(old,'0.1.0');receipt=self.release(new,'0.2.0')
            offer=publisher.delta(new,old/p.MANIFEST,base/'delta');archive=base/'delta'/offer['archive']
            import zipfile
            with zipfile.ZipFile(archive) as z:self.assertEqual(set(z.namelist()),{p.MANIFEST,'Precog Edition Launcher.exe'})
            for scenario in ['success','rollback','modified','corrupt','unverified']:
                import shutil
                root=base/scenario;shutil.copytree(old,root);(root/'assets').mkdir();(root/'assets/game.iso').write_text('keep')
                if scenario=='modified':(root/'Precog Edition Launcher.exe').write_text('user change')
                current=dict(offer)
                if scenario=='corrupt':current['sha256']='0'*64
                if scenario=='unverified':
                    meta=p.read_json(root/p.MANIFEST);meta['windows_startup_passed']=False;(root/p.MANIFEST).write_text(json.dumps(meta))
                calls=0
                def guard():
                    nonlocal calls
                    calls+=1
                    if scenario=='rollback' and calls==3:raise OSError('Injected interruption')
                if scenario=='success':p.apply(root,archive,current,guard);self.assertEqual(p.manifest(root/p.MANIFEST)['version'],'0.2.0')
                else:
                    with self.assertRaises((ValueError,OSError)):p.apply(root,archive,current,guard)
                    if scenario=='rollback':self.assertEqual(p.digest(root/'Precog Edition Launcher.exe'),p.digest(old/'Precog Edition Launcher.exe'))
                p.finish(root);self.assertFalse((root/'.precog-update').exists());self.assertEqual((root/'assets/game.iso').read_text(),'keep')
                if scenario=='success':self.assertEqual(list(root.glob('.precog-update-*')),[])
            # Publisher rejects a changed binary even if a prior receipt says it passed.
            (new/p.MANIFEST).unlink();(new/'GameData/MinorityReport.dll').write_text('unverified binary')
            with self.assertRaises(ValueError):publisher.ledger(new,'0.2.1',receipt)

    def test_paths(self):
        self.assertTrue(p.owned('GameData/pipeline-recipes/0123456789abcdef.pso'))
        self.assertFalse(p.owned('GameData/pipeline-recipes/arbitrary.exe'))
        self.assertTrue(p.owned("GameData/d3dcompiler_47.dll"))
        self.assertFalse(p.owned("GameData/arbitrary.dll"))
        for name in ['../escape','/escape','GameData/CON','GameData/a:stream','GameData/a\\b']:
            with self.assertRaises(ValueError):p.safe(Path('.'),name)
        for name in ['assets/game.iso','GameData/hdd/save','GameData/settings.toml','GameData/textures/replacement/a.dds']:self.assertFalse(p.owned(name))

if __name__=='__main__':unittest.main()
