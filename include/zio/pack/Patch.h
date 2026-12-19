#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "zio/core/Platform.h"
#include "zio/pack/Package.h"

namespace zio::pack
{

inline constexpr const char* kPatchList = "zio.patch";

using Manifest = std::map<std::string, std::string>;

struct PatchSet
{
    std::vector<FileEntry> changed;
    std::vector<std::string> removed;
};

ZIO_API std::vector<std::filesystem::path> packageParts(const std::filesystem::path& package);
ZIO_API bool packageExists(const std::filesystem::path& package);
ZIO_API void removePackage(const std::filesystem::path& package);
ZIO_API bool splitPackage(const std::filesystem::path& package, std::uint64_t partBytes, std::string* error = nullptr);

ZIO_API std::string hashFile(const std::filesystem::path& file);
ZIO_API Manifest buildManifest(const std::vector<FileEntry>& files);
ZIO_API bool writeManifest(const std::filesystem::path& file, const Manifest& manifest, const std::string& id);
ZIO_API bool readManifest(const std::filesystem::path& file, Manifest& manifest, std::string& id);
ZIO_API PatchSet diffFiles(const std::vector<FileEntry>& files, const Manifest& base);

ZIO_API bool checkCredentials(const std::filesystem::path& package, const OpenCredentials& credentials,
                              std::string* error = nullptr);
ZIO_API bool applyPatch(const std::filesystem::path& base, const std::filesystem::path& patch,
                        const std::filesystem::path& destination, const OpenCredentials& credentials,
                        std::string* error = nullptr);

}
