#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "zio/core/Platform.h"
#include "zio/math/Vec2.h"
#include "zio/render/Types.h"
#include "zio/renderer/Color.h"
#include "zio/renderer/Texture.h"
#include "zio/scene2d/Node.h"

namespace zio::scene2d
{

struct ParticleSettings
{
    float rate         = 30.f;
    int maxParticles   = 500;
    float lifeMin      = 0.8f;
    float lifeMax      = 1.4f;
    float speedMin     = 40.f;
    float speedMax     = 90.f;
    float angle        = -90.f;
    float spread       = 30.f;
    math::Vec2 gravity = {0.f, 0.f};
    float sizeStart    = 12.f;
    float sizeEnd      = 2.f;
    float spinMin      = 0.f;
    float spinMax      = 0.f;
    renderer::Color colorStart = {1.f, 0.8f, 0.3f, 1.f};
    renderer::Color colorEnd   = {1.f, 0.2f, 0.f, 0.f};
    bool localSpace    = false;
    bool oneShot       = false;
    int burstCount     = 0;
};

class ZIO_API ParticleEmitter final : public Node
{
public:
    ParticleEmitter() = default;

    ParticleSettings& settings() { return settings_; }
    const ParticleSettings& settings() const { return settings_; }

    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    void setTexture(std::shared_ptr<renderer::Texture> texture) { texture_ = std::move(texture); }

    void setEmitting(bool emitting) { emitting_ = emitting; }
    bool isEmitting() const { return emitting_; }

    void burst(int count);
    void reset();
    void seed(std::uint32_t value) { rng_ = value ? value : 1u; }

    int particleCount() const { return static_cast<int>(particles_.size()); }

    void setPipeline(render::PipelineHandle pipeline) { pipeline_ = pipeline; }

    void update(float dt) override;

protected:
    void onDraw() override;

private:
    struct Particle
    {
        math::Vec2 position;
        math::Vec2 velocity;
        float age      = 0.f;
        float life     = 1.f;
        float rotation = 0.f;
        float spin     = 0.f;
    };

    float random();
    float randomRange(float a, float b);
    void spawn();

    ParticleSettings settings_;
    std::vector<Particle> particles_;
    std::shared_ptr<renderer::Texture> texture_;
    std::string texturePath_;
    bool emitting_           = true;
    float carry_             = 0.f;
    bool burstDone_          = false;
    std::uint32_t rng_       = 0x9E3779B9u;
    render::PipelineHandle pipeline_ = render::kInvalidHandle;
};

}
