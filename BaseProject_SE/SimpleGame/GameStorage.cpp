#include "stdafx.h"
#include "GameStorage.h"
#include "Platform.h"
#include <cstring>
#include <fstream>
#include <iostream>

namespace
{
    constexpr uint32_t Magic = 0x41534831;

    uint32_t Checksum(const std::vector<unsigned char>& data)
    {
        uint32_t hash = 2166136261u;
        for (unsigned char value : data)
            hash = (hash ^ value) * 16777619u;
        return hash;
    }
}

std::filesystem::path GameStorage::Directory()
{
    auto directory = Platform::ExecutableDirectory() / "GameData";
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    return error ? std::filesystem::path() : directory;
}

bool GameStorage::Read(const wchar_t* name, uint32_t version, size_t limit, std::vector<unsigned char>& data)
{
    data.clear();
    auto directory = Directory();
    if (directory.empty())
        return false;
    std::ifstream file(directory / name, std::ios::binary | std::ios::ate);
    if (!file)
        return false;
    auto size = file.tellg();
    uint32_t header[4] = {};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!file || header[0] != Magic || header[1] != version || header[2] > limit ||
        size != static_cast<std::streamoff>(sizeof(header) + header[2]))
        return false;
    data.resize(header[2]);
    if (!data.empty())
        file.read(reinterpret_cast<char*>(data.data()), data.size());
    if (!file || Checksum(data) != header[3])
    {
        data.clear();
        return false;
    }
    return true;
}

bool GameStorage::Write(const wchar_t* name, uint32_t version, const std::vector<unsigned char>& data)
{
    auto directory = Directory();
    if (directory.empty() || data.size() > 32 * 1024 * 1024)
        return false;
    uint32_t header[4] = {Magic, version, static_cast<uint32_t>(data.size()), Checksum(data)};
    std::vector<unsigned char> bytes(sizeof(header) + data.size());
    std::memcpy(bytes.data(), header, sizeof(header));
    if (!data.empty())
        std::memcpy(bytes.data() + sizeof(header), data.data(), data.size());
    bool ok = Platform::WriteAtomic(directory / name, bytes.data(), bytes.size(), true);
    if (!ok)
        std::cerr << "파일 저장 실패: " << (directory / name).u8string() << '\n';
    return ok;
}
