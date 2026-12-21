#include "PlayerAgent.h"

#include "../../Physics/Car.h"

namespace OpenNFS {
    PlayerAgent::PlayerAgent(InputManager const &inputManager, std::shared_ptr<Car> const &car, std::shared_ptr<Track> const &raceTrack)
        : CarAgent(PLAYER, car, raceTrack), m_inputManager(inputManager) {
        name = "DumbPanda";
        car->physicsModel = Config::get().race.physicsModel;
    }

    void PlayerAgent::Simulate(float) {
        // Update data required for efficient track physics update
        this->_UpdateRoadLocation();

        if (m_finished) {
            VehicleControls controls;
            controls.brake = true;
            controls.gear = Gear::NEUTRAL;
            controls.handbrake = std::abs(vehicle->GetSpeedKmHour()) < 1.f;
            vehicle->ApplyControls(controls);
            return;
        }

        VehicleControls controls;
        controls.accelerate = m_inputManager.accelerate;
        controls.reverse = m_inputManager.reverse;
        controls.brake = m_inputManager.brakes;
        bool const mirrored = Config::get().race.mirroredTrack;
        controls.left = mirrored ? m_inputManager.right : m_inputManager.left;
        controls.right = mirrored ? m_inputManager.left : m_inputManager.right;
        if (m_inputManager.steeringInput) {
            controls.steeringInput = mirrored ? -(*m_inputManager.steeringInput) : *m_inputManager.steeringInput;
        }
        controls.handbrake = m_inputManager.handbrakes;
        controls.shiftUp = m_inputManager.shiftUp;
        controls.shiftDown = m_inputManager.shiftDown;
        vehicle->ApplyControls(controls);

        if (m_inputManager.reset) {
            ResetToVroad(m_nearestVroadID, 0.f);
        }

        if (m_inputManager.lights) {
            vehicle->ToggleHeadlights();
        }
    }
    void PlayerAgent::FinishRace() {
        m_finished = true;
        vehicle->DisableAutomaticReverse();
        VehicleControls controls;
        controls.brake = true;
        controls.gear = Gear::NEUTRAL;
        vehicle->ApplyControls(controls);
    }
} // namespace OpenNFS
