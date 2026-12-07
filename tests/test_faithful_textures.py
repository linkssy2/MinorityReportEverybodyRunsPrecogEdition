import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import unittest
import struct
import numpy as np
from PIL import Image
from prepare_faithful_textures import enhance,material_source,soft_asset

class Fidelity(unittest.TestCase):
    def test_material_rgb_survives_zero_alpha(self):
        h=[0]*32;h[0]=0x20534444;h[3]=h[4]=8;h[22:27]=[32,0xff0000,0xff00,0xff,0xff000000]
        d=struct.pack('<32I',*h)+bytes(8*8*4+4*4*4)+bytes([100,150,200,0])*4
        pixels=material_source(d)
        self.assertTrue(np.all(pixels[:,:,:3]==[200,150,100]));self.assertTrue(np.all(pixels[:,:,3]==0))
        with self.assertRaises(ValueError):material_source(d[:-1])
        self.assertTrue(soft_asset(128,128,['Flare.xpr']))
        self.assertTrue(soft_asset(128,16,['lookup.xpr']))
        self.assertFalse(soft_asset(512,512,['hero_robot.xpr']))
    def test_missing_or_relocated_generated_body_cannot_erase_source(self):
        source=np.full((64,64,4),128,dtype=np.uint8);source[:,:,3]=255
        source[12:40,8:24,:3]=190;source[28:52,36:48,:3]=55
        donor=Image.new('RGB',(64,64),'black')
        result=enhance(source,donor)
        means=(result[:,:,:3].astype(float)-source[:,:,:3]).reshape(16,4,16,4,3).mean(axis=(1,3))
        self.assertLessEqual(np.abs(means).max(),.5)
        self.assertGreater(result[20,16,0],170)
        np.testing.assert_array_equal(result[:,:,3],source[:,:,3])

    def test_detail_bounds_and_transparent_empty_regions(self):
        rng=np.random.default_rng(7)
        source=rng.integers(0,256,(32,32,4),dtype=np.uint8);source[0:8,:,3]=0
        before=source.copy()
        donor=Image.fromarray(rng.integers(0,256,(32,32,3),dtype=np.uint8))
        result=enhance(source,donor,[(0,0,.5,.5)])
        np.testing.assert_array_equal(before,source)
        np.testing.assert_array_equal(result[:,:,3],source[:,:,3])
        self.assertLessEqual(np.abs(result.astype(int)-source.astype(int)).max(),16)

    def test_flat_color_does_not_gain_noise(self):
        source=np.full((16,16,4),100,dtype=np.uint8);source[:,:,3]=255
        np.testing.assert_array_equal(enhance(source),source)
        with self.assertRaises(ValueError):enhance(source[:15])

if __name__=='__main__':unittest.main()
