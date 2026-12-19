#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

namespace zio_editor
{

class GameOutput
{
public:
    ~GameOutput() { close(); }

    bool open(STARTUPINFOW& startup)
    {
        close();
        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        if (!CreatePipe(&read_, &write_, &security, 1 << 16))
            return false;
        SetHandleInformation(read_, HANDLE_FLAG_INHERIT, 0);
        startup.dwFlags |= STARTF_USESTDHANDLES;
        startup.hStdOutput = write_;
        startup.hStdError  = write_;
        return true;
    }

    void launched()
    {
        if (write_)
            CloseHandle(write_);
        write_ = nullptr;
    }

    std::vector<std::string> lines()
    {
        std::vector<std::string> out;
        DWORD available = 0;
        while (read_ && PeekNamedPipe(read_, nullptr, 0, nullptr, &available, nullptr) && available > 0)
        {
            char chunk[4096];
            DWORD read = 0;
            if (!ReadFile(read_, chunk, sizeof(chunk), &read, nullptr) || read == 0)
                break;
            pending_.append(chunk, read);
        }
        std::size_t newline = 0;
        while ((newline = pending_.find('\n')) != std::string::npos)
        {
            std::string line = pending_.substr(0, newline);
            pending_.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty())
                out.push_back(std::move(line));
        }
        return out;
    }

    void close()
    {
        launched();
        if (read_)
            CloseHandle(read_);
        read_ = nullptr;
        pending_.clear();
    }

private:
    HANDLE read_  = nullptr;
    HANDLE write_ = nullptr;
    std::string pending_;
};

}
