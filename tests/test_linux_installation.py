from pathlib import Path
import hashlib,importlib.util,json,os,struct,sys,tempfile,threading,unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'launcher/linux'))
import installation as i
import launch

class Installation(unittest.TestCase):
    def image(self,path,xbe,partition=0):
        volume=bytearray(2048);volume[:20]=volume[0x7ec:]=b'MICROSOFT*XBOX*MEDIA';struct.pack_into('<II',volume,20,33,2048)
        table=bytearray(2048);struct.pack_into('<II',table,4,34,len(xbe));table[13]=11;table[14:25]=b'default.xbe'
        with path.open('wb') as f:f.seek(partition+65536);f.write(volume);f.write(table);f.write(xbe)
        return path
    def test_disc_copy_and_cancel(self):
        with tempfile.TemporaryDirectory() as temp:
            base=Path(temp);root=base/'portable';root.mkdir();xbe=b'XBEH synthetic supported fixture';old=i.XBE_SHA1;i.XBE_SHA1=hashlib.sha1(xbe).hexdigest()
            try:
                for partition in (0,0x18300000):self.assertEqual(i.read_xbe(self.image(base/f'{partition}.iso',xbe,partition)),xbe)
                iso=base/'0.iso';cancel=threading.Event()
                def progress(text):
                    if text.startswith('Copying'):cancel.set()
                with self.assertRaises(i.Cancelled):i.import_iso(root,iso,progress,cancel)
                self.assertIsNone(i.source(root));self.assertEqual(list((root/'assets').iterdir()),[])
                cancel.clear();i.import_iso(root,iso,lambda _:None,cancel)
                self.assertEqual((root/'assets/0.iso').read_bytes(),iso.read_bytes())
                with self.assertRaises(ValueError):i.import_iso(root,iso,lambda _:None,cancel)
                bad=base/'bad.iso';bad.write_bytes(b'bad')
                with self.assertRaises(ValueError):i.validate(bad)
            finally:i.XBE_SHA1=old
    def test_installation_receipts(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);game=root/'GameData';(game/'cache').mkdir(parents=True);(game/'shader-sources').mkdir();(root/'assets').mkdir()
            for name in ('MinorityReport.exe','MinorityReport.dll','Precog Shader Prep.exe'):(game/name).write_bytes(b'fixture')
            (game/'shader-sources/a.hlsl').write_text('fixture');(root/'proton').write_text('fixture')
            xbe=b'fixture';(root/'assets/default.xbe').write_bytes(xbe);old=i.XBE_SHA1;i.XBE_SHA1=hashlib.sha1(xbe).hexdigest()
            argv=[str(root/'proton'),'run',str(game/'MinorityReport.exe')];cancel=threading.Event()
            def helper(*args):
                (game/'cache/shader-install-v1.txt').write_text('v1:'+'a'*40+':'+'b'*40);return 0
            try:
                self.assertFalse(i.ready(root,argv));i.install(root,argv,{},None,lambda _:None,cancel,helper);self.assertTrue(i.ready(root,argv))
                (game/'MinorityReport.dll').write_bytes(b'changed');self.assertFalse(i.ready(root,argv))
                with self.assertRaises(ValueError):i.install(root,argv,{},None,lambda _:None,cancel,lambda *args:1)
                self.assertFalse(i.ready(root,argv));i.install(root,argv,{},None,lambda _:None,cancel,helper);self.assertTrue(i.ready(root,argv))
                cancel.set()
                with self.assertRaises(i.Cancelled):i.install(root,argv,{},None,lambda _:None,cancel,helper)
                self.assertFalse(i.ready(root,argv))
            finally:i.XBE_SHA1=old
    def test_command_paths_with_spaces(self):
        with tempfile.TemporaryDirectory(prefix='precog spaces ') as temp:
            root=Path(temp);(root/'GameData').mkdir();(root/'steam/steamapps').mkdir(parents=True)
            for name in ('MinorityReport.exe','MinorityReport.dll'):(root/'GameData'/name).write_text('fixture')
            proton=root/'proton';proton.write_text('fixture');proton.chmod(0o755)
            argv,env=launch.command(root,{'PRECOG_STEAM':str(root/'steam'),'PRECOG_PROTON':str(proton)})
            self.assertEqual(argv,[str(proton.resolve()),'run',str(root.resolve()/'GameData/MinorityReport.exe')]);self.assertEqual(env['STEAM_COMPAT_DATA_PATH'],str(root.resolve()/'.proton'))

if __name__=='__main__':unittest.main()
