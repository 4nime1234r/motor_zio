#include <filesystem>
#include <iostream>

#include "zio/pack/TrustList.h"

namespace fs = std::filesystem;

int main()
{
    using namespace zio::pack;
    int failures     = 0;
    const auto check = [&](bool condition, const char* what) {
        if (condition)
            return;
        std::cerr << "FALLO: " << what << "\n";
        ++failures;
    };

    const fs::path file = fs::current_path() / "trust_test.txt";
    fs::remove(file);

    check(checkAuthor(file, "AAAA", "Ana") == AuthorTrust::Unknown, "lista vacia");
    check(trustAuthor(file, "AAAA", "Ana"), "guardar");
    check(checkAuthor(file, "AAAA", "Ana") == AuthorTrust::Trusted, "autor de confianza");
    check(checkAuthor(file, "BBBB", "Ana") == AuthorTrust::Mismatch, "mismo nombre con otra huella");
    check(checkAuthor(file, "BBBB", "Leo") == AuthorTrust::Unknown, "autor desconocido");
    check(trustAuthor(file, "AAAA", "Ana\tMaria"), "actualizar");
    check(readTrustedAuthors(file).size() == 1, "sin duplicados");
    check(forgetAuthor(file, "AAAA"), "olvidar");
    check(checkAuthor(file, "AAAA", "Ana") == AuthorTrust::Unknown, "olvidado");

    fs::remove(file);
    return failures == 0 ? 0 : 1;
}
