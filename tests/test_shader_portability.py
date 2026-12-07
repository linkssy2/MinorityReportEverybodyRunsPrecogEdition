"""Keep the Wine-compatible infinity spelling bit-identical under Windows FXC."""
import ctypes as c
from pathlib import Path
import re,sys,unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from build_shader_prep import portable_shader_source

def blob_call(blob,index,result):
    table=c.cast(blob,c.POINTER(c.POINTER(c.c_void_p))).contents
    return c.WINFUNCTYPE(result,c.c_void_p)(table[index])(blob)

def compile_hlsl(source):
    dll=c.WinDLL('d3dcompiler_47.dll');fn=dll.D3DCompile
    fn.argtypes=[c.c_void_p,c.c_size_t,c.c_char_p,c.c_void_p,c.c_void_p,c.c_char_p,c.c_char_p,c.c_uint,c.c_uint,c.POINTER(c.c_void_p),c.POINTER(c.c_void_p)]
    fn.restype=c.c_long
    code,error=c.c_void_p(),c.c_void_p()
    hr=fn(source,len(source),None,None,None,b'main',b'vs_5_0',0,0,c.byref(code),c.byref(error))
    def bytes_of(blob):return c.string_at(blob_call(blob,3,c.c_void_p),blob_call(blob,4,c.c_size_t))
    try:
        if hr<0:raise AssertionError(bytes_of(error).decode(errors='replace') if error else str(hr))
        return bytes_of(code)
    finally:
        for blob in [code,error]:
            if blob:blob_call(blob,2,c.c_ulong)

class PortableInfinityTests(unittest.TestCase):
    def test_runtime_zero_and_dynamic_values_keep_exact_bytecode(self):
        text=(ROOT/'sdk/runtime/gpu/shaders.cpp').read_text()
        current=re.search(r'const char\* kVsHelpers = R"\((.*?)\)";',text,re.S)[1].encode()
        self.assertNotIn(b'#INF',current)
        legacy=current.replace(b'asfloat(0x7f800000u)',b'1.#INF')
        self.assertNotEqual(legacy,current)
        self.assertEqual(portable_shader_source(legacy),current)
        self.assertEqual(portable_shader_source(current),current)
        for expr in [b'ilu_rsq(0)',b'ilu_rsq(-0.0)',b'ilu_log(0)',b'ilu_log(-0.0)',b'ilu_rsq(p.x)',b'ilu_log(p.x)']:
            with self.subTest(expression=expr):
                tail=b'\nfloat4 main(float4 p:POSITION):SV_Position{return '+expr+b';}'
                # Other helpers reference this runtime constant buffer.
                head=b'cbuffer VC {float4 fogp;};\n'
                self.assertEqual(compile_hlsl(head+legacy+tail),compile_hlsl(head+current+tail))

if __name__=='__main__':unittest.main()
