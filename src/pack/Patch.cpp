#include "zio/pack/Patch.h"

#include <monocypher.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace zio::pack
{

namespace
{

constexpr int kMaxParts = 999;

void setError(std::string* error, const std::string& message)
{
    if (error)
        *error = message;
}

fs::path partPath(const fs::path& package, int index)
{
    char suffix[8];
    std::snprintf(suffix, sizeof(suffix), ".%03d", index);
    fs::path part = package;
    part += suffix;
    return part;
}

}

std::vector<fs::path> packageParts(const fs::path& package)
{
    std::error_code ec;
    if (fs::is_regular_file(package, ec))
        return {package};
    std::vector<fs::path> parts;
    for (int i = 1; i <= kMaxParts && fs::is_regular_file(partPath(package, i), ec); ++i)
        parts.push_back(partPath(package, i));
    return parts;
}

bool packageExists(const fs::path& package) { return !packageParts(package).empty(); }

void removePackage(const fs::path& package)
{
    std::error_code ec;
    fs::remove(package, ec);
    for (int i = 1; i <= kMaxParts; ++i)
        if (!fs::remove(partPath(package, i), ec))
            break;
}

bool splitPackage(const fs::path& package, std::uint64_t partBytes, std::string* error)
{
    std::error_code ec;
    const std::uint64_t total = fs::file_size(package, ec);
    if (ec || partBytes == 0)
    {
        setError(error, "No se puede dividir " + package.string());
        return false;
    }
    if (total <= partBytes)
        return true;
    if ((total + partBytes - 1) / partBytes > kMaxParts)
    {
        setError(error, "Las partes son demasiado pequeñas para este juego.");
        return false;
    }

    std::ifstream in(package, std::ios::binary);
    std::vector<char> block(1 << 20);
    std::uint64_t remaining = total;
    for (int index = 1; remaining > 0; ++index)
    {
        std::ofstream out(partPath(package, index), std::ios::binary | std::ios::trunc);
        std::uint64_t left = std::min(partBytes, remaining);
        remaining -= left;
        while (left > 0)
        {
            const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(left, block.size()));
            in.read(block.data(), static_cast<std::streamsize>(want));
            out.write(block.data(), static_cast<std::streamsize>(want));
            if (!in || !out)
            {
                setError(error, "Fallo al escribir las partes del paquete.");
                return false;
            }
            left -= want;
        }
    }
    in.close();
    fs::remove(package, ec);
    return true;
}

std::string hashFile(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return {};
    crypto_blake2b_ctx state;
    crypto_blake2b_init(&state, 32);
    std::vector<char> block(1 << 16);
    while (in)
    {
        in.read(block.data(), static_cast<std::streamsize>(block.size()));
        crypto_blake2b_update(&state, reinterpret_cast<const std::uint8_t*>(block.data()), static_cast<std::size_t>(in.gcount()));
    }
    Key32 digest{};
    crypto_blake2b_final(&state, digest.data());
    return keyToText(digest);
}

Manifest buildManifest(const std::vector<FileEntry>& files)
{
    Manifest manifest;
    for (const FileEntry& entry : files)
        manifest[entry.archivePath] = hashFile(entry.file);
    return manifest;
}

bool writeManifest(const fs::path& file, const Manifest& manifest, const std::string& id)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << id << '\n';
    for (const auto& [path, hash] : manifest)
        out << hash << '\t' << path << '\n';
    return static_cast<bool>(out);
}

bool readManifest(const fs::path& file, Manifest& manifest, std::string& id)
{
    manifest.clear();
    std::ifstream in(file, std::ios::binary);
    if (!in || !std::getline(in, id))
        return false;
    std::string line;
    while (std::getline(in, line))
    {
        const std::size_t tab = line.find('\t');
        if (tab != std::string::npos)
            manifest[line.substr(tab + 1)] = line.substr(0, tab);
    }
    return true;
}

PatchSet diffFiles(const std::vector<FileEntry>& files, const Manifest& base)
{
    PatchSet set;
    Manifest left = base;
    for (const FileEntry& entry : files)
    {
        const auto it = left.find(entry.archivePath);
        if (it == left.end() || it->second != hashFile(entry.file))
            set.changed.push_back(entry);
        if (it != left.end())
            left.erase(it);
    }
    for (const auto& [path, hash] : left)
        set.removed.push_back(path);
    return set;
}

bool applyPatch(const fs::path& base, const fs::path& patch, const fs::path& destination, const OpenCredentials& credentials,
                std::string* error)
{
    PackageHeader original;
    PackageHeader update;
    if (!readHeader(base, original, error) || !readHeader(patch, update, error))
        return false;
    if (original.info.id != update.info.id)
    {
        setError(error, "La actualización es de otro juego.");
        return false;
    }
    if (original.signedPackage &&
        (!update.signedPackage || original.publicKey != update.publicKey || !verifySignature(patch, error)))
    {
        setError(error, "La actualización no está firmada por el autor del juego.");
        return false;
    }
    if (!extractPackage(patch, destination, credentials, nullptr, error))
        return false;

    const fs::path list = destination / kPatchList;
    std::ifstream in(list, std::ios::binary);
    std::string line;
    std::error_code ec;
    while (std::getline(in, line))
        if (isSafeArchivePath(line))
            fs::remove(destination / fs::path(line), ec);
    in.close();
    fs::remove(list, ec);
    return true;
}

}
