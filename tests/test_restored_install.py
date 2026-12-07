import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import tempfile
import unittest
from unittest.mock import patch
import install_restored_artwork as installer

class RestoredInstall(unittest.TestCase):
    def test_stale_and_unapproved_art_cannot_install(self):
        with tempfile.TemporaryDirectory() as folder:
            project=Path(folder);art=project/'art.png';art.write_bytes(b'reviewed')
            digest=installer.sha(art)
            asset={'art':'art.png','import_approved':True,'reviewed_art_sha256':digest}
            record={'key':'texture','art_sha256':digest,'reviewed_art_sha256':digest,'full_artwork_rgb':True,'alpha':'original'}
            self.assertEqual(installer.validate_review(record,asset,project),art.resolve())
            asset['atlas_layout']={'canvas':[8,4],'regions':[]}
            with self.assertRaisesRegex(ValueError,'atlas layout'):installer.validate_review(record,asset,project)
            del asset['atlas_layout']
            asset['kind']='hud';asset['alpha']='artwork';record['alpha']='artwork'
            asset['preserve_hud_halo']=True
            with self.assertRaisesRegex(ValueError,'halo mode'):installer.validate_review(record,asset,project)
            record['preserve_hud_halo']=True
            self.assertEqual(installer.validate_review(record,asset,project),art.resolve())
            asset['import_approved']=False
            with self.assertRaises(ValueError):installer.validate_review(record,asset,project)
            asset['import_approved']=True;art.write_bytes(b'unreviewed edit')
            with self.assertRaises(ValueError):installer.validate_review(record,asset,project)

    def test_partial_replace_failure_restores_all_targets(self):
        with tempfile.TemporaryDirectory() as folder:
            project=Path(folder);changes=[]
            for i in range(2):
                source=project/f'new{i}';target=project/f'old{i}'
                source.write_bytes(b'new'+bytes([i]));target.write_bytes(b'old'+bytes([i]))
                changes.append((source,target))
            untouched=project/'save.sav';untouched.write_bytes(b'progress')
            replace=installer.os.replace;calls=[]
            def fail_second(source,target):
                calls.append(target)
                if len(calls)==2:raise OSError('simulated replacement failure')
                replace(source,target)
            with patch.object(installer.os,'replace',side_effect=fail_second):
                with self.assertRaises(OSError):installer.replace_with_rollback(changes,project/'backup',lambda:None)
            for i,(_,target) in enumerate(changes):self.assertEqual(target.read_bytes(),b'old'+bytes([i]))
            self.assertEqual(untouched.read_bytes(),b'progress')
            self.assertTrue((project/'backup/prior-0-old0').is_file())

    def test_post_install_guard_failure_rolls_back(self):
        with tempfile.TemporaryDirectory() as folder:
            project=Path(folder);source=project/'new';target=project/'old'
            source.write_bytes(b'new');target.write_bytes(b'old');calls=[]
            def guard():
                calls.append(True)
                if len(calls)==2:raise RuntimeError('game opened during install')
            with self.assertRaises(RuntimeError):installer.replace_with_rollback([(source,target)],project/'backup',guard)
            self.assertEqual(target.read_bytes(),b'old')

if __name__=='__main__':unittest.main()
