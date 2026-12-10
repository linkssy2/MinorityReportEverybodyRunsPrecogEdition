"""Build a preparation helper from the runtime's exact persistent-cache implementation.

Captured shader sources are private inputs, packaged separately from maintained source.
"""
from pathlib import Path
import argparse, hashlib, json, re, subprocess

ROOT = Path(__file__).resolve().parents[1]

def portable_shader_source(source):
    # Older captures use FXC's infinity spelling, rejected by Wine's HLSL parser.
    # Keep capture evidence intact; emit the same IEEE infinity as the runtime.
    return source.replace(b'1.#INF', b'asfloat(0x7f800000u)')

def builtin_shaders(compiler, runtime, folder):
    """Export production AO sources and literal backend shaders without retyping HLSL."""
    declarations=[]
    for name in ('kBlitHlsl','kDepthHlsl','kDepthMsHlsl','kClearHlsl','kOutlineHlsl'):
        match=re.search(r'const char\* '+name+r' = R"\(.*?\)";',runtime,re.S)
        if not match:raise ValueError('Missing runtime shader: '+name)
        declarations.append(match[0])
    shader_cpp=(ROOT/'sdk/runtime/gpu/shaders.cpp').read_text()
    for name in ('kCommonHead','kCommonTail'):
        declarations.append(re.search(r'const char\* '+name+r' = R"\(.*?\)";',shader_cpp,re.S)[0])
    constants=re.search(r'std::string ShaderHooks::Constants\(\) const \{ return (.*?); \}',shader_cpp)[1]
    point=re.search(r'std::string PointHlsl\(\) \{.*?return Common\(\) \+ (R"\(.*?\)");',shader_cpp,re.S)[1]
    exporter=folder/'shader-source-export.cpp'
    exporter.write_text('''#include "gpu/cacao.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
'''+'\n'.join(declarations)+'''
int main(int argc,char** argv) {
    unsigned count=0;
    auto emit=[&](const std::string& source,const char* entry,const char* profile) {
        auto name=std::to_string(count++)+".hlsl";
        std::ofstream out(std::filesystem::path(argv[1])/name,std::ios::binary);
        out<<source;out.close();if(!out)throw std::runtime_error("Shader export failed");
        std::cout<<name<<" "<<entry<<" "<<profile<<"\\n";
    };
    for(auto source:{kBlitHlsl,kDepthHlsl,kDepthMsHlsl,kClearHlsl}) {
        emit(source,"vs","vs_5_0");emit(source,"psmain","ps_5_0");
    }
    emit(kDepthMsHlsl,"resolve","ps_5_0");
    for(int samples:{1,2,4}) {
        auto source="#define SAMPLES "+std::to_string(samples)+"\\n"+kOutlineHlsl;
        emit(source,"vs","vs_5_0");emit(source,"ps","ps_5_0");
    }
    for(const auto& shader:gpu::Cacao::ShaderSources())emit(shader.source,shader.entry,shader.profile);
    emit(std::string(kCommonHead)+'''+constants+'+kCommonTail+'+point+''',"main","gs_5_0");
}
''',encoding='utf-8')
    exe=folder/'shader-source-export.exe'
    subprocess.run([compiler,'-std=c++20','-O2','-fuse-ld=lld','-I',str(ROOT/'sdk/runtime'),str(exporter),str(ROOT/'sdk/runtime/gpu/cacao.cpp'),'-ld3d12','-ldxgi','-ld3dcompiler','-o',str(exe)],check=True)
    result=subprocess.run([str(exe),str(folder)],capture_output=True,text=True,check=True)
    for line in result.stdout.splitlines():
        name,entry,profile=line.split()
        yield (folder/name).read_bytes(),entry,profile,'production built-in'

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--compiler',required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    runtime=(ROOT/'sdk/runtime/gpu/d3d12.cpp').read_text()
    helpers=runtime[runtime.index('// Compiled host shaders only.'):runtime.index('ID3DBlob* D3D12Backend::Compile(')]
    driver=(ROOT/'launcher/shader_prep.cpp').read_text()
    generated=ROOT/'analysis/launcher/shader-prep-generated.cpp'
    generated.parent.mkdir(parents=True,exist_ok=True)
    catalog=out/'shader-sources';catalog.mkdir(exist_ok=True)
    records={};programs={}
    def add(source,entry,profile,reference):
        source=portable_shader_source(source)
        sha=hashlib.sha256(source).hexdigest();name=profile[:2]+'_'+sha+'.hlsl'
        (catalog/name).write_bytes(source)
        records.setdefault(name,dict(sha256=sha,bytes=len(source),references=[]))['references'].append(reference)
        programs[(name,entry,profile)]=dict(name=name,entry=entry,profile=profile)
    for base in [ROOT/'analysis/shader-samples', ROOT/'out/build/windows/logs']:
        for path in sorted(base.rglob('*.hlsl')):
            match=re.fullmatch(r'(vs|ps)_[a-fA-F0-9]{16}\.hlsl',path.name)
            if not match:continue
            source=path.read_bytes().replace(b'\r\n',b'\n')
            add(source,'main',match[1]+'_5_0',str(path.relative_to(ROOT)))
    if not records:print('Source-only helper: built-in shaders included; private captured game variants unavailable.')
    for shader in builtin_shaders(args.compiler,runtime,generated.parent):add(*shader)
    # These captures retain entry/profile and are collected across whole sessions,
    # including cache hits. Reject damaged evidence rather than compile it silently.
    for path in sorted((ROOT/'analysis/shader-programs').rglob('*.hlsl')):
        match=re.fullmatch(r'((?:vs|ps|gs|cs|hs|ds)_5_0)-([A-Za-z0-9_]{1,128})-([a-f0-9]{64})\.hlsl',path.name)
        if not match:raise ValueError('Invalid shader capture name: '+str(path))
        source=path.read_bytes()
        if hashlib.sha256(source).hexdigest()!=match[3]:raise ValueError('Damaged shader capture: '+str(path))
        add(source,match[2],match[1],str(path.relative_to(ROOT)))
    generated.write_text(driver.replace('// RUNTIME_CACHE_IMPLEMENTATION',helpers).replace('/* VERIFIED_SHADER_NAMES */',','.join('{'+','.join(json.dumps(v) for v in key)+'}' for key in sorted(programs))),encoding='utf-8')
    subprocess.run([args.compiler,'-std=c++20','-O2','-fuse-ld=lld',str(generated),'-ld3dcompiler','-lbcrypt','-o',str(out/'Precog Shader Prep.exe')],check=True)
    (ROOT/'analysis/launcher/shader-prep-catalog.json').write_text(json.dumps(dict(runtime_helpers_sha256=hashlib.sha256(helpers.encode()).hexdigest(),coverage='Built-in shaders and captured game variants; not full-campaign or driver pipeline coverage',files=records,programs=list(programs.values())),indent=2)+'\n')
    print('Built shader preparation helper; unique programs:',len(programs))

if __name__=='__main__':main()
