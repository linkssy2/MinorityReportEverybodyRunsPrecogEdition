// Offline only: compile captured draw shaders, without a device or production cache.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <wrl/client.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using Microsoft::WRL::ComPtr;

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return 64;
    const std::wstring stage = argv[2];
    const char* profile = stage == L"vs" ? "vs_5_0" : stage == L"ps" ? "ps_5_0" : nullptr;
    wchar_t* end = nullptr;
    long repeats = std::wcstol(argv[3], &end, 10);
    if (!profile || !end || *end || repeats < 3 || repeats > 31) return 64;
    // CaptureShader uses text mode; text input reverses its Windows CRLF translation.
    std::ifstream input{std::filesystem::path(argv[1])};
    if (!input) return 65;
    std::string source{std::istreambuf_iterator<char>(input), {}};
    if (!input.eof() && input.fail()) return 65;
    if (source.empty() || source.size() > (4u << 20)) return 65;
    std::ofstream output{std::filesystem::path(argv[4])};
    if (!output) return 73;

    HMODULE module = GetModuleHandleW(D3DCOMPILER_DLL_W);
    FARPROC compile = module ? GetProcAddress(module, "D3DCompile") : nullptr;
    if (!compile || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(compile), &module)) return 69;
    wchar_t module_path[32768];
    DWORD n = GetModuleFileNameW(module, module_path, DWORD(std::size(module_path)));
    if (!n || n >= std::size(module_path)) return 69;
    auto utf8 = std::filesystem::path(module_path).u8string();
    std::printf("compiler_path=%s\nsource_bytes=%zu\n", reinterpret_cast<const char*>(utf8.c_str()), source.size());

    // Warm only compiler startup with a separate tiny shader; no sample uses a disk cache.
    constexpr char warmup[] = "float4 main(float4 p:POSITION):SV_Position{return p;}";
    ComPtr<ID3DBlob> warm_code, warm_error;
    if (FAILED(D3DCompile(warmup, sizeof(warmup)-1, nullptr, nullptr, nullptr, "main", "vs_5_0",
                         D3DCOMPILE_OPTIMIZATION_LEVEL1, 0, &warm_code, &warm_error))) return 70;
    struct Variant { const char* name; UINT flags; };
    const std::array<Variant, 4> variants{{
        {"level1", D3DCOMPILE_OPTIMIZATION_LEVEL1},
        {"level0", D3DCOMPILE_OPTIMIZATION_LEVEL0},
        {"level3", D3DCOMPILE_OPTIMIZATION_LEVEL3},
        {"skip", D3DCOMPILE_SKIP_OPTIMIZATION}
    }};
    output << "round,order,variant,flags1,flags2,elapsed_ns,compile_hresult,blob_bytes,instructions,temp_registers,reflect_hresult\n";
    bool failed = false;
    for (long round = 0; round < repeats; ++round) {
        for (size_t order = 0; order < variants.size(); ++order) {
            const auto& option = variants[(size_t(round) + order) % variants.size()];
            ComPtr<ID3DBlob> code, error;
            const auto begin = std::chrono::steady_clock::now();
            // Exact production draw contract: main, stage_5_0, null name/macros/includes, flags2=0.
            const HRESULT hr = D3DCompile(source.data(), source.size(), nullptr, nullptr, nullptr,
                                          "main", profile, option.flags, 0, &code, &error);
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - begin).count();
            ComPtr<ID3D11ShaderReflection> reflection;
            D3D11_SHADER_DESC desc{};
            HRESULT reflect_hr = E_FAIL;
            if (SUCCEEDED(hr) && code) {
                reflect_hr = D3DReflect(code->GetBufferPointer(), code->GetBufferSize(),
                                       __uuidof(ID3D11ShaderReflection), &reflection);
                if (SUCCEEDED(reflect_hr)) reflect_hr = reflection->GetDesc(&desc);
            }
            if (FAILED(hr) || FAILED(reflect_hr)) {
                failed = true;
                std::fprintf(stderr, "%s round %ld compile=%08lX reflect=%08lX: %s\n", option.name,
                             round, static_cast<unsigned long>(hr), static_cast<unsigned long>(reflect_hr),
                             error ? static_cast<const char*>(error->GetBufferPointer()) : "no compiler message");
            }
            output << round << ',' << order << ',' << option.name << ',' << option.flags << ",0,"
                   << elapsed << ',' << static_cast<long>(hr) << ',' << (code ? code->GetBufferSize() : 0)
                   << ',' << desc.InstructionCount << ',' << desc.TempRegisterCount << ','
                   << static_cast<long>(reflect_hr) << '\n';
        }
    }
    output.close();
    return !output ? 74 : failed ? 1 : 0;
}
