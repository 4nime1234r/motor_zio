#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "zio/core/Platform.h"

namespace zio::pack
{

enum class AuthorTrust
{
    Unknown,
    Trusted,
    Mismatch,
};

struct TrustedAuthor
{
    std::string fingerprint;
    std::string name;
};

ZIO_API std::filesystem::path defaultTrustFile();
ZIO_API std::vector<TrustedAuthor> readTrustedAuthors(const std::filesystem::path& file);
ZIO_API AuthorTrust checkAuthor(const std::filesystem::path& file, const std::string& fingerprint, const std::string& name);
ZIO_API bool trustAuthor(const std::filesystem::path& file, const std::string& fingerprint, const std::string& name);
ZIO_API bool forgetAuthor(const std::filesystem::path& file, const std::string& fingerprint);

}
