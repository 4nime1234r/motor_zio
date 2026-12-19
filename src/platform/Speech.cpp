#include "zio/platform/Speech.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <sapi.h>

#include <string>
#else
#include <string>

#include "internal/Process.h"
#endif

namespace zio::platform
{

bool speak(std::string_view utf8)
{
#ifdef _WIN32
    static ISpVoice* voice = [] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ISpVoice* created = nullptr;
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void**>(&created))))
            created = nullptr;
        return created;
    }();
    if (!voice)
        return false;
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(size), 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), size);
    return SUCCEEDED(voice->Speak(wide.c_str(), SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr));
#else
    if (process::findInPath("spd-say").empty())
        return false;
    process::launch({"spd-say", "--cancel"});
    return process::launch({"spd-say", "--", std::string(utf8)});
#endif
}

}
