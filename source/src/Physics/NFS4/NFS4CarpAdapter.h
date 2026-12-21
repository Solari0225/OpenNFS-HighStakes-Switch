#pragma once

#include "NFS4Simulation.h"
#include "NFS4AIControl.h"
#include "NFS4AIForces.h"
#include "../../Race/NFS4/AIHandlingController.h"
#include <Entities/Car.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace OpenNFS::NFS4 {
    enum class Transmission { Manual, Automatic };

    struct CarpOptions {
        Transmission transmission{Transmission::Manual};
        bool tuningEnabled{true};
        bool directionAssist{}, smoothBrakes{}, smoothSteering{};
        int upgradeLevel{0}; // 0=Stock, 1=Street, 2=Sport, 3=Pro Race
        // 4 项玩家细项调校滑块（0.0 ~ 1.0，0.5 为原厂默认）
        float tuneBrakeBalance{0.5f};
        float tuneGearRatio{0.5f};
        float tuneDownforce{0.5f};
        float tuneSuspension{0.5f};
    };

    struct AICarpParameters {
        AIGearParameters gears{};
        AIAccelerationParameters acceleration{};
        float brakeStrength{};
    };

    // Original CARP descriptors 67..74 map eight sections of fourteen floats to
    // consecutive performance offsets 0x2a4..0x460. These are sampled forces,
    // not polynomial coefficients or separate curves for different AI modes.
    inline AICarpParameters AIParametersFromCarp(LibOpenNFS::Car::PhysicsData const &data,
                                                Transmission transmission = Transmission::Manual) {
        AICarpParameters result;
        constexpr unsigned kSectionSize = 14;
        std::array const sections{&data.aiAcc0AccelerationTable,&data.aiAcc1AccelerationTable,
            &data.aiAcc2AccelerationTable,&data.aiAcc3AccelerationTable,&data.aiAcc4AccelerationTable,
            &data.aiAcc5AccelerationTable,&data.aiAcc6AccelerationTable,&data.aiAcc7AccelerationTable};
        for (unsigned section=0;section<sections.size();++section) {
            auto const &samples=*sections[section];
            if (samples.size()!=kSectionSize ||
                !std::all_of(samples.begin(),samples.end(),[](float value) { return std::isfinite(value); }))
                throw std::invalid_argument("NFS4 AI acceleration sections require fourteen finite samples each");
            std::copy(samples.begin(),samples.end(),result.acceleration.accelerationBySpeed.begin()+section*kSectionSize);
        }
        bool const automatic=transmission==Transmission::Automatic;
        auto const &ratios=automatic ? data.velocityToRpmRatioAutomatic : data.velocityToRpmRatioManual;
        auto &gears=result.gears;
        gears.gearCount=automatic ? data.numberOfGearsAutomatic : data.numberOfGearsManual;
        if (gears.gearCount<3 || gears.gearCount>8 || ratios.size()!=gears.rpmPerSpeed.size())
            throw std::invalid_argument("Invalid NFS4 AI transmission table");
        std::copy(ratios.begin(),ratios.end(),gears.rpmPerSpeed.begin());
        gears.idleRPM=static_cast<int>(data.engineMinimumRpm);
        gears.redlineRPM=static_cast<int>(data.engineRedlineInRpm);
        gears.shiftDelay=data.gearShiftDelay;
        // 0x004fcad0 copies maximum speed to the AI field before player tuning.
        result.acceleration.maximumSpeed=data.maximumVelocityOfCar;
        result.acceleration.driveFrontFraction=data.frontDriveRatio;
        result.acceleration.loadTransferScale=data.gTransferFactor;
        result.brakeStrength=data.maximumBrakingDeceleration;
        return result;
    }

    inline AIControllerParameters AIControllerFromCarp(LibOpenNFS::Car::PhysicsData const &data,
                                                      Transmission transmission = Transmission::Manual) {
        auto const carp=AIParametersFromCarp(data,transmission);
        AIControllerParameters result;
        result.gears=carp.gears;
        result.preparation.idleRPM=carp.gears.idleRPM;
        result.forces.driving.acceleration=carp.acceleration;
        result.forces.driving.brakeStrength=carp.brakeStrength;
        result.forces.driving.lateralGripMultiplier=data.lateralAccelerationGripMultiplier;
        result.forces.driving.understeerGradient=data.understeerGradient;
        result.driving.turningCircleRadius=data.turningCircleRadius;
        return result;
    }

    // Stock car setup. Runtime tuning sliders default to one (brake balance to
    // zero); CARP's tuning-factor entries are not themselves slider positions.
    // Field identities come from the original CARP descriptor table, 0x005bd414.
    inline SimulationParameters ParametersFromCarp(LibOpenNFS::Car::PhysicsData const &data,
                                                   CarpOptions const &options = {}) {
        SimulationParameters result;
        auto copy = [](auto const &source, auto &destination) {
            if (source.size() != destination.size()) throw std::invalid_argument("Incomplete NFS4 CARP array");
            std::copy(source.begin(), source.end(), destination.begin());
        };
        if (!std::isfinite(data.lateralAccelerationGripMultiplier) || data.lateralAccelerationGripMultiplier <= 0 ||
            !std::isfinite(data.understeerGradient) || data.understeerGradient <= 0)
            throw std::invalid_argument("Invalid NFS4 lateral grip or understeer gradient");

        int const upg = std::clamp(options.upgradeLevel, 0, 3);
        float const gearBias = std::clamp(options.tuneGearRatio, 0.f, 1.f) - 0.5f;   // -0.5=密齿加速, +0.5=疏齿极速
        float const dfBias = std::clamp(options.tuneDownforce, 0.f, 1.f) - 0.5f;     // -0.5=低阻极速, +0.5=高下压抓地
        float const suspBias = std::clamp(options.tuneSuspension, 0.f, 1.f) - 0.5f;  // -0.5=软悬舒适, +0.5=硬悬灵敏
        float const brakeBias = std::clamp(options.tuneBrakeBalance, 0.f, 1.f) - 0.5f;

        float const massScale = 1.0f - 0.033f * static_cast<float>(upg);
        float const speedScale = (1.0f + 0.053f * static_cast<float>(upg)) * (1.0f + gearBias * 0.16f) * (1.0f - dfBias * 0.07f);
        float const torqueScale = (1.0f + 0.080f * static_cast<float>(upg)) * (1.0f - gearBias * 0.18f);
        float const gripScale = (1.0f + 0.060f * static_cast<float>(upg)) * (1.0f + dfBias * 0.14f) * (1.0f + suspBias * 0.08f);
        float const brakeScale = 1.0f + 0.060f * static_cast<float>(upg);
        float const downforceScale = (1.0f + 0.080f * static_cast<float>(upg)) * (1.0f + dfBias * 0.70f);
        float const effectiveMass = data.mass * massScale;

        bool const automatic = options.transmission == Transmission::Automatic;
        auto &p = result.handling.vehicle;
        auto &gears = p.input.gears;
        gears.gearCount = automatic ? data.numberOfGearsAutomatic : data.numberOfGearsManual;
        gears.redlineRPM = static_cast<int>(data.engineRedlineInRpm);
        gears.shiftDelay = std::max(0.f, data.gearShiftDelay * (1.0f - 0.12f * static_cast<float>(upg)));
        gears.maximumSpeed = data.maximumVelocityOfCar * speedScale;
        copy(automatic ? data.velocityToRpmRatioAutomatic : data.velocityToRpmRatioManual, gears.rpmPerSpeed);
        float const rpmRatioScale = 1.0f / std::max(0.75f, speedScale);
        for (float &r : gears.rpmPerSpeed) r *= rpmRatioScale;
        std::array<float,8> efficiency;
        copy(automatic ? data.gearEfficiencyAutomatic : data.gearEfficiencyManual, efficiency);
        copy(data.torqueCurve, p.powertrain.torque);
        auto const calibration = CalibratePowertrain(gears.gearCount, gears.redlineRPM, effectiveMass,
            gears.maximumSpeed, gears.rpmPerSpeed, efficiency, p.powertrain.torque, options.tuningEnabled, 1);
        gears.speedPerRPM = calibration.speedPerRPM;
        p.powertrain.gears = gears;
        p.powertrain.torqueMultiplier = calibration.torqueMultiplier;
        for (float &tm : p.powertrain.torqueMultiplier) tm *= torqueScale;
        p.powertrain.dragCoefficient = calibration.dragCoefficient;
        copy(data.shiftBlipInRpm, p.powertrain.shiftRPM);
        copy(data.brakeBlipInRpm, p.powertrain.brakingShiftRPM);
        p.powertrain.idleRPM = static_cast<int>(data.engineMinimumRpm);
        p.powertrain.spoilerFunctionType = data.spoilerFunctionType;
        p.powertrain.automatic = automatic;
        p.powertrain.tuningEnabled = options.tuningEnabled;
        p.powertrain.engineBraking = data.gasOffFactor;
        p.powertrain.damageAllowed = true;

        p.input.direction.automatic = automatic;
        p.input.direction.enabled = options.directionAssist;
        p.input.direction.idleRPM = p.powertrain.idleRPM;
        p.input.tuningEnabled = options.tuningEnabled;
        p.input.smoothBrakes = options.smoothBrakes;
        p.input.smoothSteering = options.smoothSteering;
        copy(data.brakeIncreasingCurve, p.input.brakeRise);
        copy(data.brakeDecreasingCurve, p.input.brakeRelease);
        p.input.steeringRise = data.turnInRamp;
        p.input.steeringReturn = data.turnOutRamp;

        p.tires.tuningEnabled = options.tuningEnabled;
        p.tires.redlineRPM = gears.redlineRPM;
        p.tires.maximumSlip = MaximumTireSlip(1, options.tuningEnabled);
        p.tires.lateralGripMultiplier = data.lateralAccelerationGripMultiplier * gripScale;
        p.tires.understeerGradient = data.understeerGradient * (1.0f - suspBias * 0.22f);
        p.tires.minimumSteeringAcceleration = data.minimumSteeringAcceleration;
        p.tires.antiLockBrakes = data.usesAntilockBrakeSystem;
        for (int weather = 0; weather < 3; ++weather)
            result.weatherGripLoss[weather] = TireGripLoss(1, weather, options.tuningEnabled);

        p.bodyMass = effectiveMass;
        p.turningCircleRadius = data.turningCircleRadius;
        p.driveFrontFraction = data.frontDriveRatio;
        p.brakeStrength = data.maximumBrakingDeceleration * brakeScale;
        p.brakeFrontFraction = std::clamp(data.frontBiasBrakeRatio + brakeBias * 0.36f, .3f, .75f);
        p.gripFrontFraction = data.frontGripBias;
        p.grip.downforce = data.aerodynamicDownforceMultiplier * downforceScale;
        p.grip.adaptiveDownforce = data.spoilerFunctionType == 1;
        p.brakingDrag = data.aerodynamicDownforceMultiplier * downforceScale;
        p.loadTransferScale = data.gTransferFactor * (1.0f - suspBias * 0.36f);
        result.handling.friction = .98f;

        auto &road = result.road;
        road.playerVehicle = true;
        road.aerodynamics.vehicle = true;
        road.aerodynamics.downforce = data.aerodynamicDownforceMultiplier;
        road.landing.vehicle = road.landing.hasPerformance = road.landing.supportAssist = true;
        road.landing.applySuspensionTuning = options.tuningEnabled;
        road.landing.suspensionStiffness = data.originalSuspensionStiffness;
        return result;
    }
}
