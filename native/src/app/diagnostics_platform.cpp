#include "diagnostics_platform.hpp"
#include "game_build_info.hpp"

#include <SDL3/SDL.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dbghelp.h>
#include <dxgi1_4.h>
#include <shellapi.h>
#else
#include <unistd.h>
#endif

namespace waffle::connected::diagnostics_platform {
namespace {

#if defined(_WIN32)
struct CrashFiles {
    std::filesystem::path log, note, dump, marker;
    LPTOP_LEVEL_EXCEPTION_FILTER previous{};
    LONG handling{};
    char tail[4096];
};
CrashFiles crash;

void put(HANDLE file, const char* text, DWORD length)
{
    DWORD written{};
    if (file != INVALID_HANDLE_VALUE) WriteFile(file, text, length, &written, nullptr);
}

template<std::size_t N>
void put(HANDLE file, const char (&text)[N]) { put(file, text, N - 1); }

void copyLogTail(HANDLE note)
{
    const auto log = CreateFileW(crash.log.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{};
    DWORD read{};
    if (GetFileSizeEx(log, &size)) {
        const bool clipped = size.QuadPart > sizeof(crash.tail);
        LARGE_INTEGER from{};
        from.QuadPart = clipped ? size.QuadPart - sizeof(crash.tail) : 0;
        if (SetFilePointerEx(log, from, nullptr, FILE_BEGIN) &&
                ReadFile(log, crash.tail, sizeof(crash.tail), &read, nullptr)) {
            DWORD first{};
            if (clipped) {
                while (first < read && crash.tail[first] != '\n') ++first;
                if (first < read) ++first;
            }
            put(note, "\nLast log lines:\n");
            put(note, crash.tail + first, read - first);
        }
    }
    CloseHandle(log);
}

LONG WINAPI capture(EXCEPTION_POINTERS* exception)
{
    if (InterlockedCompareExchange(&crash.handling, 1, 0) != 0) return EXCEPTION_EXECUTE_HANDLER;
    const auto marker = CreateFileW(crash.marker.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (marker != INVALID_HANDLE_VALUE) CloseHandle(marker);
    const auto note = CreateFileW(crash.note.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    put(note, "Laughing Waffle ");
    put(note, gameVersion, lstrlenA(gameVersion));
    put(note, "\nCommit ");
    put(note, buildCommit, lstrlenA(buildCommit));
    put(note, "\nWindows exception 0x");
    char hex[9]{};
    const auto code = exception->ExceptionRecord->ExceptionCode;
    for (unsigned i = 0; i < 8; ++i) hex[i] = "0123456789abcdef"[(code >> ((7 - i) * 4)) & 15];
    hex[8] = '\n';
    put(note, hex, sizeof(hex));
    if (note != INVALID_HANDLE_VALUE) {
        copyLogTail(note);
        FlushFileBuffers(note);
    }

    const auto dump = CreateFileW(crash.dump.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool written = false;
    if (dump != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(), exception, FALSE};
        written = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, MiniDumpNormal,
            &info, nullptr, nullptr) != FALSE;
        CloseHandle(dump);
        if (!written) DeleteFileW(crash.dump.c_str());
    }
    put(note, written ? "\nMinidump written.\n" : "\nMinidump could not be written.\n",
        written ? sizeof("\nMinidump written.\n") - 1 : sizeof("\nMinidump could not be written.\n") - 1);
    if (note != INVALID_HANDLE_VALUE) CloseHandle(note);
    return EXCEPTION_EXECUTE_HANDLER;
}

std::string adapterDescription(IDXGIAdapter* adapter)
{
    if (!adapter) return {};
    DXGI_ADAPTER_DESC desc{};
    const bool gotDescription = SUCCEEDED(adapter->GetDesc(&desc));
    adapter->Release();
    if (!gotDescription) return {};
    char utf8[256]{};
    if (!WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, utf8, sizeof(utf8), nullptr, nullptr)) return {};
    return utf8;
}

std::string direct3dAdapter(SDL_PropertiesID properties)
{
    auto* d3d11 = static_cast<ID3D11Device*>(SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, nullptr));
    if (d3d11) {
        IDXGIDevice* dxgi{};
        if (FAILED(d3d11->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi)))) return {};
        IDXGIAdapter* adapter{};
        dxgi->GetAdapter(&adapter);
        dxgi->Release();
        return adapterDescription(adapter);
    }
    auto* d3d12 = static_cast<ID3D12Device*>(SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D12_DEVICE_POINTER, nullptr));
    if (d3d12) {
        IDXGIFactory4* factory{};
        if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory)))) return {};
        IDXGIAdapter* adapter{};
        factory->EnumAdapterByLuid(d3d12->GetAdapterLuid(), __uuidof(IDXGIAdapter), reinterpret_cast<void**>(&adapter));
        factory->Release();
        return adapterDescription(adapter);
    }
    return {};
}
#endif

}

unsigned processId()
{
#if defined(_WIN32)
    return GetCurrentProcessId();
#else
    return static_cast<unsigned>(getpid());
#endif
}

std::string operatingSystem()
{
#if defined(_WIN32)
    using Version = LONG (WINAPI*)(OSVERSIONINFOW*);
    const auto version = reinterpret_cast<Version>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW release{};
    release.dwOSVersionInfoSize = sizeof(release);
    if (version && version(&release) == 0)
        return "OS=Windows " + std::to_string(release.dwMajorVersion) + '.' + std::to_string(release.dwMinorVersion) +
            " build=" + std::to_string(release.dwBuildNumber);
#elif defined(__ANDROID__)
    return "OS=Android API " + std::to_string(SDL_GetAndroidSDKVersion());
#endif
    return "OS=" + std::string(SDL_GetPlatform());
}

std::string gpu(SDL_Renderer* renderer, std::string_view backend)
{
    const auto properties = SDL_GetRendererProperties(renderer);
#if defined(_WIN32)
    if (const auto adapter = direct3dAdapter(properties); !adapter.empty()) return adapter;
#endif
    auto* device = static_cast<SDL_GPUDevice*>(SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_GPU_DEVICE_POINTER, nullptr));
    if (device) {
        const auto* name = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr);
        if (name) return name;
    }
    if (backend.starts_with("opengl") && SDL_GL_GetCurrentContext()) {
#if defined(_WIN32)
        using GetString = const unsigned char* (WINAPI*)(unsigned);
#else
        using GetString = const unsigned char* (*)(unsigned);
#endif
        const auto getString = reinterpret_cast<GetString>(SDL_GL_GetProcAddress("glGetString"));
        constexpr unsigned glRenderer = 0x1f01;
        if (const auto* name = getString ? getString(glRenderer) : nullptr)
            return reinterpret_cast<const char*>(name);
    }
    return backend == "software" ? "software" : "unknown";
}

#if defined(_WIN32)
void installCrashFilter(const std::filesystem::path& base, const std::filesystem::path& log)
{
    crash.log = log;
    crash.note = base;
    crash.note += L".txt";
    crash.dump = base;
    crash.dump += L".dmp";
    crash.marker = base;
    crash.marker += L".pending";
    crash.previous = SetUnhandledExceptionFilter(capture);
    ULONG reserve = 32 * 1024;
    SetThreadStackGuarantee(&reserve);
}

void removeCrashFilter()
{
    SetUnhandledExceptionFilter(crash.previous);
}

bool openFolder(const std::filesystem::path& path) noexcept
{
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
#endif

}
