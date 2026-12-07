import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from PIL import Image
import prepare_restored_textures as importer

class RestoredImport(unittest.TestCase):
    def test_hud_fitting_preserves_opted_in_soft_halo_with_both_offsets(self):
        packer=importer.root/'generated/private/hd_textures/restore.exe'
        header=[0]*32;header[0]=0x20534444;header[1]=124;header[3]=header[4]=64;header[7]=1
        header[19]=32;header[20]=0x41;header[22:27]=[32,0xff0000,0xff00,0xff,0xff000000]
        original=Image.new('RGBA',(64,64),(0,0,0,0));original.paste((40,50,60,255),(20,20,44,44))
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder)/'base.dds';art=Path(folder)/'art.png';out=Path(folder)/'stage';out.mkdir()
            base.write_bytes(struct.pack('<32I',*header)+original.tobytes('raw','BGRA'))
            original_hash=importer.sha(base)
            for start in (2,12):
                picture=Image.new('RGBA',(32,32),(0,255,0,0))
                picture.paste((30,180,220,64),(max(0,start-3),max(0,start-3),start+11,start+11))
                picture.paste((180,120,70,255),(start,start,start+8,start+8));picture.save(art)
                for preserve in (False,True):
                    with self.subTest(start=start,preserve=preserve):
                        asset=dict(key='fixture',kind='hud',alpha='artwork',fit_hud_bounds=True,
                                   preserve_hud_halo=preserve,reviewed_art_sha256=importer.sha(art))
                        record=importer.stage_asset(asset,art,base,dict(file='fixture.dds',sha256=importer.sha(base)),out,packer)
                        data=(out/'fixture.dds').read_bytes()
                        result=Image.frombytes('RGBA',(64,64),data[128:128+64*64*4],'raw','BGRA')
                        self.assertEqual(record['preserve_hud_halo'],preserve)
                        bounds=result.getchannel('A').point(lambda a:255 if a>127 else 0).getbbox()
                        self.assertTrue(all(abs(a-b)<=1 for a,b in zip(bounds,(20,20,44,44))))
                        alpha=result.getpixel((16,32))[3]
                        if preserve:self.assertTrue(0<alpha<128,'Soft halo outside alignment bounds was lost')
                        else:self.assertEqual(alpha,0)
                        self.assertEqual(result.getpixel((32,32)),(180,120,70,255))
            self.assertEqual(importer.sha(base),original_hash)

    def test_atlas_components_keep_native_positions_and_reject_overlap(self):
        picture=Image.new('RGB',(12,6),(0,0,0))
        picture.paste((200,50,30),(1,1,5,3));picture.paste((10,90,170),(8,2,11,6))
        layout={'canvas':[8,4],'regions':[
            {'source':[1,1,5,3],'target':[0,0,8,1]},
            {'source':[8,2,11,6],'target':[2,2,4,4]}]}
        raw=importer.material_pixels(picture,32,16,layout)
        result=Image.frombytes('RGBA',(32,16),raw,'raw','BGRA')
        self.assertEqual(result.getpixel((31,3)),(200,50,30,255))
        self.assertEqual(result.getpixel((8,8)),(10,90,170,255))
        self.assertEqual(result.getpixel((16,8)),(0,0,0,255))
        layout['regions'][1]['target']=[1,0,3,2]
        with self.assertRaisesRegex(ValueError,'overlap'):importer.material_pixels(picture,32,16,layout)
        layout['regions'][1]['target']=[2,2,9,4]
        with self.assertRaisesRegex(ValueError,'outside'):importer.material_pixels(picture,32,16,layout)

    def test_menu_cutout_keeps_original_bounds_and_full_mips(self):
        packer=importer.root/'generated/private/hd_textures/restore.exe'
        header=[0]*32;header[0]=0x20534444;header[1]=124;header[3]=header[4]=8;header[7]=1
        header[19]=32;header[20]=0x41;header[22:27]=[32,0xff0000,0xff00,0xff,0xff000000]
        original=Image.new('RGBA',(8,8),(10,20,30,0))
        for y in range(1,7):
            for x in range(1,7):original.putpixel((x,y),(10,20,30,255))
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder)/'base.dds';art=Path(folder)/'art.png';out=Path(folder)/'stage';out.mkdir()
            base.write_bytes(struct.pack('<32I',*header)+original.tobytes('raw','BGRA'))
            picture=Image.new('RGBA',(20,20),(0,255,255,0))
            for y in range(4,16):
                for x in range(5,17):picture.putpixel((x,y),(180,120,70,255))
            picture.save(art)
            asset=dict(key='fixture',kind='hud',alpha='artwork',fit_hud_bounds=True,reviewed_art_sha256=importer.sha(art))
            row=dict(file='fixture.dds',sha256=importer.sha(base))
            record=importer.stage_asset(asset,art,base,row,out,packer)
            data=(out/'fixture.dds').read_bytes()
            self.assertEqual(record['mips'],4)
            packed_header=struct.unpack('<32I',data[:128])
            self.assertEqual(packed_header[2]&0x20000,0x20000)
            self.assertEqual(packed_header[27]&0x401008,0x401008)
            result=Image.frombytes('RGBA',(8,8),data[128:384],'raw','BGRA')
            self.assertEqual(result.getchannel('A').point(lambda a:255 if a>127 else 0).getbbox(),(1,1,7,7))
            self.assertEqual(result.getpixel((4,4)),(180,120,70,255))
            self.assertEqual(importer.sha(base),row['sha256'])

    def test_hidden_cutout_rgb_cannot_color_visible_edges(self):
        with tempfile.TemporaryDirectory() as folder:
            art=Path(folder)/'cutout.png';raw=Path(folder)/'resized.bgra'
            picture=Image.new('RGBA',(5,5),(0,255,255,0));picture.putpixel((2,2),(180,120,70,255));picture.save(art)
            importer.resize_cutout(art,raw,'scale=16:16:flags=lanczos')
            result=Image.frombytes('RGBA',(16,16),raw.read_bytes(),'raw','BGRA')
            visible=[p for p in result.get_flattened_data() if p[3]>32]
            self.assertTrue(visible)
            for p in visible:
                self.assertLessEqual(max(abs(a-b) for a,b in zip(p[:3],(180,120,70))),5)

    def test_material_color_is_not_destroyed_by_art_alpha(self):
        picture=Image.new('RGBA',(2,2),(130,70,30,0))
        raw=importer.material_pixels(picture,8,8)
        self.assertEqual(raw,bytes([30,70,130,255])*64)

    def test_only_unchanged_reviewed_art_is_eligible(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder);art=root/'art.png';art.write_bytes(b'reviewed bytes')
            asset={'art':'art.png','status':'user-approved appearance'}
            with patch.object(importer,'root',root):
                self.assertIsNone(importer.reviewed_art(asset))
                asset['import_approved']=True
                with self.assertRaises(ValueError):importer.reviewed_art(asset)
                asset['reviewed_art_sha256']=importer.sha(art)
                self.assertEqual(importer.reviewed_art(asset),art.resolve())
                art.write_bytes(b'changed bytes')
                with self.assertRaises(ValueError):importer.reviewed_art(asset)

    def test_packer_retains_actual_artwork_at_native_mip(self):
        packer=importer.root/'generated/private/hd_textures/restore.exe'
        self.assertTrue(packer.is_file(),'Build restore.exe before running integration fixture')
        h=[0]*32;h[0]=0x20534444;h[1]=124;h[3]=h[4]=8;h[7]=4
        h[19]=32;h[20]=0x41;h[22:27]=[32,0xff0000,0xff00,0xff,0xff000000]
        baseline=struct.pack('<32I',*h)+bytes([10,20,30,0])*64
        art=Image.new('RGB',(8,8),(200,60,30))
        for y in range(8):
            for x in range(4,8):art.putpixel((x,y),(20,80,180))
        raw=importer.material_pixels(art,8,8)
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder)/'base.dds';input=Path(folder)/'art.bgra';output=Path(folder)/'out.dds'
            base.write_bytes(baseline);input.write_bytes(raw)
            subprocess.run([str(packer),str(base),str(input),str(output),'--material'],check=True,capture_output=True)
            packed=output.read_bytes()
        importer.verify_material_mips(packed,raw,baseline,8,8)
        native=128+(8*8+4*4)*4
        self.assertEqual(packed[native:native+16],bytes([30,60,200,0,180,80,20,0])*2)
        broken=bytearray(packed);broken[native:native+16]=bytes([10,20,30,0])*4
        with self.assertRaisesRegex(ValueError,'2x2'):importer.verify_material_mips(bytes(broken),raw,baseline,8,8)
        with self.assertRaises(ValueError):importer.verify_material_mips(packed[:-1],raw,baseline,8,8)

if __name__=='__main__':unittest.main()
