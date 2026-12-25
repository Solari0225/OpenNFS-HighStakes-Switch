#include "RaceSession.h"
#include "../Physics/NFS3/NFS3Simulation.h"
#include <Shared/HRZ/TrackSky.h>
#include <Shared/ParticleAssets.h>
#include <limits>

namespace OpenNFS {
    RaceSession::RaceSession(std::shared_ptr<GLFWwindow> const &window, std::shared_ptr<Logger> const &onfsLogger,
                             std::vector<NfsAssetList> const &installedNFS, std::shared_ptr<Track> const &currentTrack,
                             std::shared_ptr<Car> const &currentCar, AssetData &assetData)
        : m_loadedAssets(assetData), m_inputManager(window), m_track(currentTrack),
          m_playerAgent(std::make_shared<PlayerAgent>(m_inputManager, currentCar, currentTrack)),
          m_cameras(m_inputManager, *m_track), m_physicsManager(m_track),
          m_renderer(window, onfsLogger, installedNFS, m_track, m_physicsManager.debugDrawer),
          m_racerManager(m_playerAgent, m_physicsManager, m_track),
          m_pursuitManager(m_track, m_racerManager.racers, m_racerManager.PoliceIndices(),
                           (Config::get().race.beTheCop || (Config::get().race.hotPursuit && !m_racerManager.PoliceIndices().empty())),
                           Config::get().race.beTheCop),
          m_trafficManager(m_track, Config::get().race.trafficEnabled && !Config::get().race.isHighStakes,
                           m_track->Assets().conditions.night),
          m_replayCamera(CameraMode::FREE_LOOK, m_inputManager) {
        if (m_pursuitManager.Active() && m_racerManager.HasNFS4Race()) {
            m_racerManager.SetHighStakesDecisionPolicy(m_pursuitManager.BuildDecisionPolicy());
        }
        // 应用阶段 2 生涯带伤出赛或车损演示初始损伤（仅在车损开启时生效）
        if (Config::get().race.damageEnabled && Config::get().race.playerInitialDamage > 0.01f) {
            m_playerAgent->vehicle->ApplyExternalDamage(Config::get().race.playerInitialDamage);
        }
        m_orbitalManager.Configure(m_track->Assets().sky.get(), m_track->Assets().conditions.night, m_track->Assets().conditions.weather);
        m_originalStart = m_track->Assets().nfsVersion == NFSVersion::NFS_3 || m_track->Assets().nfsVersion == NFSVersion::NFS_4;
        if (m_originalStart) m_physicsManager.SetRaceStartTick(NFS3::kRaceStartTick);
        if (m_originalStart) {
            try {
                auto const &assets = m_track->Assets();
                m_particles = VehicleParticles(LibOpenNFS::Shared::LoadVehicleParticles(
                    std::filesystem::path(assets.basePath).parent_path().parent_path(), assets.nfsVersion, assets.conditions.night));
            } catch (std::exception const &error) { LOG(WARNING) << "Vehicle particles unavailable: " << error.what(); }
        }
        if (m_track->Assets().conditions.night)
            for (auto const &racer : m_racerManager.racers) racer->vehicle->vehicleState.headlightsActive = true;
        m_audio = std::make_unique<RaceAudio>(m_track, m_playerAgent, m_racerManager, m_physicsManager);
        m_physicsManager.SetNFS4PostTick([this](NFS4::SimulationContext const &context) {
            auto const &camera = _GetActiveCamera();
            m_audio->UpdateEngineAudio(context, camera, m_cameras.Mode(), m_renderer.GetCameraTargetVehicleID());
            if (auto const *scene = m_physicsManager.GetNFS4RoadScene()) {
                m_skidMarkSystem.UpdateNFS4(context.tick, *scene, *m_track, m_racerManager.racers);
                m_particles.UpdateNFS4(context.tick, *scene, m_racerManager.racers);
            }
        });
        m_physicsManager.SetNFS3PostTick([this] {
            m_skidMarkSystem.UpdateNFS3(*m_track, m_racerManager.racers);
            m_particles.UpdateNFS3(m_racerManager.racers);
            m_audio->UpdatePlayerEngineAudio();
        });

    }

    RaceSession::~RaceSession() {
        m_physicsManager.SetNFS4PostTick({});
        m_physicsManager.SetNFS3PostTick({});
    }

    void RaceSession::_UpdateRaceField(float deltaTime) {
        auto const &road = m_track->Assets().virtualRoad;
        if (road.size() < 2)
            return;
        if (!m_fieldTiming) {
            m_roadDistances.push_back(0.);
            for (std::size_t i = 0; i < road.size(); ++i)
                m_roadDistances.push_back(m_roadDistances.back() + glm::distance(road[i].position, road[(i + 1) % road.size()].position));
            m_fieldTiming = std::make_unique<RaceFieldTiming>(m_roadDistances.back());
            int const laps = Config::get().race.isCareerRace
                ? std::clamp(Config::get().race.careerLaps, 1, 8)
                : std::clamp(Config::get().race.quickRaceLaps, 1, 8);
            m_circuitTiming = std::make_unique<CircuitTiming>(m_roadDistances.back(), laps);
        }
        m_fieldSeconds += std::max(0.f, deltaTime);
        std::vector<double> distances;
        std::vector<std::string> names;
        std::vector<std::array<float, 3>> colours;
        for (auto const &racer : m_racerManager.racers) {
            auto const position = racer->vehicle->carBodyModel.position;
            float closest = std::numeric_limits<float>::max();
            double distance = 0.;
            // Use the controller's road neighbourhood so an overlapping section
            // (e.g. Aquatica) cannot move timing onto a different part of the lap.
            for (int neighbour = -4; neighbour <= 4; ++neighbour) {
                int row = (int(racer->RoadRow()) + neighbour) % int(road.size());
                if (row < 0) row += int(road.size());
                auto const i = std::size_t(row);
                auto const edge = road[(i + 1) % road.size()].position - road[i].position;
                float const lengthSquared = glm::dot(edge, edge);
                if (lengthSquared < .001f)
                    continue;
                float const fraction = std::clamp(glm::dot(position - road[i].position, edge) / lengthSquared, 0.f, 1.f);
                auto const offset = position - (road[i].position + edge * fraction);
                float const squared = glm::dot(offset, offset);
                if (squared < closest) {
                    closest = squared;
                    distance = m_roadDistances[i] + fraction * (m_roadDistances[i + 1] - m_roadDistances[i]);
                }
            }
            if (Config::get().race.reverseTrack) {
                distance = std::max(0., m_roadDistances.back() - distance);
            }
            distances.push_back(distance);
            names.push_back(racer == m_playerAgent ? "PLAYER" : racer->name);
            auto const colour = racer->vehicle->vehicleState.colour;
            colours.push_back({colour.r, colour.g, colour.b});
        }
        m_fieldTiming->Update(m_fieldSeconds, distances, names, colours);
        m_circuitTiming->Update(m_fieldSeconds, distances);
        m_results.racers.clear();
        for (unsigned index = 0; index < m_racerManager.racers.size(); ++index) {
            auto const original = m_racerManager.Standing(index);
            m_results.racers.push_back({names[index], index == 0,
                original ? *original : m_circuitTiming->Standing(index),
                original ? m_racerManager.LapTicks(index) : m_circuitTiming->LapTicks(index)});
        }
        // 同步追逐、扮演警察、车损与生涯结算快照
        m_results.hotPursuit = m_pursuitManager.Active();
        m_results.beTheCop = m_pursuitManager.IsBeTheCop();
        m_results.arrestsCount = m_pursuitManager.State().arrestsCount;
        m_results.totalSpeeders = m_pursuitManager.State().totalSpeeders;
        m_results.patrolVictory = m_pursuitManager.State().patrolVictory;
        m_results.busted = m_pursuitManager.State().busted;
        m_results.ticketsIssued = m_pursuitManager.State().ticketsIssued;
        m_results.totalFines = m_pursuitManager.State().totalFines;
        m_results.maxHeatLevel = m_pursuitManager.State().maxHeatLevel;
        m_results.pursuitDurationSeconds = m_pursuitManager.State().pursuitDuration;
        m_results.spikeHit = m_pursuitManager.State().spikeHit;
        m_results.playerDamagePercent = m_playerAgent->vehicle->OverallDamage();
        m_results.isCareerRace = Config::get().race.isCareerRace;
        m_results.isHighStakes = Config::get().race.isHighStakes;
        m_results.careerEventId = Config::get().race.careerEventId;
        m_results.playerCarId = m_playerAgent->vehicle->assetData.id;
        m_results.stakeOpponentCarId = Config::get().race.careerOpponentCar;

        if (!m_finishing && (m_pursuitManager.ShouldEndRaceAsBusted() || m_pursuitManager.ShouldEndPatrol())) {
            m_finishing = true;
            m_finished = true;
            m_playerAgent->FinishRace();
            LOG(INFO) << "Pursuit/Patrol session ended";
        }
        if (!m_finishing && !m_results.racers.empty()) {
            auto const &st = m_results.racers.front().standing;
            if (!m_finalLapAnnounced && st.lapCount >= 2 && st.lap == st.lapCount && m_prevPlayerLap < st.lapCount) {
                m_finalLapAnnounced = true;
                if (m_audio) m_audio->PlayFinalLap();
            }
            m_prevPlayerLap = st.lap;
        }
        if (!m_finishing && !m_results.racers.empty() && m_results.racers.front().standing.finished) {
            m_finishing = true;
            m_playerAgent->FinishRace();
            m_cameras.BeginFinish();
            LOG(INFO) << "Player finished; playing track finish camera";
        }
    }

    void RaceSession::SetPaused(bool paused) {
        m_paused = paused;
        m_inputManager.SetDrivingCapture(!paused);
        m_audio->SetPaused(paused);
        if (paused) m_pauseMenu.Reset();
    }

    void RaceSession::Update(float deltaTime) {
        m_inputManager.Scan(!m_paused);

        // 赛后/赛中多机位广播级回放模式
        if (m_replay.Active()) {
            bool const pauseNow = m_inputManager.accelerate;
            bool const speedLNow = m_inputManager.shiftDown;
            bool const speedRNow = m_inputManager.shiftUp;
            bool const restartNow = m_inputManager.handbrakes;
            bool const exitNow = m_inputManager.brakes || m_inputManager.escape;

            if (pauseNow && !m_replayPauseHeld) m_replay.TogglePause();
            if (speedLNow && !m_replaySpeedLHeld) m_replay.StepSpeed(-1);
            if (speedRNow && !m_replaySpeedRHeld) m_replay.StepSpeed(+1);
            if (m_inputManager.cycleCamera) m_replay.CycleCamera();
            if (restartNow && !m_replayRestartHeld) m_replay.Restart();
            if (exitNow && !m_replayExitHeld) {
                m_replay.ExitReplay();
                m_physicsManager.RestoreSimulationMeshes();
                m_escapeHeld = true;
            }
            m_replayPauseHeld = pauseNow;
            m_replaySpeedLHeld = speedLNow;
            m_replaySpeedRHeld = speedRNow;
            m_replayRestartHeld = restartNow;
            m_replayExitHeld = exitNow;

            if (m_replay.Active()) {
                m_audio->UpdateMusic();
                if (m_pursuitManager.Active()) m_audio->UpdateSiren(0.f, 1.f, 0.f);
                m_replay.UpdatePlayback(deltaTime, m_racerManager.racers, m_track, m_replayCamera);
                m_orbitalManager.Update(m_replayCamera);
                m_extraRenderCars.clear();
                for (auto const &c : m_trafficManager.RenderCars()) m_extraRenderCars.push_back(c);
                for (auto const &c : m_pursuitManager.ExtraRenderCars()) m_extraRenderCars.push_back(c);
                m_renderer.Render(m_totalTime, deltaTime, m_replayCamera, m_cameras.Spline(),
                                  m_orbitalManager.GetActiveGlobalLight(), m_userParams, m_loadedAssets,
                                  m_racerManager.racers, m_targetedEntity, &m_skidMarkSystem,
                                  std::nullopt, nullptr, std::nullopt, {}, &m_particles, nullptr,
                                  m_extraRenderCars, /*hideHud=*/true);
                m_replay.DrawHud();
                return;
            }
        }

        if (m_inputManager.escape && !m_escapeHeld) {
            if (!m_paused) SetPaused(true);
            else if (m_pauseMenu.Back()) SetPaused(false);
        }
        m_escapeHeld = m_inputManager.escape;
        // A paused frame still renders and processes UI, but contributes no time
        // to physics, AI, race rules, CAN, weather or track animation.
        if (m_paused) deltaTime = 0.f;
        if (!m_paused && !m_finishing && m_inputManager.cycleCamera) {
            m_cameras.Driving().CycleView();
            m_userParams.attachCamToCar = true;
            m_userParams.attachCamToHermite = false;
        }
        if (m_inputManager.cycleMap)
            m_renderer.CycleMap();
        if (m_inputManager.mapZoom)
            m_renderer.ZoomMap(m_inputManager.mapZoom);
        float simulationTime = deltaTime;
        float raceTime = deltaTime;
        if (m_originalStart) {
            bool const waiting = m_startSequence.Waiting();
            simulationTime = m_startSequence.Advance(deltaTime, [this](NFS3::StartSignalEvent const &event) {
                m_audio->PlayCountdown(event.soundIndex);
            });
            raceTime = simulationTime;
            if (waiting && !m_startSequence.Waiting()) {
                m_userParams.attachCamToHermite = false;
                m_userParams.attachCamToCar = true;
            }
            // Original solvers advance their pre-start handling and engine revs.
            // Bullet begins integrating at GO.
            if (m_playerAgent->vehicle->GetNFS3Simulation() || m_playerAgent->vehicle->GetNFS4Simulation())
                simulationTime = deltaTime;
        }
        m_audio->UpdateMusic();

        // Controllers and tyre trails see completed simulation poses. Only the
        // renderer and its camera use the interpolated presentation pose.
        m_physicsManager.RestoreSimulationMeshes();
        if (simulationTime > 0.f) {
            m_racerManager.Simulate(m_userParams.simulateCars, simulationTime);
            m_physicsManager.StepSimulation(simulationTime, m_racerManager.GetRacerResidentTrackblocks());
            m_skidMarkSystem.Update(simulationTime, m_racerManager.racers);
        } else
            m_physicsManager.UpdateTrackPresentation(deltaTime);
        if (!m_paused && !m_playerAgent->vehicle->GetNFS3Simulation()) m_audio->UpdatePlayerEngineAudio();
        _UpdateRaceField(raceTime);
        m_physicsManager.InterpolateVehicleMeshes();
        if (!m_paused) {
            m_replay.RecordFrame(deltaTime, m_racerManager.racers);
            if (Config::get().race.autoReplayDemo && !m_replayDemoTriggered && m_totalTime >= 4.5f && m_replay.HasFrames()) {
                m_replayDemoTriggered = true;
                m_replay.BeginReplay();
                m_replayPauseHeld = true;
                m_replayExitHeld = true;
            }
            if (Config::get().race.autoPauseDemo > 0 && !m_replayDemoTriggered && m_totalTime >= 2.2f) {
                m_replayDemoTriggered = true;
                SetPaused(true);
                if (Config::get().race.autoPauseDemo == 2) {
                    m_pauseMenu.Reset(RacePauseMenu::Page::Graphics);
                }
            }
        }

        // Select and update the camera after the car pose for this frame.
        auto &activeCamera{this->_GetActiveCamera()};
        if (!m_paused) m_cameras.Update(deltaTime, m_totalTime, m_playerAgent->vehicle,
            m_racerManager.racers.at(m_renderer.GetCameraTargetVehicleID())->vehicle,
            m_originalStart && m_startSequence.Waiting() ? &m_startSequence.Frame() : nullptr);
        if (m_cameras.FinishComplete()) m_finished = true;

        // Set the active camera dependent upon user input and update Frustum
        activeCamera.UpdateFrustum();
        if (!m_paused) {
            if (m_trafficManager.Active()) {
                m_trafficManager.Update(deltaTime, m_racerManager.racers, [this](float intensity) {
                    if (m_audio) m_audio->PlayCollision(intensity, true, 0.f);
                });
            }
            if (m_pursuitManager.IsBeTheCop()) {
                if (m_inputManager.sirenToggle) m_pursuitManager.TogglePlayerSiren();
                bool const autoTrans = Config::get().race.automaticTransmission;
                if (m_inputManager.callRoadblock || (autoTrans && m_inputManager.shiftDown)) {
                    m_pursuitManager.RequestCopRoadblock(false);
                }
                if (m_inputManager.callChopper || (autoTrans && m_inputManager.shiftUp)) {
                    m_pursuitManager.RequestCopChopper();
                }
            }
            m_audio->UpdateListener(activeCamera, m_ticks);
            // 碰撞金属音效检测：结合玩家车损增量与瞬间速度骤降
            float const curSpeed = std::abs(m_playerAgent->vehicle->GetSpeedKmHour());
            float const curDmg = m_playerAgent->vehicle->OverallDamage();
            float const dmgDelta = curDmg - m_prevPlayerDamage;
            float const speedDrop = m_prevPlayerSpeedKmh - curSpeed;
            if (deltaTime > 0.001f && (dmgDelta > 0.008f || (speedDrop > 24.f && m_prevPlayerSpeedKmh > 35.f))) {
                float const intensity = std::clamp(std::max(dmgDelta * 6.5f, speedDrop / 85.f), 0.15f, 1.0f);
                bool carContact = false;
                auto const pPos = m_playerAgent->vehicle->carBodyModel.position;
                for (std::size_t i = 1; i < m_racerManager.racers.size(); ++i) {
                    if (glm::distance(pPos, m_racerManager.racers[i]->vehicle->carBodyModel.position) < 5.5f) {
                        carContact = true;
                        break;
                    }
                }
                m_audio->PlayCollision(intensity, carContact, 0.f);
            }
            m_prevPlayerSpeedKmh = curSpeed;
            m_prevPlayerDamage = curDmg;

            if (m_pursuitManager.Active()) {
                glm::vec3 const camRight{activeCamera.viewMatrix[0][0], activeCamera.viewMatrix[1][0], activeCamera.viewMatrix[2][0]};
                m_pursuitManager.Update(deltaTime, activeCamera.position, camRight);
                auto const &ps = m_pursuitManager.State();
                m_audio->UpdateSiren(ps.sirenGain, ps.sirenPitch, ps.sirenPan);
                m_audio->UpdatePursuitAudio(ps, deltaTime);
            } else {
                PursuitHudState dummy{};
                m_audio->UpdatePursuitAudio(dummy, deltaTime);
            }
        } else if (m_pursuitManager.Active()) {
            m_audio->UpdateSiren(0.f, 1.f, 0.f);
        }

        m_orbitalManager.Update(activeCamera);

        if (m_inputManager.mouseLeft && m_inputManager.GetWindowStatus() == GAME) {
            std::optional targetedEntity{m_physicsManager.CheckForPicking(m_inputManager.cursorX, m_inputManager.cursorY,
                                                                          activeCamera.viewMatrix, activeCamera.projectionMatrix)};
            // Make the targeted entity 'sticky', else it vanishes after 1 frame
            if (targetedEntity.has_value()) {
                m_targetedEntity = targetedEntity;
            }
        }

        if (m_userParams.physicsDebugView) {
            m_physicsManager.GetDynamicsWorld()->debugDrawWorld();
        }

        std::optional<CameraTrackContact> cameraContact;
        if (m_cameras.Mode()==FOLLOW_CAR) {
            auto const target=m_renderer.GetCameraTargetVehicleID();
            if (target<m_racerManager.racers.size()) {
                auto const *vehicle=m_racerManager.racers[target]->vehicle->GetNFS4Simulation();
                auto const *scene=m_physicsManager.GetNFS4RoadScene();
                if (vehicle && scene) cameraContact=CameraContactFromRoad(*scene,vehicle->state.preparedRoad.contact);
            }
        }
        m_extraRenderCars.clear();
        for (auto const &c : m_trafficManager.RenderCars()) m_extraRenderCars.push_back(c);
        for (auto const &c : m_pursuitManager.ExtraRenderCars()) m_extraRenderCars.push_back(c);

        m_assetChanged = m_renderer.Render(m_totalTime, deltaTime, activeCamera, m_cameras.Spline(), m_orbitalManager.GetActiveGlobalLight(),
                                           m_userParams, m_loadedAssets, m_racerManager.racers, m_targetedEntity, &m_skidMarkSystem,
                                           m_results.racers.empty() ? std::nullopt : std::optional{m_results.racers.front().standing},
                                           m_originalStart ? &m_startSequence.Frame() : nullptr,
                                           cameraContact, m_fieldTiming ? m_fieldTiming->Field() : std::span<RaceFieldEntry const>{}, &m_particles,
                                           m_pursuitManager.Active() ? &m_pursuitManager.State() : nullptr,
                                           m_extraRenderCars, /*hideHud=*/m_paused);

        if (!m_paused) m_audio->UpdateWeather(m_renderer.RainIntensity(), m_renderer.WeatherSounds());

        // Draw the Game UI
        if (!m_paused) m_uiManager.Update(m_inputManager);
        else {
            auto view = m_cameras.Driving().View();
            bool const prevDamageEnabled = Config::get().race.damageEnabled;
            auto const action = m_pauseMenu.Draw(m_userParams, view);
            if (prevDamageEnabled && !Config::get().race.damageEnabled) {
                // 玩家在赛中关闭车损开关：立即修复全场车辆损伤与外壳形变
                for (auto const &racer : m_racerManager.racers) {
                    if (auto *sim = racer->vehicle->GetNFS4Simulation()) {
                        sim->state.damage.RepairAll();
                        sim->state.handling.powertrain.engineDamage = 0.f;
                    }
                    racer->vehicle->SyncDamageDeformation();
                }
            }
            if (view != m_cameras.Driving().View()) m_cameras.Driving().SetView(view);
            m_audio->ApplyVolumes();
            if (action == RacePauseMenu::Action::Continue) SetPaused(false);
            if (action == RacePauseMenu::Action::WatchReplay) {
                if (!m_replay.HasFrames()) m_replay.RecordFrame(0.05f, m_racerManager.racers);
                if (m_replay.BeginReplay()) {
                    SetPaused(false);
                    m_replayPauseHeld = true;
                    m_replayExitHeld = true;
                }
            }
            if (action == RacePauseMenu::Action::Restart) m_assetChanged = true;
            if (action == RacePauseMenu::Action::Quit) m_finished = true;
        }

        // Keep track of total elapsed time
        m_totalTime += deltaTime;
        if (!m_paused) ++m_ticks;
    }

    bool RaceSession::IsFinished() const {
        return m_finished;
    }

    bool RaceSession::AssetChanged() const {
        return m_assetChanged;
    }
} // namespace OpenNFS
