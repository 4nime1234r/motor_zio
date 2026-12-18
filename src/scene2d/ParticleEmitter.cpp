#include "zio/scene2d/ParticleEmitter.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "zio/renderer/BatchRenderer.h"

namespace zio::scene2d
{

namespace
{

constexpr float kDegToRad = 3.14159265358979323846f / 180.f;

renderer::Color mix(renderer::Color a, renderer::Color b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

}

void ParticleEmitter::setTexturePath(std::string path)
{
    texture_     = renderer::TextureCache::instance().loadSync(path);
    texturePath_ = std::move(path);
}

float ParticleEmitter::random()
{
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFFF) / static_cast<float>(0x1000000);
}

float ParticleEmitter::randomRange(float a, float b)
{
    return a + (b - a) * random();
}

void ParticleEmitter::spawn()
{
    if (static_cast<int>(particles_.size()) >= settings_.maxParticles)
        return;
    Particle p;
    p.position = settings_.localSpace ? math::Vec2::zero() : worldMatrix().transformPoint({0.f, 0.f});
    const float degrees = settings_.angle + randomRange(-settings_.spread, settings_.spread) * 0.5f;
    const float speed   = randomRange(settings_.speedMin, settings_.speedMax);
    math::Vec2 direction{std::cos(degrees * kDegToRad), std::sin(degrees * kDegToRad)};
    if (!settings_.localSpace)
    {
        const math::Mat3& m = worldMatrix();
        direction           = {m.a * direction.x + m.b * direction.y, m.c * direction.x + m.d * direction.y};
        const float length  = direction.length();
        if (length > 0.f)
            direction = direction * (1.f / length);
    }
    p.velocity = direction * speed;
    p.life     = std::max(0.01f, randomRange(settings_.lifeMin, settings_.lifeMax));
    p.rotation = 0.f;
    p.spin     = randomRange(settings_.spinMin, settings_.spinMax);
    particles_.push_back(p);
}

void ParticleEmitter::burst(int count)
{
    for (int i = 0; i < count; ++i)
        spawn();
}

void ParticleEmitter::reset()
{
    particles_.clear();
    carry_     = 0.f;
    burstDone_ = false;
}

void ParticleEmitter::update(float dt)
{
    if (dt <= 0.f)
        return;

    for (Particle& p : particles_)
    {
        p.age += dt;
        p.velocity += settings_.gravity * dt;
        p.position += p.velocity * dt;
        p.rotation += p.spin * dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.age >= p.life; }),
                     particles_.end());

    if (!emitting_)
        return;

    if (settings_.oneShot)
    {
        if (!burstDone_)
        {
            burst(settings_.burstCount > 0 ? settings_.burstCount : settings_.maxParticles);
            burstDone_ = true;
        }
        return;
    }

    carry_ += settings_.rate * dt;
    while (carry_ >= 1.f)
    {
        spawn();
        carry_ -= 1.f;
    }
}

void ParticleEmitter::onDraw()
{
    if (particles_.empty())
        return;
    const render::TextureHandle handle = texture_ ? texture_->handle : render::kInvalidHandle;
    const math::Mat3& world            = worldMatrix();
    auto& batch                        = renderer::BatchRenderer::instance();
    const std::array<math::Vec2, 4> uvs = {math::Vec2{0.f, 0.f}, math::Vec2{1.f, 0.f}, math::Vec2{0.f, 1.f},
                                           math::Vec2{1.f, 1.f}};

    for (const Particle& p : particles_)
    {
        const float t    = std::clamp(p.age / p.life, 0.f, 1.f);
        const float size = settings_.sizeStart + (settings_.sizeEnd - settings_.sizeStart) * t;
        const float half = size * 0.5f;
        const float s    = std::sin(p.rotation * kDegToRad);
        const float c    = std::cos(p.rotation * kDegToRad);
        const math::Vec2 offsets[4] = {{-half, -half}, {half, -half}, {-half, half}, {half, half}};
        const math::Vec2 center     = settings_.localSpace ? world.transformPoint(p.position) : p.position;
        std::array<math::Vec2, 4> corners;
        for (int i = 0; i < 4; ++i)
            corners[i] = {center.x + offsets[i].x * c - offsets[i].y * s, center.y + offsets[i].x * s + offsets[i].y * c};
        batch.submitQuad(corners, uvs, mix(settings_.colorStart, settings_.colorEnd, t), handle, pipeline_);
    }
}

}
