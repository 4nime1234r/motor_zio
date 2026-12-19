#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "zio/pack/Patch.h"

namespace fs = std::filesystem;
using namespace zio::pack;

namespace
{

int failures = 0;

void check(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::cerr << "FALLO: " << what << "\n";
    ++failures;
}

void write(const fs::path& file, const std::string& text)
{
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

std::string read(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

}

int main()
{
    const fs::path base = fs::current_path() / "patch_test";
    fs::remove_all(base);
    fs::create_directories(base);

    std::string big;
    std::uint32_t seed = 1;
    for (int i = 0; i < 300000; ++i)
        big += static_cast<char>((seed = seed * 1103515245u + 12345u) >> 24);
    write(base / "a.bin", big);
    write(base / "b.txt", "viejo");
    write(base / "c.txt", "sobra");
    const std::vector<FileEntry> first = {{base / "a.bin", "a.bin"}, {base / "b.txt", "b.txt"}, {base / "c.txt", "c.txt"}};

    PackageInfo info;
    info.name = "Juego";
    info.id   = newPackageId();
    WriteOptions options;
    options.password       = "contrasena1";
    options.argonMemoryKiB = 64;
    options.argonPasses    = 1;
    options.signer         = generateSigningKey();

    std::string error;
    const fs::path game = base / "juego.zgame";
    check(writePackage(first, game, info, options, &error), "paquete: " + error);
    check(splitPackage(game, 40000, &error), "dividir: " + error);
    check(!fs::exists(game) && packageParts(game).size() > 2 && packageExists(game), "partes");
    check(verifySignature(game, &error), "firma de las partes: " + error);

    OpenCredentials good;
    good.password = "contrasena1";
    OpenCredentials bad;
    bad.password = "otra-distinta";
    check(checkCredentials(game, good, &error), "clave correcta: " + error);
    check(!checkCredentials(game, bad, &error), "clave incorrecta");

    const fs::path out = base / "out";
    check(extractPackage(game, out, good, nullptr, &error), "extraer partes: " + error);
    check(read(out / "a.bin") == big, "contenido");

    const Manifest manifest = buildManifest(first);
    std::string id;
    Manifest loaded;
    check(writeManifest(base / "m.txt", manifest, info.id) && readManifest(base / "m.txt", loaded, id), "manifiesto");
    check(id == info.id && loaded == manifest, "manifiesto igual");

    write(base / "b.txt", "nuevo");
    write(base / "d.txt", "extra");
    PatchSet set = diffFiles({first[0], first[1], {base / "d.txt", "d.txt"}}, loaded);
    check(set.changed.size() == 2 && set.removed.size() == 1 && set.removed.front() == "c.txt", "diferencias");

    std::string list;
    for (const std::string& path : set.removed)
        list += path + "\n";
    write(base / "lista", list);
    set.changed.push_back({base / "lista", kPatchList});
    const fs::path patch = base / "juego.zpatch";
    check(writePackage(set.changed, patch, info, options, &error), "parche: " + error);
    check(applyPatch(game, patch, out, good, &error), "aplicar: " + error);
    check(read(out / "b.txt") == "nuevo" && read(out / "d.txt") == "extra", "cambios aplicados");
    check(!fs::exists(out / "c.txt") && !fs::exists(out / kPatchList) && read(out / "a.bin") == big, "borrados");

    options.signer = generateSigningKey();
    check(writePackage(set.changed, patch, info, options, &error), "parche ajeno: " + error);
    check(!applyPatch(game, patch, out, good, &error), "firma ajena rechazada");

    removePackage(game);
    check(!packageExists(game), "borrar partes");

    fs::remove_all(base);
    return failures == 0 ? 0 : 1;
}
