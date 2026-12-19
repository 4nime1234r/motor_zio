#include "pack/PartStream.h"

#include "zio/pack/Patch.h"

#include <algorithm>
#include <system_error>

namespace fs = std::filesystem;

namespace zio::pack
{

bool PartBuffer::open(const fs::path& package)
{
    std::error_code ec;
    parts_ = packageParts(package);
    for (const fs::path& part : parts_)
    {
        const std::uint64_t size = fs::file_size(part, ec);
        if (ec)
            return false;
        sizes_.push_back(size);
        total_ += size;
    }
    return !parts_.empty();
}

PartBuffer::int_type PartBuffer::underflow()
{
    if (gptr() < egptr())
        return traits_type::to_int_type(*gptr());
    if (next_ >= total_)
        return traits_type::eof();

    std::uint64_t start = 0;
    std::size_t index   = 0;
    while (next_ >= start + sizes_[index])
        start += sizes_[index++];
    if (!file_.is_open() || index != current_)
    {
        file_.close();
        file_.clear();
        file_.open(parts_[index], std::ios::binary);
        current_ = index;
    }
    file_.clear();
    file_.seekg(static_cast<std::streamoff>(next_ - start));
    const std::uint64_t want = std::min<std::uint64_t>(sizeof(buffer_), start + sizes_[index] - next_);
    file_.read(buffer_, static_cast<std::streamsize>(want));
    const std::streamsize got = file_.gcount();
    if (got <= 0)
        return traits_type::eof();
    next_ += static_cast<std::uint64_t>(got);
    setg(buffer_, buffer_, buffer_ + got);
    return traits_type::to_int_type(*gptr());
}

PartBuffer::pos_type PartBuffer::seekoff(off_type offset, std::ios_base::seekdir direction, std::ios_base::openmode)
{
    const std::int64_t here = static_cast<std::int64_t>(next_) - (egptr() - gptr());
    std::int64_t target     = offset;
    if (direction == std::ios_base::cur)
        target += here;
    else if (direction == std::ios_base::end)
        target += static_cast<std::int64_t>(total_);
    if (target < 0 || static_cast<std::uint64_t>(target) > total_)
        return pos_type(off_type(-1));
    next_ = static_cast<std::uint64_t>(target);
    setg(buffer_, buffer_, buffer_);
    return pos_type(target);
}

PartBuffer::pos_type PartBuffer::seekpos(pos_type position, std::ios_base::openmode mode)
{
    return seekoff(off_type(position), std::ios_base::beg, mode);
}

}
