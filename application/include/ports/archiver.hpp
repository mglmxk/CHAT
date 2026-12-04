#pragma once
#include <future>
#include <string>
#include <cstddef>

class IArchiver {
public:
    virtual ~IArchiver() = default;
    virtual std::future<size_t> archive(const std::string& room, const std::string& path) = 0;
};