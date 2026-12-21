#pragma once

#include "NFS4RoadResponse.h"
#include <algorithm>
#include <array>

namespace OpenNFS::NFS4 {
    struct VehicleDamage {
        // Front left, front right, rear right, rear left, as in the car record.
        std::array<float,4> suspension{}, wheels{};
        float aerodynamics{}, engine{};
        // 6 区车身外壳视觉形变权重：0=前左, 1=前右, 2=中左, 3=中右, 4=后左, 5=后右
        std::array<float,6> bodyZones{};
        bool frontLeftLampBroken{}, frontRightLampBroken{};
        bool rearLeftLampBroken{}, rearRightLampBroken{};

        [[nodiscard]] float OverallDamage() const {
            float suspAvg = 0.f, wheelAvg = 0.f, zoneAvg = 0.f, zoneMax = 0.f;
            for (float v : suspension) suspAvg += v;
            for (float v : wheels) wheelAvg += v;
            for (float v : bodyZones) { zoneAvg += v; zoneMax = std::max(zoneMax, v); }
            suspAvg *= 0.25f;
            wheelAvg *= 0.25f;
            zoneAvg /= 6.f;
            return std::clamp(engine * 0.28f + aerodynamics * 0.14f + suspAvg * 0.14f +
                              wheelAvg * 0.14f + zoneAvg * 0.20f + zoneMax * 0.10f, 0.f, 1.f);
        }

        void ApplyZoneImpact(int zone, float amount) {
            if (zone < 0 || zone >= 6 || amount <= 0.f) return;
            bodyZones[zone] = std::clamp(bodyZones[zone] + amount, 0.f, 1.f);
            // 轻度波及相邻区，使变形过渡自然连贯
            int const pairZone = zone ^ 1;
            bodyZones[pairZone] = std::clamp(bodyZones[pairZone] + amount * 0.22f, 0.f, 1.f);
            if (zone < 2) {
                bodyZones[zone + 2] = std::clamp(bodyZones[zone + 2] + amount * 0.30f, 0.f, 1.f);
            } else if (zone >= 4) {
                bodyZones[zone - 2] = std::clamp(bodyZones[zone - 2] + amount * 0.30f, 0.f, 1.f);
            } else {
                bodyZones[zone - 2] = std::clamp(bodyZones[zone - 2] + amount * 0.22f, 0.f, 1.f);
                bodyZones[zone + 2] = std::clamp(bodyZones[zone + 2] + amount * 0.22f, 0.f, 1.f);
            }
            if (bodyZones[0] >= 0.55f) frontLeftLampBroken = true;
            if (bodyZones[1] >= 0.55f) frontRightLampBroken = true;
            if (bodyZones[4] >= 0.60f) rearLeftLampBroken = true;
            if (bodyZones[5] >= 0.60f) rearRightLampBroken = true;
        }

        void SetUniformDamage(float level) {
            float const clamped = std::clamp(level, 0.f, 1.f);
            suspension.fill(clamped * 0.7f);
            wheels.fill(clamped * 0.6f);
            aerodynamics = clamped * 0.8f;
            engine = clamped * 0.85f;
            bodyZones.fill(clamped);
            frontLeftLampBroken = clamped >= 0.55f;
            frontRightLampBroken = clamped >= 0.70f;
            rearLeftLampBroken = clamped >= 0.65f;
            rearRightLampBroken = clamped >= 0.80f;
        }

        void RepairAll() {
            suspension.fill(0.f);
            wheels.fill(0.f);
            aerodynamics = 0.f;
            engine = 0.f;
            bodyZones.fill(0.f);
            frontLeftLampBroken = frontRightLampBroken = false;
            rearLeftLampBroken = rearRightLampBroken = false;
        }
    };

    struct DamageConditions {
        int collisionCooldown{}, damageMode{};
        bool scriptedAI{}, rearEngine{};
        int scriptState{};
    };

    // 0x00449b30. Consumes the pending physical impact before effects clear it.
    void ApplyCollisionDamage(VehicleDamage &damage, RoadBodyState const &body,
                              RoadCollisionEvent const &event, DamageConditions const &conditions);
}
