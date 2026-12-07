import gzip
import struct
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from audit_hd_textures import package, describe

class AuditTests(unittest.TestCase):
    def test_package_boundaries(self):
        header=bytearray(32);header[:4]=b'KAPF';struct.pack_into('<I',header,28,1)
        data=header+struct.pack('<I',6)+b'a.xpr\0'+struct.pack('<I',3)+b'abc'
        data+=b'\0'*((-len(data))%4)
        self.assertEqual(list(package(gzip.compress(data))),[('a.xpr',b'abc')])
        for bad in (data[:-1],data+b'\0',b'xxxx'):
            with self.assertRaises(ValueError):list(package(gzip.compress(bad)))
    def test_xpr_bounds(self):
        data=bytearray(64);data[:4]=b'XPR0';struct.pack_into('<II',data,4,64,32)
        struct.pack_into('<I',data,24,0x07710629)
        row=describe(data);self.assertEqual((row['width'],row['height'],row['format']),(128,128,6))
        with self.assertRaises(ValueError):describe(data[:-1])

if __name__=='__main__':unittest.main()
