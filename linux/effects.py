"""Compile the Windows CACAO passes to native Vulkan shader modules."""
import subprocess,sys,tempfile,struct
from pathlib import Path
folder=Path(__file__).parent
with tempfile.TemporaryDirectory() as tmp,open(sys.argv[1],'w') as out:
    for i,entry in enumerate(['PrepareNativeDepthsAndMips','PrepareNativeNormals','GenerateQ2','EdgeSensitiveBlur2','Apply','crop','composite','outline']):
        dst=Path(tmp)/'effect.spv'
        if i<5:
            args=['-D','-e','FFX_CACAO_'+entry,'--shift-texture-binding','comp','1','--shift-image-binding','comp','6','--shift-sampler-binding','comp','11',folder.parent/'sdk/runtime/gpu/cacao/ffx_cacao.hlsl']
            if i==2:
                # FXC groups this flat initializer into float4s. glslang splats
                # each scalar, producing invalid tap weights and black geometry.
                source=args[-1].read_text()
                start=source.index('{',source.index('g_FFX_CACAO_samplePatternMain[]'))+1
                end=source.index('}',start)
                values=source[start:end].split(',')
                if len(values)!=128: raise ValueError('Unexpected CACAO sample table')
                vectors=['float4('+','.join(values[j:j+4])+')' for j in range(0,len(values),4)]
                f=Path(tmp)/'q2.hlsl'
                f.write_text(source[:start]+','.join(vectors)+source[end:])
                args=['-I'+str(args[-1].parent),*args[:-1],f]
        else:
            args=['-D'+entry,folder/'effects.comp']
        subprocess.run(['glslangValidator','-V','-S','comp','-o',dst,*args],check=True)
        subprocess.run(['spirv-val',dst],check=True)
        raw=dst.read_bytes()
        print('constexpr uint32_t effect%d[]={'%i,','.join(map(str,struct.unpack('<%dI'%(len(raw)//4),raw))),'};',file=out)
        print('constexpr auto entry%d="%s";'%(i,'FFX_CACAO_'+entry if i<5 else 'main'),file=out)
