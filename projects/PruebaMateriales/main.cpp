#include <cmath>
#include <memory>
#include <string>

#include "zio/zio.h"

using namespace zio;
using scene3d::LightNode;
using scene3d::MeshNode;

namespace
{

std::shared_ptr<scene3d::Mesh> esfera(float radio)
{
    constexpr int kAnillos = 24;
    constexpr int kGajos   = 32;
    constexpr float kPi    = 3.14159265f;
    auto malla             = std::make_shared<scene3d::Mesh>();
    const auto punto       = [radio](int anillo, int gajo) {
        const float a = kPi * static_cast<float>(anillo) / kAnillos;
        const float b = 2.f * kPi * static_cast<float>(gajo) / kGajos;
        const math::Vec3 n{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)};
        scene3d::Vertex3D v;
        v.position = n * radio;
        v.normal   = n;
        return v;
    };
    for (int i = 0; i < kAnillos; ++i)
        for (int j = 0; j < kGajos; ++j)
        {
            const auto a = punto(i, j), b = punto(i + 1, j), c = punto(i + 1, j + 1), d = punto(i, j + 1);
            for (const auto& v : {a, c, b, a, d, c})
                malla->vertices.push_back(v);
        }
    return malla;
}

}

class Prueba final : public core::Application
{
protected:
    bool onInit() override
    {
        auto* escena = scene::SceneStack::instance().run<scene3d::Scene3D>();
        escena->camera().position = {0.f, 5.2f, 10.5f};
        escena->camera().target   = {0.f, 1.3f, 0.f};
        escena->light().direction = {-0.4f, -1.f, -0.5f};
        escena->light().ambient   = 0.22f;
        escena->light().shadows   = true;

        auto& entorno          = escena->environment();
        entorno.sky            = scene3d::SkyMode::Gradient;
        entorno.zenith         = {0.03f, 0.04f, 0.10f, 1.f};
        entorno.horizon        = {0.28f, 0.22f, 0.36f, 1.f};
        entorno.fog            = scene3d::FogMode::Linear;
        entorno.fogColor       = {0.20f, 0.17f, 0.28f, 1.f};
        entorno.fogStart       = 14.f;
        entorno.fogEnd         = 40.f;
        entorno.bloom          = true;
        entorno.bloomThreshold = 0.75f;
        entorno.bloomIntensity = 0.9f;

        auto& raiz  = escena->root();
        auto* suelo = raiz.addChild<MeshNode>(std::string("cube:1"));
        suelo->setPosition({0.f, -0.25f, 0.f});
        suelo->setScale({30.f, 0.5f, 30.f});
        suelo->setColor({0.34f, 0.34f, 0.38f, 1.f});

        for (int fila = 0; fila < 3; ++fila)
            for (int i = 0; i < 6; ++i)
            {
                auto* bola = raiz.addChild<MeshNode>();
                bola->setMesh(esfera(0.55f));
                bola->setColor({0.95f, 0.66f, 0.30f, 1.f});
                MeshNode::MaterialOverride material;
                material.metallic  = static_cast<float>(fila) * 0.5f;
                material.roughness = 0.08f + static_cast<float>(i) * 0.17f;
                bola->setMaterialOverride(material);
                bola->setPosition({-3.75f + static_cast<float>(i) * 1.5f, 0.6f + static_cast<float>(fila) * 1.25f,
                                   -static_cast<float>(fila) * 0.9f});
            }

        const renderer::Color neon[3] = {{1.f, 0.25f, 0.55f, 1.f}, {0.25f, 0.9f, 1.f, 1.f}, {0.6f, 1.f, 0.3f, 1.f}};
        for (int i = 0; i < 3; ++i)
        {
            const float x = -4.5f + static_cast<float>(i) * 4.5f;
            auto* barra   = raiz.addChild<MeshNode>(std::string("cube:1"));
            barra->setPosition({x, 1.7f, -4.f});
            barra->setScale({0.25f, 3.4f, 0.25f});
            barra->setColor(neon[i]);
            MeshNode::MaterialOverride emisivo;
            emisivo.emissive[0] = neon[i].r * 1.6f;
            emisivo.emissive[1] = neon[i].g * 1.6f;
            emisivo.emissive[2] = neon[i].b * 1.6f;
            barra->setMaterialOverride(emisivo);

            auto* luz = raiz.addChild<LightNode>();
            luz->setLightType(scene3d::LightType::Point);
            luz->setColor(neon[i]);
            luz->setIntensity(2.2f);
            luz->setRange(7.f);
            luz->setPosition({x, 2.f, -2.6f});
        }

        auto* vidrio = raiz.addChild<MeshNode>(std::string("cube:1"));
        vidrio->setPosition({3.4f, 0.9f, 2.f});
        vidrio->setScale({1.6f, 1.8f, 0.15f});
        vidrio->setColor({0.4f, 0.8f, 1.f, 0.35f});

        auto* texto = hud_.root().addChild<scene2d::Label>(
            std::string("Zio: materiales PBR, emisivos con bloom, luces, niebla y transparencia"), std::string("Segoe UI"),
            22.f);
        texto->setAnchorPoint({0.f, 0.f});
        texto->setPosition({20.f, 14.f});
        return true;
    }

    void onRender(float) override
    {
        auto& device = render::Device::instance();
        device.beginFrame(render::ClearColor{0.05f, 0.05f, 0.09f, 1.f});
        if (auto* s = dynamic_cast<scene3d::Scene3D*>(scene::SceneStack::instance().current()))
            s->draw(config().windowWidth, config().windowHeight);
        renderer::BatchRenderer::instance().begin(config().windowWidth, config().windowHeight);
        hud_.draw();
        renderer::BatchRenderer::instance().end();
        device.endFrame();
    }

    void onAfterTick(float dt) override
    {
        hud_.update(dt);
        if (input::InputManager::instance().isKeyPressed(events::KeyCode::Escape))
            requestExit();
    }

private:
    scene2d::Scene2D hud_;
};

int main()
{
    core::AppConfig config;
    config.title        = "Zio Materiales";
    config.windowWidth  = 960;
    config.windowHeight = 600;
    config.targetFps    = 60;

    Prueba app;
    app.run(config);
    return 0;
}
