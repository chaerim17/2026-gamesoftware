#pragma once
#include <filesystem>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Platform
{
    void Initialize(const char* executable);
    std::filesystem::path ExecutableDirectory();
    std::uint64_t ProcessId();
    bool WriteAtomic(const std::filesystem::path& path, const void* bytes, size_t size, bool durable = false);
    bool LaunchPython(const std::filesystem::path& script, const std::filesystem::path& data);
}
