#pragma once

#if !defined(_WIN32)

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <system_error>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace zio::process
{

struct Child
{
    pid_t pid = -1;
    int in    = -1;
    int out   = -1;
};

inline std::filesystem::path selfPath()
{
    std::error_code ec;
    return std::filesystem::read_symlink("/proc/self/exe", ec);
}

inline std::filesystem::path findInPath(const std::string& name)
{
    namespace fs = std::filesystem;
    if (name.find('/') != std::string::npos)
        return access(name.c_str(), X_OK) == 0 ? fs::path(name) : fs::path();
    const char* variable = std::getenv("PATH");
    const std::string all = variable ? variable : "/usr/local/bin:/usr/bin:/bin";
    for (std::size_t start = 0; start <= all.size();)
    {
        std::size_t end = all.find(':', start);
        if (end == std::string::npos)
            end = all.size();
        if (end > start)
        {
            const fs::path candidate = fs::path(all.substr(start, end - start)) / name;
            std::error_code ec;
            if (access(candidate.c_str(), X_OK) == 0 && fs::is_regular_file(candidate, ec))
                return candidate;
        }
        start = end + 1;
    }
    return {};
}

inline void closeFd(int& fd)
{
    if (fd >= 0)
        ::close(fd);
    fd = -1;
}

inline bool spawn(const std::vector<std::string>& arguments, const std::filesystem::path& directory, bool pipeInput,
                  bool pipeOutput, Child& child)
{
    if (arguments.empty())
        return false;
    int input[2]  = {-1, -1};
    int output[2] = {-1, -1};
    int status[2] = {-1, -1};
    const auto closeAll = [&]() {
        for (int* fd : {&input[0], &input[1], &output[0], &output[1], &status[0], &status[1]})
            closeFd(*fd);
    };
    if ((pipeInput && pipe2(input, O_CLOEXEC) != 0) || (pipeOutput && pipe2(output, O_CLOEXEC) != 0) ||
        pipe2(status, O_CLOEXEC) != 0)
    {
        closeAll();
        return false;
    }
    std::vector<char*> argv;
    for (const std::string& argument : arguments)
        argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);
    const std::string where = directory.string();

    const pid_t pid = fork();
    if (pid == 0)
    {
        if (pipeInput)
            dup2(input[0], STDIN_FILENO);
        if (pipeOutput)
        {
            dup2(output[1], STDOUT_FILENO);
            dup2(output[1], STDERR_FILENO);
        }
        if (where.empty() || chdir(where.c_str()) == 0)
            execvp(argv[0], argv.data());
        const int failure = errno;
        [[maybe_unused]] const ssize_t sent = write(status[1], &failure, sizeof(failure));
        _exit(127);
    }
    if (pid < 0)
    {
        closeAll();
        return false;
    }
    closeFd(status[1]);
    int failure  = 0;
    ssize_t read_ = 0;
    do
        read_ = read(status[0], &failure, sizeof(failure));
    while (read_ < 0 && errno == EINTR);
    closeFd(status[0]);
    if (read_ > 0)
    {
        waitpid(pid, nullptr, 0);
        closeAll();
        return false;
    }
    closeFd(input[0]);
    closeFd(output[1]);
    child.pid = pid;
    child.in  = input[1];
    child.out = output[0];
    if (child.in >= 0)
        std::signal(SIGPIPE, SIG_IGN);
    return true;
}

inline bool readAvailable(int fd, std::string& into, int timeoutMs = 0)
{
    if (fd < 0)
        return false;
    bool got = false;
    for (;;)
    {
        pollfd wait{fd, POLLIN, 0};
        if (poll(&wait, 1, got ? 0 : timeoutMs) <= 0)
            return got;
        char chunk[4096];
        const ssize_t count = read(fd, chunk, sizeof(chunk));
        if (count <= 0)
            return got;
        into.append(chunk, static_cast<std::size_t>(count));
        got = true;
    }
}

inline bool writeAll(int fd, const std::string& text)
{
    std::size_t done = 0;
    while (fd >= 0 && done < text.size())
    {
        const ssize_t count = write(fd, text.data() + done, text.size() - done);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return false;
        done += static_cast<std::size_t>(count);
    }
    return fd >= 0;
}

inline bool finished(Child& child, int* exitCode = nullptr)
{
    if (child.pid < 0)
        return true;
    int state = 0;
    if (waitpid(child.pid, &state, WNOHANG) != child.pid)
        return false;
    if (exitCode)
        *exitCode = WIFEXITED(state) ? WEXITSTATUS(state) : 128 + WTERMSIG(state);
    child.pid = -1;
    return true;
}

inline void terminate(Child& child)
{
    if (child.pid >= 0)
    {
        kill(child.pid, SIGKILL);
        waitpid(child.pid, nullptr, 0);
        child.pid = -1;
    }
    closeFd(child.in);
    closeFd(child.out);
}

inline int run(const std::vector<std::string>& arguments, const std::filesystem::path& directory,
               const std::function<void(const std::string&)>& onLine)
{
    Child child;
    if (!spawn(arguments, directory, false, true, child))
        return -1;
    std::string pending;
    const auto flush = [&]() {
        std::size_t newline = 0;
        while ((newline = pending.find('\n')) != std::string::npos)
        {
            std::string line = pending.substr(0, newline);
            pending.erase(0, newline + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                line.pop_back();
            if (!line.empty() && onLine)
                onLine(line);
        }
    };
    char chunk[4096];
    ssize_t count = 0;
    while ((count = read(child.out, chunk, sizeof(chunk))) > 0 || (count < 0 && errno == EINTR))
    {
        if (count > 0)
            pending.append(chunk, static_cast<std::size_t>(count));
        flush();
    }
    if (!pending.empty() && onLine)
        onLine(pending);
    int state = 0;
    waitpid(child.pid, &state, 0);
    closeFd(child.out);
    return WIFEXITED(state) ? WEXITSTATUS(state) : 128 + WTERMSIG(state);
}

inline bool launch(const std::vector<std::string>& arguments, const std::filesystem::path& directory = {})
{
    if (arguments.empty() || findInPath(arguments.front()).empty())
        return false;
    int status[2] = {-1, -1};
    if (pipe2(status, O_CLOEXEC) != 0)
        return false;
    std::vector<char*> argv;
    for (const std::string& argument : arguments)
        argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);
    const std::string where = directory.string();
    const pid_t middle      = fork();
    if (middle == 0)
    {
        if (fork() == 0)
        {
            setsid();
            if (where.empty() || chdir(where.c_str()) == 0)
                execvp(argv[0], argv.data());
            const int failure = errno;
            [[maybe_unused]] const ssize_t sent = write(status[1], &failure, sizeof(failure));
            _exit(127);
        }
        _exit(0);
    }
    closeFd(status[1]);
    int failure = 0;
    const bool failed = middle < 0 || read(status[0], &failure, sizeof(failure)) > 0;
    closeFd(status[0]);
    if (middle > 0)
        waitpid(middle, nullptr, 0);
    return !failed;
}

}

#endif
