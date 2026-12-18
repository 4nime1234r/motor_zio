#include "zio/pack/TrustList.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace zio::pack
{

namespace
{

std::string clean(std::string text)
{
    std::replace_if(text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
    return text;
}

bool writeAuthors(const fs::path& file, const std::vector<TrustedAuthor>& authors)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    for (const TrustedAuthor& author : authors)
        out << author.fingerprint << '\t' << author.name << '\n';
    return static_cast<bool>(out);
}

}

fs::path defaultTrustFile()
{
#ifdef _WIN32
    const char* base = std::getenv("APPDATA");
    if (base && *base)
        return fs::path(base) / "Zio" / "autores_confianza.txt";
#else
    const char* base = std::getenv("HOME");
    if (base && *base)
        return fs::path(base) / ".config" / "zio" / "autores_confianza.txt";
#endif
    return {};
}

std::vector<TrustedAuthor> readTrustedAuthors(const fs::path& file)
{
    std::vector<TrustedAuthor> authors;
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0)
            continue;
        authors.push_back({line.substr(0, tab), line.substr(tab + 1)});
    }
    return authors;
}

AuthorTrust checkAuthor(const fs::path& file, const std::string& fingerprint, const std::string& name)
{
    const std::vector<TrustedAuthor> authors = readTrustedAuthors(file);
    for (const TrustedAuthor& author : authors)
        if (author.fingerprint == fingerprint)
            return AuthorTrust::Trusted;
    for (const TrustedAuthor& author : authors)
        if (!name.empty() && author.name == clean(name))
            return AuthorTrust::Mismatch;
    return AuthorTrust::Unknown;
}

bool trustAuthor(const fs::path& file, const std::string& fingerprint, const std::string& name)
{
    if (file.empty() || fingerprint.empty())
        return false;
    std::vector<TrustedAuthor> authors = readTrustedAuthors(file);
    std::erase_if(authors, [&](const TrustedAuthor& author) { return author.fingerprint == fingerprint; });
    authors.push_back({fingerprint, clean(name)});
    return writeAuthors(file, authors);
}

bool forgetAuthor(const fs::path& file, const std::string& fingerprint)
{
    std::vector<TrustedAuthor> authors = readTrustedAuthors(file);
    if (std::erase_if(authors, [&](const TrustedAuthor& author) { return author.fingerprint == fingerprint; }) == 0)
        return false;
    return writeAuthors(file, authors);
}

}
