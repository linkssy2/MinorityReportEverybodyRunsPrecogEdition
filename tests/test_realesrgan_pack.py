import importlib.util
from pathlib import Path
import struct
import unittest

spec=importlib.util.spec_from_file_location('pack',Path(__file__).resolve().parents[1]/'tools/prepare_realesrgan_pack.py')
pack=importlib.util.module_from_spec(spec);spec.loader.exec_module(pack)

class NativeInput(unittest.TestCase):
    def test_extract_native_not_filtered_top(self):
        hdr=[0]*32;hdr[0]=0x20534444;hdr[3]=8;hdr[4]=16;hdr[22:27]=[32,0xff0000,0xff00,0xff,0xff000000]
        native=bytes(range(32));data=struct.pack('<32I',*hdr)+bytes([99])*(16*8*4+8*4*4)+native
        self.assertEqual(pack.native_pixels(data),(4,2,native))
        with self.assertRaises(ValueError):pack.native_pixels(data[:-1])
        with self.assertRaises(ValueError):pack.native_pixels(b'bad')

if __name__=='__main__':unittest.main()
