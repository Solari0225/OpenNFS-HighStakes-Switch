#include "VehicleParticles.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace OpenNFS {
    namespace {
        constexpr float TickSeconds = 1.f / 64.f;
        constexpr float FullTurn = 2.f * std::numbers::pi_v<float>;
        glm::vec4 Colour(std::uint32_t argb) {
            return {float((argb >> 16) & 255), float((argb >> 8) & 255), float(argb & 255), float(argb >> 24)};
        }
    }
    float VehicleParticles::Random() {
        m_random = m_random * 1664525u + 1013904223u;
        return float(m_random >> 8) / 16777216.f;
    }
    unsigned VehicleParticles::ActiveCount() const {
        return static_cast<unsigned>(std::count_if(m_particles.begin(), m_particles.end(), [](auto const &p) { return p.remaining != 0; }));
    }
    void VehicleParticles::Advance(std::uint64_t tick) {
        for (auto &p : m_particles) {
            if (!p.remaining) continue;
            auto const &definition = m_assets.definitions[p.type];
            if (tick & 1) {
                float const age = float(p.lifetime - p.remaining) / p.lifetime;
                if (definition.oscillate) {
                    if (p.turns > .25f) p.spin = -std::abs(p.spin);
                    else if (p.turns < -.25f) p.spin = std::abs(p.spin);
                }
                p.turns += p.spin;
                p.spin *= definition.damping;
                p.size = std::max(0.f, p.initialSize + p.growth * age);
#ifdef __SWITCH__
                // 限制单颗烟雾/雪雾最大半径，防止贴近镜头时膨胀遮屏造成几十层全屏透明混合掉帧
                p.size = std::min(p.size, 0.72f);
#endif
                if (tick & 2) {
                    p.velocity.x += std::sin(p.turbulencePhase * FullTurn) * p.turbulenceSpeed;
                    p.velocity.z += std::cos(p.turbulencePhase * FullTurn) * p.turbulenceSpeed;
                    p.turbulenceGrowth *= definition.damping;
                    p.turbulenceTurns *= definition.damping;
                    p.turbulenceSpeed += p.turbulenceGrowth;
                    p.turbulencePhase += p.turbulenceTurns;
                    if (definition.colourFade)
                        p.colour = glm::max(glm::vec4(0), Colour(definition.colour) - glm::round(Colour(definition.colourFade) * age)) / 255.f;
                }
                p.velocity.y += definition.gravity;
                p.velocity *= definition.damping;
                --p.remaining;
                if (p.colour.a <= 0) p.remaining = 0;
            }
            p.position += p.velocity * TickSeconds;
        }
    }
    void VehicleParticles::Spawn(std::uint64_t tick, unsigned type, WheelParticleInput const &wheel) {
        if (!type || type >= m_assets.definitions.size()) return;
        auto const &d = m_assets.definitions[type];
        if (!d.count || !d.lifetime) return;
#ifdef __SWITCH__
        unsigned const effInterval = std::max(1u, d.interval) * 2u + 1u;
        if ((tick / 2) % (effInterval + 1)) return;
        unsigned const emitCount = std::min(d.count, 1u);
#else
        if ((tick / 2) % (d.interval + 1)) return;
        unsigned const emitCount = d.count;
#endif
        float strength = d.speedScale > 0 ? wheel.speed / d.speedScale : 1.f;
        if (d.wheelspinBoost && wheel.wheelspin && wheel.wheel >= 2 && d.speedScale > 0) strength += .5f;
        strength = std::min(strength, 1.f);
        if (m_assets.halveFrontEmission && wheel.wheel < 2) strength *= .5f;
        float const side = wheel.wheel == 0 || wheel.wheel == 3 ? -1.f : 1.f;
        glm::vec3 const right = wheel.right * side;
        glm::vec3 const direction = glm::dot(wheel.velocity, wheel.velocity) > .000001f ? glm::normalize(wheel.velocity) : glm::vec3(0);
        for (unsigned emitted = 0; emitted < emitCount; ++emitted) {
            auto slot = std::find_if(m_particles.begin(), m_particles.end(), [](auto const &p) { return !p.remaining; });
            if (slot == m_particles.end())
                slot = std::min_element(m_particles.begin(), m_particles.end(), [](auto const &a, auto const &b) { return a.remaining < b.remaining; });
            auto variation = [&](float value) { return value * (1.f + (Random() - .5f) * d.velocityVariation); };
            VehicleParticle p;
            p.type = type; p.remaining = p.lifetime = d.lifetime;
            p.position = wheel.position;
            p.velocity = glm::vec3(0, variation(d.lift) * strength, 0);
            p.velocity += right * variation(d.sideSpeed) * strength + direction * variation(d.outwardSpeed) * strength;
            p.velocity += wheel.velocity * (.5f * d.velocityInheritance);
#ifdef __SWITCH__
            p.size = p.initialSize = std::min(0.42f, d.size * 0.78f * (1.f + Random() * d.sizeVariation));
            p.growth = std::min(0.40f, d.growth * 0.65f * strength);
            p.remaining = p.lifetime = std::max(8u, (d.lifetime * 3u) / 4u);
#else
            p.size = p.initialSize = d.size * (1.f + Random() * d.sizeVariation);
            p.growth = d.growth * strength;
#endif
            p.turns = Random(); p.spin = d.spin * strength * side;
            p.turbulencePhase = Random(); p.turbulenceTurns = d.turbulenceTurns;
            p.turbulenceSpeed = d.turbulenceSpeed; p.turbulenceGrowth = d.turbulenceGrowth;
            auto colour = Colour(d.colour), range = Colour(d.colourVariation);
            for (unsigned channel = 0; channel < 4; ++channel) colour[channel] -= std::round(Random() * range[channel]);
            p.colour = glm::max(colour, glm::vec4(0)) / 255.f;
            if (glm::dot(p.velocity, p.velocity) > 0) *slot = p;
        }
    }
    void VehicleParticles::Emit(std::uint64_t tick, WheelParticleInput const &wheel) {
        if ((tick & 1) || !wheel.touching || wheel.weather >= m_assets.surfaces.size()) return;
        auto const &rule = m_assets.surfaces[wheel.weather][wheel.surface & 15];
        float const slip = wheel.slip * m_assets.slipScale;
        if (wheel.wheel >= 2 && rule.rubber && slip > m_assets.smokeThreshold) Spawn(tick, m_assets.rubberParticle, wheel);
        if (rule.particle && (slip > rule.slipThreshold ||
            (rule.minimumSpeed != 0 && rule.speedRange != 0 && wheel.speed > rule.minimumSpeed)))
            Spawn(tick, rule.particle, wheel);
    }

    void VehicleParticles::EmitEngineSmoke(std::uint64_t tick, glm::vec3 const &position, glm::vec3 const &velocity, float severity) {
        if (severity < 0.28f || m_assets.rubberParticle == 0 || m_assets.rubberParticle >= m_assets.definitions.size()) return;
#ifdef __SWITCH__
        unsigned const interval = severity > 0.70f ? 6u : (severity > 0.50f ? 10u : 15u);
#else
        unsigned const interval = severity > 0.70f ? 2u : (severity > 0.50f ? 4u : 7u);
#endif
        if ((tick % interval) != 0) return;

        auto slot = std::find_if(m_particles.begin(), m_particles.end(), [](auto const &p) { return !p.remaining; });
        if (slot == m_particles.end())
            slot = std::min_element(m_particles.begin(), m_particles.end(), [](auto const &a, auto const &b) { return a.remaining < b.remaining; });

        VehicleParticle p{};
        p.type = m_assets.rubberParticle;
#ifdef __SWITCH__
        p.lifetime = p.remaining = static_cast<unsigned>(18 + severity * 16);
        p.initialSize = p.size = 0.18f + severity * 0.14f;
        p.growth = 0.34f + severity * 0.22f;
#else
        p.lifetime = p.remaining = static_cast<unsigned>(24 + severity * 26);
        p.initialSize = p.size = 0.28f + severity * 0.25f;
        p.growth = 0.85f + severity * 0.65f;
#endif
        p.position = position + glm::vec3((Random() - 0.5f) * 0.45f, 0.12f, (Random() - 0.5f) * 0.45f);
        p.velocity = velocity * 0.35f + glm::vec3((Random() - 0.5f) * 0.8f, 1.8f + severity * 1.6f, (Random() - 0.5f) * 0.8f);
        p.turns = Random();
        p.spin = (Random() - 0.5f) * 0.06f;
        // 轻伤冒灰白烟，重伤冒浓黑烟
        float const shade = std::clamp(0.72f - severity * 0.58f, 0.10f, 0.72f);
        float const alpha = std::clamp(0.45f + severity * 0.42f, 0.35f, 0.88f);
        p.colour = glm::vec4(shade, shade, shade, alpha);
        *slot = p;
    }
}
