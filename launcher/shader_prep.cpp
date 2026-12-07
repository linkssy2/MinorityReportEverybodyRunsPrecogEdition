#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3dcompiler.h>
#include <bcrypt.h>
#include <wrl/client.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;
static std::filesystem::path game_root;
struct ShaderProgram {std::string name;const char* entry;const char* profile;};
static const std::vector<ShaderProgram> catalogue = { /* VERIFIED_SHADER_NAMES */ };
namespace app {std::filesystem::path ExeDir(){return game_root;}}
// RUNTIME_CACHE_IMPLEMENTATION

static std::string FileSha1(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    const auto size=input.tellg();
    if(size<=0 || size>(64<<20))throw std::runtime_error("Invalid installation identity file.");
    std::vector<unsigned char> bytes(static_cast<size_t>(size));input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))throw std::runtime_error("Cannot read installation identity.");
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;unsigned char digest[20]{};
    NTSTATUS result=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA1_ALGORITHM,nullptr,0);
    if(result>=0)result=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0);
    if(result>=0)result=BCryptHashData(hash,bytes.data(),ULONG(bytes.size()),0);
    if(result>=0)result=BCryptFinishHash(hash,digest,sizeof(digest),0);
    if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);
    if(result<0)throw std::runtime_error("Installation identity hash failed.");
    std::string text;for(auto b:digest){text+="0123456789abcdef"[b>>4];text+="0123456789abcdef"[b&15];}return text;
}
static std::filesystem::path ModulePath(HMODULE module) {
    wchar_t path[32768];auto n=GetModuleFileNameW(module,path,DWORD(std::size(path)));
    if(!n||n>=std::size(path))throw std::runtime_error("Cannot identify installation module.");return path;
}
static std::string InstallIdentity() {
    auto compiler=GetModuleHandleW(D3DCOMPILER_DLL_W);
    if(!compiler)throw std::runtime_error("Shader compiler is not loaded.");
    return "v1:"+FileSha1(ModulePath(nullptr))+":"+FileSha1(ModulePath(compiler));
}

int wmain(int argc,wchar_t** argv) {
    try {
        if(argc!=2)throw std::runtime_error("Expected the GameData directory.");
        const bool install=std::wcscmp(argv[1],L"--install")==0;
        const bool check=std::wcscmp(argv[1],L"--check-install")==0;
        game_root=install||check?ModulePath(nullptr).parent_path():std::filesystem::absolute(argv[1]);
        const auto receipt=game_root/"cache/shader-install-v1.txt";
        if(check){std::ifstream input(receipt);std::string saved;return std::getline(input,saved)&&saved==InstallIdentity()?0:2;}
        if(install)std::filesystem::remove(receipt);
        auto compiler=ShaderCompilerIdentity();
        if(!compiler)throw std::runtime_error("Cannot identify the shader compiler.");
        unsigned count=0,hits=0;
        for(const auto& shader:catalogue) {
            const auto& name=shader.name;
            const std::filesystem::directory_entry entry(game_root/"shader-sources"/name);
            if(!entry.is_regular_file()||entry.is_symlink())throw std::runtime_error("Invalid shader catalogue entry.");
            if(name.size()!=72 || name.substr(0,3)!=std::string(shader.profile,2)+"_" || name.substr(67)!=".hlsl" || entry.file_size()>(4u<<20))throw std::runtime_error("Invalid shader source name or size.");
            std::ifstream input(entry.path(),std::ios::binary);
            std::string source{std::istreambuf_iterator<char>(input),{}};
            ShaderDigest digest; if(!ShaderDigestOf(source.data(),source.size(),digest))throw std::runtime_error("Shader digest failed.");
            constexpr char hex[]="0123456789abcdef";std::string hash;
            for(auto b:digest){hash+=hex[b>>4];hash+=hex[b&15];}
            if(hash!=name.substr(3,64))throw std::runtime_error("Shader source checksum failed.");
            const char* profile=shader.profile;
            auto key=ShaderCacheKey(source,shader.entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL1,0,*compiler);
            if(!key)throw std::runtime_error("Shader cache identity failed.");
            ComPtr<ID3DBlob> code,error;
            if(ReadShaderCache(*key,code))++hits;
            else {
                HRESULT hr=D3DCompile(source.data(),source.size(),nullptr,nullptr,nullptr,shader.entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&code,&error);
                if(FAILED(hr)){
                    std::fprintf(stderr,"Shader %u failed: %s (entry=%s profile=%s HRESULT=0x%08lx)\n",count+1,name.c_str(),shader.entry,profile,static_cast<unsigned long>(hr));
                    if(error)std::fwrite(error->GetBufferPointer(),1,error->GetBufferSize(),stderr);
                    throw std::runtime_error("Shader compilation failed.");
                }
                if(!WriteShaderCache(*key,code.Get()))throw std::runtime_error("Shader cache could not be saved.");
                ComPtr<ID3DBlob> verify;
                if(!ReadShaderCache(*key,verify)||verify->GetBufferSize()!=code->GetBufferSize()||std::memcmp(verify->GetBufferPointer(),code->GetBufferPointer(),code->GetBufferSize()))throw std::runtime_error("Shader cache readback failed.");
            }
            std::printf("Prepared shader %u\n",++count);std::fflush(stdout);
        }
        if(!count)throw std::runtime_error("Shader catalogue is empty.");
        if(install) {
            std::filesystem::create_directories(receipt.parent_path());
            const auto temp=receipt.wstring()+L".helper.tmp";
            {std::ofstream output(temp,std::ios::binary|std::ios::trunc);output<<InstallIdentity()<<'\n';output.flush();if(!output)throw std::runtime_error("Cannot save installation receipt.");}
            if(!MoveFileExW(temp.c_str(),receipt.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot commit installation receipt.");
        }
        std::printf("PASS prepared=%u cache_hits=%u compiled=%u; built-in and captured shaders\n",count,hits,count-hits);
        return 0;
    } catch(const std::exception& error){std::fprintf(stderr,"Shader preparation failed: %s\n",error.what());return 1;}
}
