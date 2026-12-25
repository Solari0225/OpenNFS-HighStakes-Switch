#include "TrackSelectionState.h"
#include "../Menu/MenuCatalog.h"
#include "../Menu/TrackPreviewCache.h"
#include "../Scene/NFS4TrackIdentity.h"
#include "../Util/Localization.h"
#include <algorithm>
#include "../UI/UIImage.h"

namespace OpenNFS {
    TrackSelectionState::TrackSelectionState(GameContext &context) : m_context(context), m_inputManager(context.window) {}

    void TrackSelectionState::OnEnter() {
        glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
        m_nextState = GameState::TrackSelection;
        m_versions.clear();
        m_version = 0;
        for (auto const &assets : m_context.installedNFS) {
            if (assets.tracks.empty() || !HasMenuAssetLoader(assets.tag)) continue;
            if (assets.tag == m_context.loadedAssets.trackTag) m_version = m_versions.size();
            m_versions.push_back(assets);
        }
        UILayoutLoader::CallbackRegistry callbacks{
            {"onPlay", [this] { m_context.menuPage = "mainMenu"; m_nextState = GameState::MainMenu; }},
            {"onCareer", [this] { m_context.menuPage = "career"; m_nextState = GameState::MainMenu; }},
            {"onShowcase", [this] { m_context.menuPage = "showcase"; m_nextState = GameState::MainMenu; }},
            {"onCollection", [this] { m_context.showroomOnly = true; m_nextState = GameState::VehicleSelection; }},
            {"onSettings", [this] { m_context.menuPage = "settings"; m_nextState = GameState::MainMenu; }},
            {"onBack", [this] { m_nextState = GameState::MainMenu; }},
            {"onGo", [this] { m_nextState = GameState::MainMenu; }},
            {"onTrack", [this] { SelectTrack(m_uiManager->GetSelection("trackName")); }},
            {"onDirection", [this] { Config::get().race.reverseTrack = (m_uiManager->GetSelection("direction") == 1); }},
            {"onMirror", [this] { Config::get().race.mirroredTrack = (m_uiManager->GetSelection("mirror") == 1); }},
            {"onWeather", [this] { Config::get().race.raceWeather = (m_uiManager->GetSelection("weather") == 1); }},
            {"onNight", [this] { Config::get().race.raceNight = (m_uiManager->GetSelection("night") == 1); }},
            {"onLaps", [this] {
                constexpr int kLapChoices[]{2, 4, 8};
                int const idx = std::clamp(m_uiManager->GetSelection("laps"), 0, 2);
                Config::get().race.quickRaceLaps = kLapChoices[idx];
                Config::get().SavePreferences();
            }},
            {"onTraffic", [this] { Config::get().race.trafficEnabled = (m_uiManager->GetSelection("traffic") == 1); Config::get().SavePreferences(); }},
            {"onDamage", [this] { Config::get().race.damageEnabled = (m_uiManager->GetSelection("damageEnabled") == 1); Config::get().SavePreferences(); }},
            {"onPhysics", [this] {
                bool const orig = (m_uiManager->GetSelection("physics") == 1);
                Config::get().race.preferOriginalPhysics = orig;
                Config::get().race.ResolvePhysics(m_context.loadedAssets.carTag, m_context.loadedAssets.trackTag);
            }},
            {"onVersion", [this] { if (!m_versions.empty()) { m_version = m_uiManager->GetSelection("version"); SwitchVersion(); } }}
        };
        m_uiManager = std::make_unique<UIManager>(m_context.MenuLayoutPath("trackSelection"), callbacks);
        SwitchVersion();
    }

    void TrackSelectionState::SwitchVersion() {
        m_tracks.clear();
        m_selection = 0;
        if (!m_versions.empty()) {
            m_tracks = m_versions[m_version].tracks;
            std::erase_if(m_tracks, [](auto const &id) { return id.empty() || id.starts_with('.'); });
            std::sort(m_tracks.begin(), m_tracks.end(), [](std::string const &a, std::string const &b) {
                int const oa = Loc::TrackSortOrder(a);
                int const ob = Loc::TrackSortOrder(b);
                if (oa != ob) return oa < ob;
                return a < b;
            });
            m_context.loadedAssets.trackTag = m_versions[m_version].tag;
            for (size_t i = 0; i < m_tracks.size(); ++i)
                if (m_tracks[i] == m_context.loadedAssets.track) m_selection = i;
        }
        RefreshLabels();
    }

    void TrackSelectionState::SelectTrack(int index) {
        if (index < 0 || index >= static_cast<int>(m_tracks.size()) || index == m_selection) return;
        m_selection = index;
        RefreshLabels();
    }

    void TrackSelectionState::RefreshLabels() {
        m_modelPreview.reset();
        m_uiManager->SetText("routeLabel", "ROUTE PREVIEW");
        bool const available = !m_tracks.empty();
        auto &selection = m_context.loadedAssets;
        if (available) selection.track = m_tracks[m_selection];
        std::string const name = available ? TrackMenuValue(selection.trackTag, selection.track, "name", selection.track) : "No tracks available";
        std::vector<std::string> trackNames;
        for (auto const &track : m_tracks)
            trackNames.push_back(TrackMenuValue(selection.trackTag, track, "name", track));
        m_uiManager->SetOptions("trackName", std::move(trackNames), available ? static_cast<int>(m_selection) : -1);
        m_uiManager->SetEnabled("trackName", m_tracks.size() > 1);
        m_uiManager->SetText("trackName", name);
        m_uiManager->SetText("trackBannerTitle", available ? (name + "   ·   " + Loc::Tr("TRACK SCENERY & 3D ROUTE", "赛道风光与 3D 路线")) : "");
        m_uiManager->SetText("version", m_versions.empty() ? "No games installed" : std::string(magic_enum::enum_name(m_versions[m_version].tag)));
        m_uiManager->SetVisible("version", m_versions.size() > 1);
        m_uiManager->SetText("counter", available ? std::to_string(m_selection + 1) + " / " + std::to_string(m_tracks.size()) : "0 / 0");
        auto const preview = available ? TrackMenuValue(selection.trackTag, selection.track, "preview") : "";
        bool hasSlidePreview = false;
        m_trackMadPreview.Close();
        m_uiManager->SetVisible("trackMadFrame", false);
        m_uiManager->SetVisible("trackMadBorder", false);
        if (available && selection.trackTag == NFSVersion::NFS_4) {
            try {
                int const tIdx = NFS4::OriginalTrackIndex(selection.track);
                auto const slidePath = std::string(RESOURCE_PATH) + "NFS_4/data/feart/slides/t" + std::to_string(tIdx) + "_00.qfs";
                m_uiManager->SetArchiveImage("trackPreview", slidePath, "back");
                if (auto img = std::dynamic_pointer_cast<UIImage>(m_uiManager->GetElementWithID("trackPreview"))) {
                    hasSlidePreview = img->visible && img->resource.textureID != 0;
                }
                auto const madPath = std::filesystem::path(RESOURCE_PATH) / ("NFS_4/data/movies/t" + std::to_string(tIdx) + "_00.mad");
                if (m_trackMadPreview.Open(madPath, true, false)) {
                    m_uiManager->SetTextureResource("trackMadFrame", m_trackMadPreview.TextureResource());
                    m_uiManager->SetVisible("trackMadFrame", true);
                    m_uiManager->SetVisible("trackMadBorder", true);
                }
            } catch (...) {}
        }
        if (!hasSlidePreview) m_uiManager->SetImage("trackPreview", preview);
        m_uiManager->SetText("previewHint", (!hasSlidePreview && preview.empty()) ? "Preview unavailable" : "");
        if (auto route = m_uiManager->GetElementWithID("routePreview")) route->visible = false;
        if (available) {
            try {
                auto model = std::make_unique<TrackModelPreview>();
                bool const originalModel = model->Load(selection.trackTag, selection.track);
                if ((!hasSlidePreview && preview.empty()) || !originalModel) {
                    if (!m_context.trackPreviews) m_context.trackPreviews = std::make_shared<TrackPreviewCache>();
                    auto const &generated = m_context.trackPreviews->Get(selection.trackTag, selection.track, m_inputManager);
                    if (!hasSlidePreview && preview.empty()) {
                        auto scene = std::dynamic_pointer_cast<UIImage>(m_uiManager->GetElementWithID("trackPreview"));
                        if (scene) { scene->resource = generated.scene; scene->visible = true; }
                        m_uiManager->SetText("previewHint", "");
                    }
                    if (!originalModel) model->LoadRoute(generated.routePoints);
                }
                if (model->TriangleCount()) {
                    m_modelPreview = std::move(model);
                    auto route = std::dynamic_pointer_cast<UIImage>(m_uiManager->GetElementWithID("routePreview"));
                    if (route) { route->resource = m_modelPreview->Render(0); route->visible = true; }
                    m_uiManager->SetText("routeLabel", originalModel ? "3D TRACK" : "3D ROUTE");
                }
            } catch (std::exception const &error) {
                LOG(WARNING) << "Track model preview unavailable: " << error.what();
            }
        }
        std::vector<std::string> versions;
        for (auto const &assets : m_versions) versions.emplace_back(magic_enum::enum_name(assets.tag));
        m_uiManager->SetOptions("version", std::move(versions), static_cast<int>(m_version));
        m_uiManager->SetEnabled("version", m_versions.size() > 1);
        m_uiManager->SetOptions("direction", {"Dir: Forward", "Dir: Backward"}, Config::get().race.reverseTrack ? 1 : 0);
        m_uiManager->SetOptions("mirror", {"Track: Normal", "Track: Mirrored"}, Config::get().race.mirroredTrack ? 1 : 0);
        {
            int const curLaps = Config::get().race.quickRaceLaps;
            int const lapIdx = curLaps >= 8 ? 2 : (curLaps >= 4 ? 1 : 0);
            m_uiManager->SetOptions("laps", {"Laps: 2", "Laps: 4", "Laps: 8"}, lapIdx);
        }
        m_uiManager->SetOptions("weather", {"Weather: Off", "Weather: On"}, Config::get().race.raceWeather ? 1 : 0);
        m_uiManager->SetOptions("night", {"Time: Day", "Time: Night"}, Config::get().race.raceNight ? 1 : 0);
        m_uiManager->SetOptions("traffic", {"Traffic: Off", "Traffic: On"}, Config::get().race.trafficEnabled ? 1 : 0);
        m_uiManager->SetOptions("damageEnabled", {"Damage: Off", "Damage: On"}, Config::get().race.damageEnabled ? 1 : 0);
        Config::get().race.ResolvePhysics(selection.carTag, selection.trackTag);
        m_uiManager->SetOptions("physics", {"Physics: Bullet", "Physics: High Stakes"},
                                Config::get().race.physicsModel != PhysicsModel::BULLET ? 1 : 0);
        m_uiManager->SetEnabled("go", available);
    }

    void TrackSelectionState::OnUpdate(float const deltaTime) {
        m_inputManager.Scan(false);
        glfwSetInputMode(m_context.window.get(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        m_uiManager->HandleInput(m_inputManager);
        if (m_modelPreview) {
            auto route = std::dynamic_pointer_cast<UIImage>(m_uiManager->GetElementWithID("routePreview"));
            if (route) route->resource = m_modelPreview->Render(deltaTime);
        }
        if (m_trackMadPreview.IsOpen()) {
            m_trackMadPreview.Update(deltaTime);
            m_uiManager->SetTextureResource("trackMadFrame", m_trackMadPreview.TextureResource());
        }
        m_uiManager->Render();
        if (m_uiManager->BackRequested()) m_nextState = GameState::MainMenu;
    }
    void TrackSelectionState::OnExit() { m_trackMadPreview.Close(); m_uiManager.reset(); m_modelPreview.reset(); }
    GameState TrackSelectionState::GetNextState() const { return m_nextState; }
} // namespace OpenNFS
