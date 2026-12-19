#include "debug/Netcoredbg.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <bcrypt.h>
#include <winhttp.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

constexpr const wchar_t* kHost = L"github.com";
constexpr const wchar_t* kPath = L"/Samsung/netcoredbg/releases/download/3.2.0-1092/netcoredbg-win64.zip";
constexpr const char* kSha256  = "3c410a45fa502415203a94fcb88654af65bf8e3dac158a5527a722e7a6b9274a";
constexpr std::size_t kMaxSize = 32 * 1024 * 1024;

fs::path toolsDir()
{
    const wchar_t* appData = _wgetenv(L"APPDATA");
    return fs::path(appData ? appData : L".") / L"ZioEditor";
}

bool download(std::vector<unsigned char>& data)
{
    const HINTERNET session = WinHttpOpen(L"ZioEditor", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                          WINHTTP_NO_PROXY_BYPASS, 0);
    const HINTERNET connection = session ? WinHttpConnect(session, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    const HINTERNET request =
        connection ? WinHttpOpenRequest(connection, L"GET", kPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        WINHTTP_FLAG_SECURE)
                   : nullptr;
    DWORD status     = 0;
    DWORD statusSize = sizeof(status);
    bool ok          = request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
              WinHttpReceiveResponse(request, nullptr) &&
              WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                  &status, &statusSize, WINHTTP_NO_HEADER_INDEX) &&
              status == 200;
    while (ok)
    {
        unsigned char chunk[65536];
        DWORD read = 0;
        ok         = WinHttpReadData(request, chunk, sizeof(chunk), &read) != 0;
        if (!ok || read == 0)
            break;
        data.insert(data.end(), chunk, chunk + read);
        ok = data.size() <= kMaxSize;
    }
    for (const HINTERNET handle : {request, connection, session})
        if (handle)
            WinHttpCloseHandle(handle);
    return ok && !data.empty();
}

std::string sha256(std::vector<unsigned char>& data)
{
    unsigned char digest[32]{};
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        return {};
    const auto status = BCryptHash(algorithm, nullptr, 0, data.data(), static_cast<ULONG>(data.size()), digest, sizeof(digest));
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status != 0)
        return {};
    std::string out;
    for (const unsigned char byte : digest)
    {
        char text[3];
        std::snprintf(text, sizeof(text), "%02x", byte);
        out += text;
    }
    return out;
}

bool extract(const fs::path& zip, const fs::path& into)
{
    wchar_t system[MAX_PATH];
    if (!GetSystemDirectoryW(system, MAX_PATH))
        return false;
    std::wstring command = L"\"" + (fs::path(system) / L"tar.exe").wstring() + L"\" -xf \"" + zip.wstring() + L"\" -C \"" +
                           into.wstring() + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
        return false;
    WaitForSingleObject(process.hProcess, 120000);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code == 0;
}

}

fs::path netcoredbgPath()
{
    if (const wchar_t* custom = _wgetenv(L"ZIO_NETCOREDBG"))
        return custom;
    return toolsDir() / L"netcoredbg" / L"netcoredbg.exe";
}

bool installNetcoredbg(std::string* error)
{
    const auto fail = [&](const char* message) {
        if (error)
            *error = message;
        return false;
    };
    std::vector<unsigned char> data;
    if (!download(data))
        return fail("No se pudo descargar netcoredbg.");
    if (sha256(data) != kSha256)
        return fail("La descarga de netcoredbg no coincide con la publicada y se ha descartado.");

    const fs::path staging = toolsDir() / L"netcoredbg-descarga";
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);
    const fs::path zip = staging / L"netcoredbg.zip";
    std::ofstream(zip, std::ios::binary)
        .write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    bool ok = extract(zip, staging);
    if (ok)
    {
        fs::remove_all(toolsDir() / L"netcoredbg", ec);
        fs::rename(staging / L"netcoredbg", toolsDir() / L"netcoredbg", ec);
        ok = !ec;
    }
    fs::remove_all(staging, ec);
    return ok ? true : fail("No se pudo instalar netcoredbg.");
}

}
