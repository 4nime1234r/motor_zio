#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "zio/assets/Compare.h"
#include "zio/assets/Image.h"
#include "zio/assets/Png.h"
#include "zio/core/Application.h"
#include "zio/render/Device.h"
#include "zio/scene3d/Mesh.h"
#include "zio/scene3d/Renderer3D.h"

using namespace zio;
namespace fs = std::filesystem;

namespace
{

int failures = 0;

bool flag(const char* variable)
{
    const char* value = std::getenv(variable);
    return value && *value && *value != '0';
}

void compare(const std::string& name, const assets::Image& actual)
{
    const fs::path reference = fs::path(ZIO_SOURCE_DIR) / "tests" / "reference" / (name + ".png");
    if (flag("ZIO_UPDATE_REFERENCES"))
    {
        fs::create_directories(reference.parent_path());
        if (!assets::savePng(actual, reference.string()))
            ++failures;
        std::printf("[referencia] %s\n", name.c_str());
        return;
    }
    const auto expected = assets::decodeImageFile(reference.string());
    if (!expected)
    {
        std::printf("[FALLO] %s: falta la imagen de referencia\n", name.c_str());
        ++failures;
        return;
    }
    const assets::ImageDiff diff = assets::compareImages(*expected, actual, 12);
    const bool ok                = diff.comparable && diff.ratio() <= 0.005;
    std::printf("%s %s: %zu pixeles distintos, diferencia maxima %d\n", ok ? "[ok]  " : "[FALLO]", name.c_str(),
                diff.different, diff.maxDelta);
    if (ok)
        return;
    ++failures;
    assets::savePng(actual, name + "_obtenida.png");
    if (diff.comparable)
        assets::savePng(diff.highlight, name + "_diferencias.png");
}

class RenderScenes final : public core::Application
{
public:
    int frames = 0;

protected:
    bool onInit() override { return true; }

    void onRender(float) override
    {
        auto& renderer = scene3d::Renderer3D::instance();
        if (frames < 3 || frames > 5 || !renderer.ensureInitialized())
            return;

        scene3d::Camera camera;
        camera.position = {3.f, 3.f, 5.f};
        camera.target   = {0.f, 0.f, 0.f};
        scene3d::Light light;
        light.shadows = frames == 4;
        if (frames == 4)
            light.direction = {0.9f, -1.f, -0.2f};
        scene3d::Environment environment;
        if (frames == 5)
        {
            environment.sky     = scene3d::SkyMode::Gradient;
            environment.zenith  = {0.1f, 0.2f, 0.7f, 1.f};
            environment.horizon = {0.8f, 0.6f, 0.4f, 1.f};
            environment.ground  = {0.2f, 0.2f, 0.2f, 1.f};
        }

        auto& device    = render::Device::instance();
        const auto cube = scene3d::Mesh::cube(1.f);
        device.beginFrame(render::ClearColor{0.05f, 0.05f, 0.05f, 1.f});
        renderer.setEnvironment(environment);
        renderer.begin(camera, light, 320, 180);
        renderer.drawMesh(*cube, math::Mat4::translation({0.f, 0.4f, 0.f}), renderer::Color{0.9f, 0.5f, 0.2f, 1.f});
        renderer.drawMesh(*cube, math::Mat4::translation({0.f, -0.6f, 0.f}) * math::Mat4::scale({5.f, 0.1f, 5.f}),
                          renderer::Color::white());
        renderer.end();
        assets::Image image;
        const bool read = device.readBackImage(image);
        device.endFrame();
        renderer.setEnvironment(scene3d::Environment{});

        const char* name = frames == 3 ? "cubo" : frames == 4 ? "sombra" : "cielo";
        if (read)
            compare(name, image);
        else
        {
            std::printf("[FALLO] %s: no se pudo leer la imagen\n", name);
            ++failures;
        }
    }

    void onBeforeTick(float) override
    {
        if (++frames >= 7)
            requestExit();
    }
};

}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    assets::Image a;
    a.width       = 2;
    a.height      = 1;
    a.pixelsRgba8 = {10, 10, 10, 255, 20, 20, 20, 255};
    assets::Image b = a;
    b.pixelsRgba8[4] = 60;
    const assets::ImageDiff diff = assets::compareImages(a, b, 5);
    if (!diff.comparable || diff.different != 1 || diff.maxDelta != 40 || assets::compareImages(a, a).different != 0)
    {
        std::printf("[FALLO] comparacion de imagenes\n");
        return 1;
    }

    RenderScenes app;
    core::AppConfig config;
    config.title        = "zio render";
    config.windowWidth  = 320;
    config.windowHeight = 180;
    const bool ran      = app.run(config);
    if (!ran || !app.isRenderReady())
    {
        std::printf("[omitida] no hay ventana o Vulkan disponible en este equipo\n");
        return flag("ZIO_REQUIRE_RENDER") ? 1 : 77;
    }
    return failures == 0 ? 0 : 1;
}
