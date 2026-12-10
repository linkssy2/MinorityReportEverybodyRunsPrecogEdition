"""Original distortion combiner equation through production HLSL and D3D12 pixels."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from test_draw_accent_gpu import fixture_source, DRIVER, ROOT, SDK


class DistortionGpuTests(unittest.TestCase):
    def test_secondary_alpha_and_transparent_edges(self):
        import sys
        sys.path.insert(0, str(ROOT/'tools'))
        from check_initializer_seeds import read
        expected = (b'tex t0\nmul_x2 r0.rgb, t0.rgb, v0.rgb\n'
                    b'mul r0.a, t0.a, v0.a\nadd r0, r0, v1\n'
                    b'xfc fog.a, r0, fog.rgb, zero, zero, zero, r0.a\n\0')
        self.assertEqual(read(0x2b62d0, len(expected)), expected)
        self.assertIn(b'mov oD1, v2\n', read(0x2b6220, 176))
        driver = DRIVER[:DRIVER.index('void Compare(')]
        driver = driver.replace('o.d0=mat[0];', 'o.d1=float4(.1,.2,.3,0);o.b1=o.d1;o.d0=mat[0];')
        driver = driver.replace('const float rgba[]={value,value,value,1};',
                                'const float rgba[]={.6f,.4f,.2f,value};')
        driver = driver.replace('bool additive=false){', 'bool additive=false,bool specular=false){')
        driver = driver.replace('auto source=PixelHlsl(shader)+vertex;', '''
  if(material==3){
   shader.programmable=1;shader.count=2;shader.tex[0].kind=kTex2D;shader.tex_modes=1;
   // XBE 2B62D0: tex; mul_x2 RGB; mul alpha; add v1; xfc fog/r0.
   shader.rgb_in[0]=0x08040000;shader.rgb_out[0]=0x100c0;
   shader.a_in[0]=0x18140000;shader.a_out[0]=0xc0;
   shader.rgb_in[1]=0x0c200520;shader.rgb_out[1]=0xc00;
   shader.a_in[1]=0x1c201520;shader.a_out[1]=0xc00;
   shader.final_abcd=0x130c0300;shader.final_efg=0x1c00;
  }
  auto source=PixelHlsl(shader)+vertex;''')
        driver = driver.replace('constants.surf[3]=z;', 'constants.surf[3]=z;constants.misc[3]=specular;')
        driver += r'''
void Run(bool warp){
 DrawFixture f;f.Init(warp);f.Resize(96,54,1);
 for(bool specular:{false,true})for(float mask:{0.f,.25f,1.f}){
  f.Clear();f.Texture(mask);
  f.Draw({20,10,70,45},{.5f,.5f,.5f,.5f},false,.3f,true,3,false,false,0,false,specular);
  auto image=f.Read();size_t p=(25*96+40)*4;
  CHECK(abs(int(image.color[p+3])-int(mask*.5f*255+.5f))<=1);
  CHECK(abs(int(image.color[p])-128)<=1);
  CHECK(abs(int(image.color[p+1])-153)<=1);
  CHECK(abs(int(image.color[p+2])-179)<=1);
  f.Clear();auto before=f.Read();f.Texture(mask);
  f.Draw({20,10,70,45},{.5f,.5f,.5f,.5f},false,.3f,true,3,false,true,0,false,specular);
  auto after=f.Read();
  for(int c=0;c<3;++c){float expected=before.color[p+c]*(1-mask*.5f)+image.color[p+c]*(mask*.5f);
   CHECK(abs(int(after.color[p+c])-int(expected+.5f))<=1);}
 }
 // Ordinary fixed-function and primary-only programmable materials stay valid.
 for(int material:{0,1}){f.Clear();f.Draw({20,10,70,45},{.25f,.15f,.08f,.6f},false,.3f,true,material);
  auto image=f.Read();CHECK(abs(int(image.color[(25*96+40)*4+3])-153)<=1);}
 f.b.Flush();f.b.CheckErrors();printf("%s distortion alpha/secondary color/blended edges passed\n",warp?"WARP":"hardware");
}
int main(){Run(false);Run(true);}
'''
        fixture = fixture_source().replace(DRIVER, driver)
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler)
        with tempfile.TemporaryDirectory(prefix='distortion-gpu-', dir=ROOT/'analysis') as temporary:
            folder = Path(temporary)
            cpp, exe = folder/'test.cpp', folder/'test.exe'
            cpp.write_text(fixture, encoding='utf-8')
            shader = SDK/'gpu/shaders.cpp'
            def run(source):
                command = [compiler, '-std=c++20', '-O1', '-fuse-ld=lld', '-I', str(SDK),
                           str(cpp), str(source), str(SDK/'gpu/cacao.cpp'), '-o', str(exe), '-ld3d12', '-ldxgi', '-ld3dcompiler']
                result = subprocess.run(command, capture_output=True, text=True, timeout=90)
                self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                return subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            result = run(shader)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            print(result.stdout)
            old = folder/'old_shaders.cpp'
            source = shader.read_text(encoding='utf-8')
            broken = source.replace('if (!k.programmable) s +=', 's +=')
            self.assertNotEqual(broken, source)
            old.write_text(broken, encoding='utf-8')
            result = run(old)
            self.assertEqual(result.returncode, 90, result.stdout+result.stderr)
            self.assertIn('image.color[p+3]', result.stderr)
            print('PASS: old secondary-alpha overwrite fails the rendered transparency witness.')


if __name__ == '__main__':
    unittest.main(verbosity=2)
