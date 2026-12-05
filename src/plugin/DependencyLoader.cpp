// SPDX-License-Identifier: GPL-2.0-or-later
#include "DependencyLoader.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#endif

namespace hass
{

#ifdef _WIN32

namespace
{
#ifdef _DEBUG
constexpr const wchar_t* kWebSocketsDll = L"Qt6WebSocketsd.dll";
constexpr const wchar_t* kNetworkDll    = L"Qt6Networkd.dll";
#else
constexpr const wchar_t* kWebSocketsDll = L"Qt6WebSockets.dll";
constexpr const wchar_t* kNetworkDll    = L"Qt6Network.dll";
#endif

// Folder of this plugin DLL (not of OpenRGB.exe).
std::wstring pluginDirectory()
{
    HMODULE self = nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&pluginDirectory), &self))
    {
        return {};
    }

    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size()));
    if(length == 0 || length >= path.size())
    {
        return {};
    }
    std::wstring dir(path.data(), length);
    const auto   slash = dir.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring{} : dir.substr(0, slash + 1);
}
}

QString loadBundledDependencies()
{
    if(GetModuleHandleW(kWebSocketsDll) != nullptr)
    {
        return {};   // OpenRGB or another plugin already loaded it
    }

    // Qt6WebSockets needs Qt6Network, which OpenRGB ships but has not necessarily loaded yet.
    // Load it with the normal search order (finds OpenRGB's folder): the altered search
    // order used below would look in the plugin folder instead of OpenRGB's.
    if(LoadLibraryW(kNetworkDll) == nullptr)
    {
        return QStringLiteral("cannot load Qt6Network.dll from OpenRGB's folder (error %1)").arg(GetLastError());
    }

    const std::wstring dir = pluginDirectory();
    if(dir.empty())
    {
        return QStringLiteral("cannot determine the plugin folder");
    }
    const std::wstring path = dir + kWebSocketsDll;
    if(LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) == nullptr)
    {
        return QStringLiteral("cannot load %1 (error %2); it must be next to the plugin")
            .arg(QString::fromStdWString(path))
            .arg(GetLastError());
    }
    return {};
}

#else

QString loadBundledDependencies()
{
    return {};
}

#endif

}
