#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "zio/zio.h"

using namespace zio;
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

struct Cuerpo
{
    physics3d::BodyHandle handle;
    MeshNode* nodo;
};

}

class Prueba final : public core::Application
{
protected:
    bool onInit() override
    {
        auto* escena = scene::SceneStack::instance().run<scene3d::Scene3D>();
        escena->camera().position = {9.f, 6.5f, 11.f};
        escena->camera().target   = {0.f, 1.2f, 0.f};
        escena->light().direction = {-0.5f, -1.f, -0.35f};
        escena->light().shadows   = true;
        escena->environment().sky     = scene3d::SkyMode::Gradient;
        escena->environment().zenith  = {0.16f, 0.30f, 0.62f, 1.f};
        escena->environment().horizon = {0.78f, 0.84f, 0.92f, 1.f};

        auto& raiz  = escena->root();
        auto* suelo = raiz.addChild<MeshNode>(std::string("cube:1"));
        suelo->setPosition({0.f, -0.25f, 0.f});
        suelo->setScale({16.f, 0.5f, 16.f});
        suelo->setColor({0.55f, 0.57f, 0.62f, 1.f});

        physics3d::BodyDesc base;
        base.type     = physics3d::BodyType::Static;
        base.position = {0.f, -0.25f, 0.f};
        base.shape    = physics3d::BoxShape{{8.f, 0.25f, 8.f}};
        physics3d::World3D::instance().createBody(base);

        for (int fila = 0; fila < 5; ++fila)
            for (int i = 0; i < 5 - fila; ++i)
                caja(raiz, {-2.4f + static_cast<float>(i) * 1.02f + static_cast<float>(fila) * 0.51f,
                            0.5f + static_cast<float>(fila) * 1.001f, -1.f},
                     {0.95f, 0.45f + 0.1f * static_cast<float>(fila), 0.15f, 1.f});

        for (int i = 0; i < 14; ++i)
        {
            const math::Vec3 en{-1.5f + static_cast<float>((i * 7) % 9) * 0.55f, 3.f + static_cast<float>(i) * 0.75f,
                                0.8f + static_cast<float>((i * 5) % 7) * 0.4f};
            physics3d::BodyDesc cuerpo;
            cuerpo.position    = en;
            cuerpo.shape       = physics3d::SphereShape{0.45f};
            cuerpo.restitution = 0.6f;
            auto* nodo         = raiz.addChild<MeshNode>();
            nodo->setMesh(esfera(0.45f));
            nodo->setColor(i % 2 ? renderer::Color{0.20f, 0.65f, 0.95f, 1.f} : renderer::Color{0.45f, 0.85f, 0.35f, 1.f});
            MeshNode::MaterialOverride brillo;
            brillo.metallic  = 0.3f;
            brillo.roughness = 0.3f;
            nodo->setMaterialOverride(brillo);
            nodo->setPosition(en);
            cuerpos_.push_back({physics3d::World3D::instance().createBody(cuerpo), nodo});
        }

        auto* texto = hud_.root().addChild<scene2d::Label>(
            std::string("Zio 3D: cuerpos rigidos, rebote, friccion y sombras"), std::string("Segoe UI"), 24.f);
        texto->setAnchorPoint({0.f, 0.f});
        texto->setPosition({20.f, 14.f});
        return true;
    }

    void onRender(float) override
    {
        auto& device = render::Device::instance();
        device.beginFrame(render::ClearColor{0.55f, 0.7f, 0.9f, 1.f});
        if (auto* s = dynamic_cast<scene3d::Scene3D*>(scene::SceneStack::instance().current()))
            s->draw(config().windowWidth, config().windowHeight);
        renderer::BatchRenderer::instance().begin(config().windowWidth, config().windowHeight);
        hud_.draw();
        renderer::BatchRenderer::instance().end();
        device.endFrame();
    }

    void onAfterTick(float dt) override
    {
        auto& mundo = physics3d::World3D::instance();
        for (const Cuerpo& c : cuerpos_)
        {
            c.nodo->setPosition(mundo.position(c.handle));
            c.nodo->setRotation(mundo.rotation(c.handle));
        }
        hud_.update(dt);
        if (input::InputManager::instance().isKeyPressed(events::KeyCode::Escape))
            requestExit();
    }

private:
    void caja(scene3d::Node3D& raiz, math::Vec3 en, renderer::Color color)
    {
        physics3d::BodyDesc cuerpo;
        cuerpo.position    = en;
        cuerpo.shape       = physics3d::BoxShape{{0.5f, 0.5f, 0.5f}};
        cuerpo.restitution = 0.f;
        cuerpo.friction    = 0.8f;
        auto* nodo         = raiz.addChild<MeshNode>(std::string("cube:1"));
        nodo->setColor(color);
        nodo->setPosition(en);
        cuerpos_.push_back({physics3d::World3D::instance().createBody(cuerpo), nodo});
    }

    scene2d::Scene2D hud_;
    std::vector<Cuerpo> cuerpos_;
};

int main()
{
    core::AppConfig config;
    config.title        = "Zio Fisica 3D";
    config.windowWidth  = 960;
    config.windowHeight = 600;
    config.targetFps    = 60;

    Prueba app;
    app.run(config);
    return 0;
}
