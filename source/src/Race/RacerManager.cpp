#include "RacerManager.h"

#include <fstream>
#include <json/json.hpp>

#include "../Loaders/CarLoader.h"
#include "Agents/RacerAgent.h"
#include "NFS4/AIRaceAssets.h"
#include "OpponentRoster.h"
#include "StartingGrid.h"
#include <map>
#include "../Physics/NFS4/NFS4CarpAdapter.h"
#include "../Physics/NFS3/NFS3CarpAdapter.h"
#include "../Physics/NFS3/NFS3Simulation.h"
#include "../Physics/NFS4/NFS4TrackAdapter.h"

using json = nlohmann::json;

namespace OpenNFS {
    RacerManager::RacerManager(std::shared_ptr<PlayerAgent> const &playerAgent, PhysicsManager &physicsManager,
                               std::shared_ptr<Track> const &track)
        : m_physicsManager(physicsManager), m_currentTrack(track) {
        this->_LoadRacerData(RACER_NAME_PATH);
        this->_InitialisePlayerVehicle(playerAgent, physicsManager);
        this->_SpawnRacers(physicsManager);
        this->_PlaceStartingGrid();
        if (playerAgent->vehicle->GetNFS3Simulation()) {
            physicsManager.SetNFS3ControlTick([this] {
                if (!m_simulationEnabled) return;
                for (auto const &racer : racers)
                    if (racer->Type() == AgentType::AI && racer->vehicle->GetNFS3Simulation()) racer->Simulate();
            });
        }
        if (playerAgent->vehicle->GetNFS4Simulation()) {
            int const laps = Config::get().race.isCareerRace ? std::clamp(Config::get().race.careerLaps, 1, 8) : 2;
            m_nfs4Rules = std::make_unique<NFS4::RaceRules>(laps);
            auto const &collision = *track->Assets().nfs4Collision;
            auto const roads = NFS4::RoadsFromTrack(collision);
            // Reproducible startup state from the original image's separate AI
            // generator (0x005b2c44/48); race seed selection remains external.
            constexpr NFS4::AILaunchRandom initialLaunchRandom{0xf874af01u,1};
            m_nfs4Race = std::make_unique<NFS4::AIRaceSimulation>(
                NFS4::RaceProfileFromTrack(collision.forwardSpeed,roads,false),
                NFS4::RaceProfileFromTrack(collision.reverseSpeed,roads,true),initialLaunchRandom);
            int const trackIndex = NFS4::OriginalTrackIndex(track->Assets().name);
            for (std::size_t index=0; index<racers.size(); ++index) {
                auto &car = *racers[index]->vehicle;
                auto *simulation = car.GetNFS4Simulation();
                if (!simulation) throw std::logic_error("NFS4 race contains an incompatible vehicle");
                bool const player = racers[index] == playerAgent;
                simulation->parameters.road.playerVehicle = player;
                m_nfs4Rules->Register(*simulation);
                NFS4::AIRaceDecisionParameters policy;
                policy.lane.track = trackIndex;
                policy.fieldSize = policy.racerCount = int(racers.size());
                m_nfs4Race->Register(*simulation,player ? std::nullopt :
                    std::optional{NFS4::AIControllerFromCarp(car.assetData.physicsData)},policy);
            }
            auto callbacks = m_nfs4Race->Callbacks();
            callbacks.statistics = [this](auto const &road, auto const &context) { m_nfs4Rules->RecordStatistics(road, context); };
            callbacks.finishTick = [this](auto const &context) {
                m_nfs4Rules->FinishTick(context);
                for (unsigned i = 0; i < racers.size(); ++i)
                    m_nfs4Race->Driver(i).decision.position = m_nfs4Rules->Standing(i).position;
            };
            physicsManager.SetNFS4RaceCallbacks(std::move(callbacks));
        }
    }

    RacerManager::~RacerManager() {
        m_physicsManager.SetNFS3ControlTick({});
        m_physicsManager.SetNFS4RaceCallbacks({});
    }

    void RacerManager::Simulate(bool enabled, float seconds) {
        m_simulationEnabled = enabled;
        if (!enabled) return;
        for (auto &racer : racers) {
            if (racer->Type() == AgentType::AI && racer->vehicle->GetNFS3Simulation()) continue;
            racer->Simulate(seconds);
        }
    }

    // Return a list of trackblocks on which racers directly reside
    std::vector<uint32_t> RacerManager::GetRacerResidentTrackblocks() const {
        std::unordered_set<uint32_t> activeTrackblockIDs;

        for (auto &racer : racers) {
            activeTrackblockIDs.insert(racer->m_nearestTrackblockID);
        }

        return {activeTrackblockIDs.begin(), activeTrackblockIDs.end()};
    }

    // Register the player before building the opponent roster and placing the grid.
    void RacerManager::_InitialisePlayerVehicle(std::shared_ptr<PlayerAgent> const &playerAgent, PhysicsManager &physicsManager) {
        physicsManager.RegisterVehicle(playerAgent->vehicle);
        racers.emplace_back(playerAgent);
    }

    // Construct and register opponents; grid placement needs the complete field.
    void RacerManager::_SpawnRacers(PhysicsManager &physicsManager) {
        auto const &player = racers.front()->vehicle;
        bool const isBeTheCop = Config::get().race.beTheCop && player->assetData.tag == NFSVersion::NFS_4;
        bool const isPursuit = Config::get().race.hotPursuit && !isBeTheCop && player->assetData.tag == NFSVersion::NFS_4;
        uint32_t const targetRacers = isBeTheCop ? 3u
            : (isPursuit ? std::min<uint32_t>(Config::get().race.nRacers, 2u) : Config::get().race.nRacers);

        if (isBeTheCop) {
            player->vehicleState.isPolice = true;
            player->vehicleState.sirenActive = true;
            player->vehicleState.headlightsActive = true;
        }

        // Fallback to default racer data if loading failed
        if (m_racerData.empty()) {
            LOG(WARNING) << "No racer data loaded, using default racer";
            m_racerData.push_back({"Unknown Racer", ""});
        }

        std::map<std::string, std::shared_ptr<Car>> templates;
        templates[player->assetData.id] = player;

        // 1. 生成普通竞速对手（或生涯/赌车指定对手）
        if (targetRacers > 0) {
            auto const catalog = LoadOpponentCatalog(player->assetData.tag);
            std::vector<std::string> roster;
            if (isBeTheCop) {
                roster = {"ccor", "p911", "ldia"};
            } else if (Config::get().race.isCareerRace && !Config::get().race.careerOpponentCar.empty() && targetRacers == 1) {
                roster.push_back(Config::get().race.careerOpponentCar);
            } else {
                roster = SelectOpponentRoster(catalog, player->assetData.id, Config::get().race.opponents, targetRacers);
            }
            for (uint32_t racerIdx = 0; racerIdx < targetRacers; ++racerIdx) {
                uint32_t const racerDataIdx = racerIdx % m_racerData.size();
                std::string const chosenId = roster[racerIdx % roster.size()];
                auto &racerVehicle = templates[chosenId];
                if (!racerVehicle) {
                    try { racerVehicle = CarLoader::LoadCar(player->assetData.tag, chosenId); }
                    catch (std::exception const &error) {
                        LOG(WARNING) << "Cannot load opponent " << chosenId << ": " << error.what()
                                     << "; substituting " << player->assetData.id;
                        racerVehicle = player;
                    }
                }
                if (player->physicsModel == PhysicsModel::NFS3_PC) {
                    try {
                        auto const &size = racerVehicle->assetData.metadata.nfs3ModelHalfSize;
                        auto const body = NFS3::PrepareBody(racerVehicle->assetData.physicsData.mass, {size.x, size.y, size.z});
                        (void)NFS3::ParametersFromCarp(racerVehicle->assetData.physicsData,
                            NFS3::Transmission::Automatic, body.inverseYawInertia);
                    } catch (std::exception const &error) {
                        LOG(WARNING) << "Opponent " << chosenId << " cannot use NFS3 physics: " << error.what()
                                     << "; substituting " << player->assetData.id;
                        racerVehicle = player;
                    }
                }
                RacerData profile = m_racerData[racerDataIdx];
                if (isBeTheCop) {
                    profile.name = "SPEEDER 0" + std::to_string(racerIdx + 1);
                }
                LOG(INFO) << "Opponent " << racerIdx + 1 << ": " << racerVehicle->assetData.id;
                auto racer{std::make_shared<RacerAgent>(profile, racerVehicle, m_currentTrack, racerIdx + 1)};
                physicsManager.RegisterVehicle(racer->vehicle);
                racers.emplace_back(racer);
            }
        }

        // 2. Hot Pursuit 模式：自动生成 2 辆原版 NFS4 警车（pcor / p911 / pdia / pbmw）投入追捕
        if (isPursuit) {
            static std::array<char const *, 4> const kPolicePool{"pcor", "pp91", "pdia", "pbmw"};
            static std::array<char const *, 4> const kPoliceCallsigns{"UNIT 01 COP", "UNIT 02 COP", "UNIT 03 COP", "UNIT 04 COP"};
            int spawnedCops = 0;
            for (std::size_t i = 0; i < kPolicePool.size() && spawnedCops < 2; ++i) {
                std::string const copId = kPolicePool[i];
                try {
                    auto copVehicle = CarLoader::LoadCar(NFSVersion::NFS_4, copId);
                    RacerData copProfile{kPoliceCallsigns[spawnedCops], copId};
                    auto copAgent = std::make_shared<RacerAgent>(copProfile, copVehicle, m_currentTrack, static_cast<uint32_t>(racers.size()));
                    copAgent->vehicle->vehicleState.isPolice = true;
                    copAgent->vehicle->vehicleState.sirenActive = true;
                    copAgent->vehicle->vehicleState.headlightsActive = true;
                    physicsManager.RegisterVehicle(copAgent->vehicle);
                    m_policeIndices.push_back(racers.size());
                    racers.emplace_back(copAgent);
                    ++spawnedCops;
                    LOG(INFO) << "[HotPursuit] Spawned police unit: " << copId << " as " << copProfile.name;
                } catch (std::exception const &error) {
                    LOG(WARNING) << "[HotPursuit] Failed to load police car " << copId << ": " << error.what();
                }
            }
        }
    }

    void RacerManager::_PlaceStartingGrid() {
        float width = 0, length = 0;
        for (auto const &racer : racers) {
            auto const [low, high] = Utils::GenDimensions(racer->vehicle->carBodyModel.m_vertices);
            width = std::max(width, high.x - low.x);
            length = std::max(length, high.z - low.z);
        }
        bool const reversed = Config::get().race.reverseTrack;
        bool const isBeTheCop = Config::get().race.beTheCop;
        auto const grid = BuildStartingGrid(m_currentTrack->Assets().virtualRoad,
                                            static_cast<unsigned>(racers.size()), width, length, reversed);
        for (size_t index = 0; index < racers.size(); ++index) {
            auto const &vroad = m_currentTrack->Assets().virtualRoad;
            auto const copIt = std::find(m_policeIndices.begin(), m_policeIndices.end(), index);
            if (copIt != m_policeIndices.end() && !vroad.empty()) {
                std::size_t const copRank = static_cast<std::size_t>(std::distance(m_policeIndices.begin(), copIt));
                int const stepDir = reversed ? -1 : 1;
                int const ahead = (copRank == 0 ? 5 : 22) * stepDir;
                std::size_t const targetRow = (static_cast<int>(grid.front().roadRow) + ahead + static_cast<int>(vroad.size())) % vroad.size();
                auto const &vr = vroad[targetRow];
                glm::vec3 fwd = glm::length(vr.forward) > 1e-4f ? glm::normalize(vr.forward) : glm::vec3(0, 0, 1);
                if (reversed) fwd = -fwd;
                glm::vec3 const up = glm::length(vr.normal) > 1e-4f ? glm::normalize(vr.normal) : glm::vec3(0, 1, 0);
                glm::vec3 const right = glm::normalize(glm::cross(up, fwd));
                glm::vec3 const pos = vr.position + right * (copRank == 0 ? 2.4f : -2.4f) + up * 0.25f;
                glm::quat const orient = glm::quat_cast(glm::mat3(right, up, fwd));
                racers[index]->PlaceOnRoad(pos, orient, static_cast<unsigned>(targetRow));
            } else if (isBeTheCop && index > 0 && !vroad.empty()) {
                // 扮演警察模式：将超速飙车族部署在警车起跑线前方 6/22/44 个路段，让玩家迎面追击！
                constexpr int kSpeederAhead[]{6, 22, 44, 66};
                int const ahead = kSpeederAhead[(index - 1) % 4] * (reversed ? -1 : 1);
                std::size_t const targetRow = (static_cast<int>(grid.front().roadRow) + ahead + static_cast<int>(vroad.size())) % vroad.size();
                auto const &vr = vroad[targetRow];
                glm::vec3 fwd = glm::length(vr.forward) > 1e-4f ? glm::normalize(vr.forward) : glm::vec3(0, 0, 1);
                if (reversed) fwd = -fwd;
                glm::vec3 const up = glm::length(vr.normal) > 1e-4f ? glm::normalize(vr.normal) : glm::vec3(0, 1, 0);
                glm::vec3 const right = glm::normalize(glm::cross(up, fwd));
                glm::vec3 const pos = vr.position + right * ((index & 1) ? -2.2f : 2.2f) + up * 0.25f;
                glm::quat const orient = glm::quat_cast(glm::mat3(right, up, fwd));
                racers[index]->PlaceOnRoad(pos, orient, static_cast<unsigned>(targetRow));
            } else {
                auto const &slot = grid[index == 0 ? racers.size() - 1 : index - 1];
                racers[index]->PlaceOnRoad(slot.position, slot.orientation, slot.roadRow);
            }
            if (auto *simulation = racers[index]->vehicle->GetNFS4Simulation()) {
                // The initial crossing starts lap one; it must not complete a lap.
                simulation->state.raceProgress.reverseCrossings = 1;
            }
        }
    }

    void RacerManager::_LoadRacerData(std::string const &jsonPath) {
        std::ifstream file(jsonPath);
        if (!file.is_open()) {
            LOG(WARNING) << "Failed to open racer data file: " << jsonPath;
            return;
        }

        try {
            json racerJson;
            file >> racerJson;

            m_racerData.clear();
            for (auto const &racerEntry : racerJson["racers"]) {
                RacerData racer;
                racer.name = racerEntry.value("name", "Unknown");
                racer.favouriteVehicle = racerEntry.value("favouriteVehicle", "");
                m_racerData.push_back(racer);
            }

            LOG(INFO) << "Loaded " << m_racerData.size() << " racer profiles from " << jsonPath;
        } catch (json::exception const &e) {
            LOG(WARNING) << "Failed to parse racer data JSON: " << e.what();
        }
    }
} // namespace OpenNFS
