#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "zio/zio.h"
#include "zio/scene2d/ParticleEmitter.h"
#include "zio/scene2d/TileMap.h"

using namespace zio;

namespace
{

struct Cuerpo
{
    physics::BodyHandle handle;
    scene2d::Sprite* sprite;
};

}

class Prueba final : public core::Application
{
protected:
    bool onInit() override
    {
        auto* escena = scene::SceneStack::instance().run<scene2d::Scene2D>();
        auto& raiz   = escena->root();

        auto* mapa = raiz.addChild<scene2d::TileMap>();
        mapa->setTexturePath("mosaicos.png");
        mapa->setTileset(4, 1);
        mapa->setTileSize({32.f, 32.f});
        mapa->setMapSize(30, 19);
        for (int x = 0; x < 30; ++x)
        {
            const bool agua = x >= 12 && x <= 17;
            mapa->setTile(x, 16, agua ? 3 : 0);
            mapa->setTile(x, 17, agua ? 3 : 1);
            mapa->setTile(x, 18, 1);
        }
        for (int x = 3; x <= 8; ++x)
            mapa->setTile(x, 11, 2);
        for (int x = 21; x <= 26; ++x)
            mapa->setTile(x, 9, 2);

        heroe_ = raiz.addChild<scene2d::Sprite>("heroe.png");
        heroe_->setSheet(4, 1);
        heroe_->setAnchorPoint({0.5f, 1.f});
        heroe_->setScale({2.f, 2.f});
        heroe_->setPosition({210.f, 352.f});
        heroe_->addAnimation({"andar", 0, 3, 8.f, true});
        heroe_->play("andar");

        auto* fuente = raiz.addChild<scene2d::ParticleEmitter>();
        fuente->setPosition({770.f, 286.f});
        auto& chorro     = fuente->settings();
        chorro.rate      = 220.f;
        chorro.lifeMin   = 1.0f;
        chorro.lifeMax   = 1.7f;
        chorro.speedMin  = 160.f;
        chorro.speedMax  = 260.f;
        chorro.spread    = 40.f;
        chorro.gravity   = {0.f, 260.f};
        chorro.sizeStart = 9.f;

        auto& mundo = physics::World::instance();
        mundo.setGravity({0.f, 700.f});
        suelo({480.f, 528.f}, {480.f, 16.f});
        suelo({192.f, 368.f}, {96.f, 16.f});
        suelo({768.f, 304.f}, {96.f, 16.f});

        for (int i = 0; i < 26; ++i)
        {
            const bool redondo  = i % 2 == 0;
            const float lado    = 30.f;
            const math::Vec2 en = {330.f + static_cast<float>((i * 67) % 320), 40.f + static_cast<float>(i * 17 % 210)};
            physics::BodyDesc cuerpo;
            cuerpo.position    = en;
            cuerpo.restitution = redondo ? 0.55f : 0.1f;
            if (redondo)
                cuerpo.shape = physics::Circle{{0.f, 0.f}, lado * 0.5f};
            else
                cuerpo.shape = physics::AABB::fromHalfExtents({lado * 0.5f, lado * 0.5f});
            auto* sprite = raiz.addChild<scene2d::Sprite>(redondo ? "pelota.png" : "caja.png");
            sprite->setAnchorPoint({0.5f, 0.5f});
            sprite->setScale({lado / 32.f, lado / 32.f});
            sprite->setPosition(en);
            cuerpos_.push_back({mundo.createBody(cuerpo), sprite});
        }

        auto* titulo = raiz.addChild<scene2d::Label>(
            std::string("Zio 2D: mosaicos, sprites animados, particulas y fisica"), std::string("Segoe UI"), 24.f);
        titulo->setAnchorPoint({0.f, 0.f});
        titulo->setPosition({20.f, 14.f});
        return true;
    }

    void onRender(float) override
    {
        auto& device = render::Device::instance();
        device.beginFrame(render::ClearColor{0.36f, 0.58f, 0.82f, 1.f});
        renderer::BatchRenderer::instance().begin(config().windowWidth, config().windowHeight);
        if (auto* s = dynamic_cast<scene2d::Scene2D*>(scene::SceneStack::instance().current()))
            s->draw();
        renderer::BatchRenderer::instance().end();
        device.endFrame();
    }

    void onAfterTick(float dt) override
    {
        for (const Cuerpo& c : cuerpos_)
            c.sprite->setPosition(physics::World::instance().position(c.handle));
        tiempo_ += dt;
        heroe_->setPosition({192.f + std::sin(tiempo_) * 70.f, 352.f});
        if (input::InputManager::instance().isKeyPressed(events::KeyCode::Escape))
            requestExit();
    }

private:
    void suelo(math::Vec2 centro, math::Vec2 medio)
    {
        physics::BodyDesc cuerpo;
        cuerpo.type     = physics::BodyType::Static;
        cuerpo.position = centro;
        cuerpo.shape    = physics::AABB::fromHalfExtents(medio);
        physics::World::instance().createBody(cuerpo);
    }

    scene2d::Sprite* heroe_ = nullptr;
    std::vector<Cuerpo> cuerpos_;
    float tiempo_ = 0.f;
};

int main()
{
    core::AppConfig config;
    config.title        = "Zio 2D";
    config.windowWidth  = 960;
    config.windowHeight = 600;
    config.targetFps    = 60;

    Prueba app;
    app.run(config);
    return 0;
}
