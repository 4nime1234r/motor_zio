#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <streambuf>
#include <vector>

namespace zio::pack
{

class PartBuffer final : public std::streambuf
{
public:
    bool open(const std::filesystem::path& package);
    std::uint64_t size() const { return total_; }

protected:
    int_type underflow() override;
    pos_type seekoff(off_type offset, std::ios_base::seekdir direction, std::ios_base::openmode mode) override;
    pos_type seekpos(pos_type position, std::ios_base::openmode mode) override;

private:
    std::vector<std::filesystem::path> parts_;
    std::vector<std::uint64_t> sizes_;
    std::ifstream file_;
    std::size_t current_  = 0;
    std::uint64_t total_  = 0;
    std::uint64_t next_   = 0;
    char buffer_[65536]{};
};

class PartStream final : public std::istream
{
public:
    explicit PartStream(const std::filesystem::path& package) : std::istream(nullptr)
    {
        if (buffer_.open(package))
            rdbuf(&buffer_);
        else
            setstate(std::ios::failbit);
    }

    std::uint64_t size() const { return buffer_.size(); }

private:
    PartBuffer buffer_;
};

}
