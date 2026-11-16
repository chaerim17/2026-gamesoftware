#include "stdafx.h"
#include "Platform.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <system_error>
#include <cerrno>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
extern char** environ;
#endif

namespace
{
    std::filesystem::path executableDirectory;
#ifdef _WIN32
    std::wstring Quote(const std::wstring& value)
    {
        std::wstring out = L"\"";
        size_t slashes = 0;
        for (wchar_t c : value)
        {
            if (c == L'\\')
            {
                ++slashes;
                continue;
            }
            if (c == L'"')
                out.append(slashes * 2 + 1, L'\\');
            else
                out.append(slashes, L'\\');
            out += c;
            slashes = 0;
        }
        out.append(slashes * 2, L'\\');
        return out + L'"';
    }
#endif
}

void Platform::Initialize(const char* executable)
{
    namespace fs = std::filesystem;
    std::error_code error;
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    std::vector<wchar_t> path(32768);
    DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size && size < path.size())
        executableDirectory = fs::path(std::wstring(path.data(), size)).parent_path();
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> path(size);
    if (_NSGetExecutablePath(path.data(), &size) == 0)
        executableDirectory = fs::weakly_canonical(fs::path(path.data()), error).parent_path();
#else
    executableDirectory = fs::read_symlink("/proc/self/exe", error).parent_path();
#endif
    if (executableDirectory.empty())
        executableDirectory = fs::absolute(fs::u8path(executable ? executable : "."), error).parent_path();
    if (executableDirectory.empty())
        executableDirectory = fs::current_path(error);
}

std::filesystem::path Platform::ExecutableDirectory()
{
    return executableDirectory;
}

std::uint64_t Platform::ProcessId()
{
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

bool Platform::WriteAtomic(const std::filesystem::path& path, const void* bytes, size_t size, bool durable)
{
    auto temporary = path;
    temporary += "." + std::to_string(ProcessId()) + ".tmp";
    bool ok = false;
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(static_cast<const char*>(bytes), static_cast<std::streamsize>(size));
        file.close();
        ok = !file.fail();
    }
#ifdef _WIN32
    if (ok && durable)
    {
        HANDLE file = CreateFileW(temporary.c_str(),
            GENERIC_WRITE,
            FILE_SHARE_READ,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        ok = file != INVALID_HANDLE_VALUE && FlushFileBuffers(file) != 0;
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
    }
    if (ok)
        ok = MoveFileExW(temporary.c_str(),
                 path.c_str(),
                 MOVEFILE_REPLACE_EXISTING | (durable ? MOVEFILE_WRITE_THROUGH : 0)) != 0;
#else
    if (ok && durable)
    {
        int fd = open(temporary.c_str(), O_RDONLY);
        ok = fd >= 0 && fsync(fd) == 0;
        if (fd >= 0)
            close(fd);
    }
    if (ok)
        ok = rename(temporary.c_str(), path.c_str()) == 0;
    if (ok && durable)
    {
        int fd = open(path.parent_path().c_str(), O_RDONLY);
        ok = fd >= 0 && fsync(fd) == 0;
        if (fd >= 0)
            close(fd);
    }
#endif
    if (!ok)
    {
        std::error_code error;
        std::filesystem::remove(temporary, error);
    }
    return ok;
}

bool Platform::LaunchPython(const std::filesystem::path& script, const std::filesystem::path& data)
{
    if (!std::filesystem::is_regular_file(script))
        return false;
#ifdef _WIN32
    wchar_t executable[32768] = {};
    bool launcher = false;
    if (!SearchPathW(nullptr, L"python.exe", nullptr, 32768, executable, nullptr) &&
        !SearchPathW(nullptr, L"python3.exe", nullptr, 32768, executable, nullptr))
    {
        launcher = true;
        if (!SearchPathW(nullptr, L"py.exe", nullptr, 32768, executable, nullptr))
            return false;
    }
    std::wstring command = Quote(executable) + (launcher ? L" -3 " : L" ") + Quote(script.wstring()) +
                           L" --data " + Quote(data.wstring()) + L" --parent-pid " +
                           std::to_wstring(ProcessId());
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(executable,
            command.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            executableDirectory.c_str(),
            &startup,
            &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
#else
    std::vector<std::string> values = {
        "python3", script.u8string(), "--data", data.u8string(), "--parent-pid", std::to_string(ProcessId())};
    std::vector<char*> argv;
    for (auto& value : values)
        argv.push_back(value.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    auto log = data.parent_path() / "monitor-server.log";
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(
        &actions, STDOUT_FILENO, log.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
    posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    pid_t process = 0;
    int status = posix_spawnp(&process, "python3", &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (status != 0)
        return false;
    std::thread(
        [process]()
        {
            int result = 0;
            while (waitpid(process, &result, 0) < 0 && errno == EINTR)
            {
            }
        })
        .detach();
    return true;
#endif
}
