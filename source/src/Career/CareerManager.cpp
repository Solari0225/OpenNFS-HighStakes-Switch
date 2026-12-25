#include "CareerManager.h"

#include "../Util/Logger.h"
#include "../Util/Localization.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <json/json.hpp>

using json = nlohmann::json;

namespace OpenNFS {
    CareerManager &CareerManager::Get() {
        static CareerManager instance;
        if (!instance.m_loaded) {
            instance.Load();
        }
        return instance;
    }

    CareerManager::CareerManager() {
        _InitCatalogAndEvents();
    }

    char const *CareerManager::ClassLabel(CarClass const c) {
        switch (c) {
        case CarClass::B: return "B";
        case CarClass::A: return "A";
        case CarClass::AA: return "AA";
        case CarClass::AAA: return "AAA";
        }
        return "B";
    }

    std::string CareerManager::_SavePath() const {
#ifdef __SWITCH__
        return "sdmc:/switch/OpenNFS/career.json";
#else
        return "./career.json";
#endif
    }

    void CareerManager::_InitCatalogAndEvents() {
        m_catalog = {
            // Class B（入门跑车）
            {"bz3r", "BMW Z3 Roadster 2.8",       CarClass::B,   28000,  58, 56, 66},
            {"mslk", "Mercedes-Benz SLK 230",     CarClass::B,   32000,  61, 59, 64},
            // Class A（肌肉/中级跑车）
            {"ccam", "Chevrolet Camaro Z28",      CarClass::A,   42000,  69, 68, 63},
            {"pfir", "Pontiac Firebird T/A",      CarClass::A,   44000,  70, 69, 64},
            {"jxkr", "Jaguar XKR Coupe",          CarClass::A,   62000,  75, 73, 72},
            {"ccor", "Chevrolet Corvette C5",     CarClass::A,   68000,  78, 77, 74},
            {"bcam", "Bonus Chevrolet Camaro",    CarClass::A,   76000,  80, 79, 73},
            // Class AA（超级跑车）
            {"bmw5", "BMW M5 (E39)",              CarClass::AA,  95000,  82, 81, 80},
            {"p911", "Porsche 911 Turbo",         CarClass::AA, 135000,  87, 88, 86},
            {"fm50", "Ferrari 550 Maranello",     CarClass::AA, 175000,  90, 89, 85},
            {"ldia", "Lamborghini Diablo SV",     CarClass::AA, 210000,  93, 91, 84},
            {"ff50", "Ferrari F50",               CarClass::AA, 260000,  94, 95, 90},
            {"b911", "Bonus Porsche 911 Turbo",   CarClass::AA, 280000,  95, 94, 91},
            // Class AAA（终极神车与隐藏概念超跑）
            {"mclk", "Mercedes-Benz CLK-GTR",     CarClass::AAA, 420000, 97, 97, 96},
            {"mcf1", "McLaren F1 GTR",            CarClass::AAA, 520000, 99, 99, 97},
            {"elni", "La Nina Prototype",         CarClass::AAA, 600000, 100, 100, 99},
            {"knoc", "Phantom Prototype",         CarClass::AAA, 640000, 100, 100, 100},
        };

        m_events = {
            // Tier 1: Class B 生涯起步 + 首次孤注一掷赌车
            {"tier1_hometown", "Class B Opening Cup",          "hometown", CarClass::B,   2, 3,     0,  18000, false, false, "",     false, false},
            {"tier1_country",  "Country Woods Sprint",         "country",  CarClass::B,   2, 3,  1000,  24000, false, false, "",     false, false},
            {"tier1_pinkslip", "HIGH STAKES: Camaro PinkSlip", "coastal",  CarClass::B,   2, 1,     0,  10000, false, true,  "ccam", false, false},

            // Tier 2: Class A 进阶 + 警车巡逻 + 科尔维特赌车
            {"tier2_redrock",  "Redrock Canyon Tour (Cops)",   "redrock",  CarClass::A,   2, 2,  2500,  36000, true,  false, "",     false, false},
            {"tier2_coastal",  "Coastal Pursuit Challenge",    "coastal",  CarClass::A,   2, 2,  3000,  44000, true,  false, "",     false, false},
            {"tier2_pinkslip", "HIGH STAKES: Corvette C5",     "hills",    CarClass::A,   2, 1,     0,  15000, false, true,  "ccor", false, false},

            // Tier 3: Class AA 超跑联赛 + 夜间/警车 + 保时捷 911 赌车
            {"tier3_atlantic", "Atlantica Super GT",           "atlantic", CarClass::AA,  2, 3,  5000,  68000, false, false, "",     false, false},
            {"tier3_snowy",    "Snowy Ridge Pursuit",          "snowy",    CarClass::AA,  2, 2,  6000,  82000, true,  false, "",     false, true},
            {"tier3_pinkslip", "HIGH STAKES: Porsche 911",     "germany",  CarClass::AA,  2, 1,     0,  25000, false, true,  "p911", false, false},

            // Tier 4: Class AAA 巅峰锦标赛 + 迈凯伦 F1 终极赌车
            {"tier4_empire",   "Empire City Night GP",         "empire",   CarClass::AAA, 2, 3, 10000, 125000, false, false, "",     true,  false},
            {"tier4_aquatica", "Aquatica Final Pursuit",       "aquatica", CarClass::AAA, 2, 2, 12000, 155000, true,  false, "",     false, false},
            {"tier4_pinkslip", "FINAL HIGH STAKES: McLaren F1","gt1",      CarClass::AA,  2, 1,     0,  50000, false, true,  "mcf1", false, false},

            // 原版多轮累计积分锦标赛（Tournament: 3~4 站巡回累计积分夺冠）
            {"tour_class_b",   "TOURNAMENT: Class B Euro Tour", "hometown", CarClass::B,  2, 3,  1500,  48000, false, false, "",     false, false,
             SeriesType::Tournament, {"hometown", "hills", "germany"}},
            {"tour_class_a",   "TOURNAMENT: World Championship","coastal",  CarClass::A,  2, 3,  4000,  95000, false, false, "",     false, false,
             SeriesType::Tournament, {"coastal", "redrock", "france", "uk"}},
            {"tour_class_aaa", "TOURNAMENT: High Stakes GP",    "atlantic", CarClass::AAA,2, 3, 12000, 260000, false, false, "",     false, false,
             SeriesType::Tournament, {"atlantic", "aquatica", "snowy", "empire"}},

            // 原版 8 轮末位淘汰赛（Knockout: 8 站连战每站淘汰末位，夺冠送奖励车！）
            {"ko_class_a",     "KNOCKOUT: Class A 8-Round",     "hometown", CarClass::A,  2, 7,  3500, 115000, false, false, "bcam", false, false,
             SeriesType::Knockout, {"hometown", "hills", "coastal", "redrock", "park", "france", "uk", "snowy"}},
            {"ko_class_aa",    "KNOCKOUT: Pro 8-Round",         "germany",  CarClass::AA, 2, 7,  8000, 290000, false, false, "b911", false, false,
             SeriesType::Knockout, {"germany", "atlantic", "rockypas", "country", "lostcany", "aquatica", "summit", "empire"}},
        };
    }

    void CareerManager::_EnsureStarterCar() {
        if (m_garage.empty()) {
            OwnedCar starter{};
            starter.uid = m_nextUid++;
            starter.carId = "bz3r";
            starter.colourIndex = 0;
            starter.upgradeLevel = 0;
            starter.damage = 0.f;
            m_garage.push_back(starter);
            m_selectedGarageIdx = 0;
        }
        m_selectedGarageIdx = std::clamp(m_selectedGarageIdx, 0, static_cast<int>(m_garage.size()) - 1);
    }

    void CareerManager::ResetCareer() {
        m_cash = 35000;
        m_nextUid = 1;
        m_selectedGarageIdx = 0;
        m_totalWins = 0;
        m_totalRaces = 0;
        m_pinkSlipsWon = 0;
        m_pinkSlipsLost = 0;
        m_garage.clear();
        m_progress.clear();
        m_activeSeries = {};
        m_lastSettlement = {};
        _EnsureStarterCar();
        Save();
    }

    void CareerManager::Load() {
        m_loaded = true;
        std::ifstream in(_SavePath());
        if (!in.is_open()) {
            ResetCareer();
            return;
        }
        try {
            json root;
            in >> root;
            m_cash = root.value("cash", 35000);
            m_nextUid = root.value("nextUid", 1);
            m_selectedGarageIdx = root.value("selectedGarageIdx", 0);
            m_totalWins = root.value("totalWins", 0);
            m_totalRaces = root.value("totalRaces", 0);
            m_pinkSlipsWon = root.value("pinkSlipsWon", 0);
            m_pinkSlipsLost = root.value("pinkSlipsLost", 0);

            m_garage.clear();
            if (root.contains("garage") && root["garage"].is_array()) {
                for (auto const &entry : root["garage"]) {
                    OwnedCar car;
                    car.uid = entry.value("uid", m_nextUid++);
                    car.carId = entry.value("carId", std::string("bz3r"));
                    car.colourIndex = entry.value("colourIndex", 0);
                    car.upgradeLevel = std::clamp(entry.value("upgradeLevel", 0), 0, 3);
                    car.damage = std::clamp(entry.value("damage", 0.f), 0.f, 1.f);
                    car.wins = entry.value("wins", 0);
                    car.racesRun = entry.value("racesRun", 0);
                    car.wonByPinkSlip = entry.value("wonByPinkSlip", false);
                    if (FindCatalogCar(car.carId)) {
                        m_garage.push_back(car);
                    }
                }
            }

            m_progress.clear();
            if (root.contains("progress") && root["progress"].is_object()) {
                for (auto it = root["progress"].begin(); it != root["progress"].end(); ++it) {
                    EventProgress p;
                    p.bestPosition = it.value().value("bestPosition", 0);
                    p.completions = it.value().value("completions", 0);
                    m_progress.emplace_back(it.key(), p);
                }
            }
            m_activeSeries = {};
            if (root.contains("activeSeries") && root["activeSeries"].is_object()) {
                auto const &as = root["activeSeries"];
                m_activeSeries.active = as.value("active", false);
                m_activeSeries.eventId = as.value("eventId", std::string{});
                m_activeSeries.type = static_cast<SeriesType>(as.value("type", 0));
                m_activeSeries.roundIndex = as.value("roundIndex", 0);
                m_activeSeries.totalRounds = std::max(1, as.value("totalRounds", 1));
                m_activeSeries.playerPoints = as.value("playerPoints", 0);
                m_activeSeries.rivalTopPoints = as.value("rivalTopPoints", 0);
                m_activeSeries.remainingRacers = std::clamp(as.value("remainingRacers", 8), 2, 8);
            }
            _EnsureStarterCar();
            LOG(INFO) << "[Career] Loaded save: cash=$" << m_cash << " cars=" << m_garage.size();
        } catch (std::exception const &e) {
            LOG(WARNING) << "[Career] Failed to parse career save (" << e.what() << "), resetting";
            ResetCareer();
        }
    }

    bool CareerManager::Save() const {
        try {
            json root;
            root["version"] = 1;
            root["cash"] = m_cash;
            root["nextUid"] = m_nextUid;
            root["selectedGarageIdx"] = m_selectedGarageIdx;
            root["totalWins"] = m_totalWins;
            root["totalRaces"] = m_totalRaces;
            root["pinkSlipsWon"] = m_pinkSlipsWon;
            root["pinkSlipsLost"] = m_pinkSlipsLost;

            json garageJson = json::array();
            for (auto const &car : m_garage) {
                garageJson.push_back({
                    {"uid", car.uid},
                    {"carId", car.carId},
                    {"colourIndex", car.colourIndex},
                    {"upgradeLevel", car.upgradeLevel},
                    {"damage", car.damage},
                    {"wins", car.wins},
                    {"racesRun", car.racesRun},
                    {"wonByPinkSlip", car.wonByPinkSlip}
                });
            }
            root["garage"] = std::move(garageJson);

            json progJson = json::object();
            for (auto const &[id, p] : m_progress) {
                progJson[id] = {{"bestPosition", p.bestPosition}, {"completions", p.completions}};
            }
            root["progress"] = std::move(progJson);
            root["activeSeries"] = {
                {"active", m_activeSeries.active},
                {"eventId", m_activeSeries.eventId},
                {"type", static_cast<int>(m_activeSeries.type)},
                {"roundIndex", m_activeSeries.roundIndex},
                {"totalRounds", m_activeSeries.totalRounds},
                {"playerPoints", m_activeSeries.playerPoints},
                {"rivalTopPoints", m_activeSeries.rivalTopPoints},
                {"remainingRacers", m_activeSeries.remainingRacers}
            };

            std::filesystem::path const path(_SavePath());
            std::filesystem::path const tmp = path.string() + ".tmp";
            {
                std::ofstream out(tmp, std::ios::trunc);
                if (!out.is_open()) return false;
                out << root.dump(2) << "\n";
            }
            std::error_code ec;
            // Horizon OS SD 卡不支持 rename 直接覆写已有文件，先 remove 再 rename
            std::filesystem::remove(path, ec);
            std::filesystem::rename(tmp, path, ec);
            if (ec) {
                std::ofstream direct(path, std::ios::trunc);
                if (!direct.is_open()) return false;
                direct << root.dump(2) << "\n";
                std::filesystem::remove(tmp, ec);
            }
            return true;
        } catch (std::exception const &e) {
            LOG(WARNING) << "[Career] Failed to save career.json: " << e.what();
            return false;
        }
    }

    int CareerManager::GoldTrophies() const {
        int count = 0;
        for (auto const &[id, p] : m_progress) {
            if (p.bestPosition == 1) ++count;
        }
        return count;
    }

    DealershipCar const *CareerManager::FindCatalogCar(std::string const &carId) const {
        for (auto const &c : m_catalog) {
            if (c.id == carId) return &c;
        }
        return nullptr;
    }

    OwnedCar const &CareerManager::SelectedCar() const {
        static OwnedCar fallback{};
        if (m_garage.empty()) return fallback;
        int const idx = std::clamp(m_selectedGarageIdx, 0, static_cast<int>(m_garage.size()) - 1);
        return m_garage[idx];
    }

    void CareerManager::SelectGarageIndex(int const index) {
        if (m_garage.empty()) return;
        m_selectedGarageIdx = std::clamp(index, 0, static_cast<int>(m_garage.size()) - 1);
        Save();
    }

    CareerEvent const *CareerManager::FindEvent(std::string const &eventId) const {
        for (auto const &e : m_events) {
            if (e.id == eventId) return &e;
        }
        return nullptr;
    }

    EventProgress CareerManager::GetEventProgress(std::string const &eventId) const {
        for (auto const &[id, p] : m_progress) {
            if (id == eventId) return p;
        }
        return {};
    }

    bool CareerManager::IsEventEligible(CareerEvent const &ev, std::string *reasonOut) const {
        auto const &owned = SelectedCar();
        auto const *spec = FindCatalogCar(owned.carId);
        if (!spec) {
            if (reasonOut) *reasonOut = "Invalid car selected";
            return false;
        }
        // 允许高改车越级挑战：满改 3 级可向上跨 1 个级别！
        int const effectiveClass = static_cast<int>(spec->carClass) + (owned.upgradeLevel >= 3 ? 1 : 0);
        if (effectiveClass < static_cast<int>(ev.minClass)) {
            if (reasonOut) *reasonOut = std::format("Needs Class {} car (or Lv.3 upgraded)", ClassLabel(ev.minClass));
            return false;
        }
        if (m_cash < ev.entryFee) {
            if (reasonOut) *reasonOut = std::format("Needs ${} entry fee", ev.entryFee);
            return false;
        }
        if (reasonOut) *reasonOut = "";
        return true;
    }

    int CareerManager::UpgradeCost(OwnedCar const &car) const {
        if (car.upgradeLevel >= 3) return 0;
        auto const *spec = FindCatalogCar(car.carId);
        int const base = spec ? spec->price : 30000;
        static std::array<float, 3> const kRatios{0.18f, 0.30f, 0.45f};
        int const raw = static_cast<int>(std::lround(base * kRatios[car.upgradeLevel]));
        return ((raw + 249) / 500) * 500;
    }

    int CareerManager::RepairCost(OwnedCar const &car) const {
        if (car.damage <= 0.01f) return 0;
        auto const *spec = FindCatalogCar(car.carId);
        int const base = spec ? spec->price : 30000;
        int const raw = static_cast<int>(std::lround(base * 0.12f * car.damage));
        return std::max(250, ((raw + 49) / 100) * 100);
    }

    int CareerManager::SellValue(OwnedCar const &car) const {
        auto const *spec = FindCatalogCar(car.carId);
        int const base = spec ? spec->price : 30000;
        float const upgradeBonus = (car.upgradeLevel == 1 ? 0.10f : (car.upgradeLevel == 2 ? 0.25f : (car.upgradeLevel >= 3 ? 0.45f : 0.f)));
        float const damagePenalty = car.damage * 0.20f;
        int const val = static_cast<int>(std::lround(base * std::max(0.40f, 0.70f + upgradeBonus - damagePenalty)));
        return ((val + 249) / 500) * 500;
    }

    std::array<int, 3> CareerManager::EffectiveStats(OwnedCar const &car) const {
        auto const *spec = FindCatalogCar(car.carId);
        if (!spec) return {60, 60, 60};
        int const upg = car.upgradeLevel;
        int const dmgPenalty = static_cast<int>(std::lround(car.damage * 14.f));
        return {
            std::clamp(spec->baseSpeed + upg * 5 - dmgPenalty, 20, 100),
            std::clamp(spec->baseAccel + upg * 6 - dmgPenalty, 20, 100),
            std::clamp(spec->baseHandling + upg * 5 - dmgPenalty / 2, 20, 100)
        };
    }

    bool CareerManager::BuyCar(std::string const &carId, std::string &feedbackOut) {
        auto const *spec = FindCatalogCar(carId);
        if (!spec) {
            feedbackOut = "Car not found in dealership.";
            return false;
        }
        if (m_garage.size() >= 12) {
            feedbackOut = "Garage full (max 12 cars). Sell a car first.";
            return false;
        }
        if (m_cash < spec->price) {
            feedbackOut = std::format("Not enough cash! Need ${}, have ${}.", spec->price, m_cash);
            return false;
        }
        m_cash -= spec->price;
        OwnedCar car{};
        car.uid = m_nextUid++;
        car.carId = spec->id;
        car.colourIndex = 0;
        car.upgradeLevel = 0;
        car.damage = 0.f;
        m_garage.push_back(car);
        m_selectedGarageIdx = static_cast<int>(m_garage.size()) - 1;
        Save();
        feedbackOut = std::format("Purchased {} for ${}!", Loc::CarName(spec->id, spec->name), spec->price);
        return true;
    }

    bool CareerManager::SellSelectedCar(std::string &feedbackOut) {
        if (m_garage.size() <= 1) {
            feedbackOut = "Cannot sell your last car!";
            return false;
        }
        auto const car = SelectedCar();
        auto const *spec = FindCatalogCar(car.carId);
        int const value = SellValue(car);
        m_cash += value;
        m_garage.erase(m_garage.begin() + m_selectedGarageIdx);
        m_selectedGarageIdx = std::clamp(m_selectedGarageIdx, 0, static_cast<int>(m_garage.size()) - 1);
        Save();
        feedbackOut = std::format("Sold {} for +${}!", Loc::CarName(car.carId, spec ? spec->name : car.carId), value);
        return true;
    }

    bool CareerManager::UpgradeSelectedCar(std::string &feedbackOut) {
        _EnsureStarterCar();
        auto &car = m_garage[m_selectedGarageIdx];
        if (car.upgradeLevel >= 3) {
            feedbackOut = "Already at maximum Level 3 Pro Race tuning!";
            return false;
        }
        int const cost = UpgradeCost(car);
        if (m_cash < cost) {
            feedbackOut = std::format("Need ${} for Level {} upgrade (have ${}).", cost, car.upgradeLevel + 1, m_cash);
            return false;
        }
        m_cash -= cost;
        ++car.upgradeLevel;
        Save();
        auto const *spec = FindCatalogCar(car.carId);
        feedbackOut = std::format("{} upgraded to Level {} (-${})! Power, grip & speed boosted.",
                                  Loc::CarName(car.carId, spec ? spec->name : car.carId), car.upgradeLevel, cost);
        return true;
    }

    bool CareerManager::RepairSelectedCar(std::string &feedbackOut) {
        _EnsureStarterCar();
        auto &car = m_garage[m_selectedGarageIdx];
        int const cost = RepairCost(car);
        if (cost <= 0) {
            feedbackOut = "Body & engine are already 100% mint condition!";
            return false;
        }
        if (m_cash < cost) {
            feedbackOut = std::format("Need ${} for repairs (have ${}).", cost, m_cash);
            return false;
        }
        m_cash -= cost;
        car.damage = 0.f;
        Save();
        feedbackOut = std::format("Car fully repaired to 0% damage (-${})!", cost);
        return true;
    }

    bool CareerManager::CycleSelectedCarPaint(int const maxColours, std::string &feedbackOut) {
        _EnsureStarterCar();
        auto &car = m_garage[m_selectedGarageIdx];
        int const count = std::max(1, maxColours);
        car.colourIndex = (car.colourIndex + 1) % count;
        Save();
        feedbackOut = std::format("Repainted car (Paint #{}/{}).", car.colourIndex + 1, count);
        return true;
    }

    std::string CareerManager::CurrentTrackForEvent(CareerEvent const &ev) const {
        if (ev.seriesType != SeriesType::Single && !ev.roundTracks.empty()) {
            if (m_activeSeries.active && m_activeSeries.eventId == ev.id) {
                int const idx = std::clamp(m_activeSeries.roundIndex, 0, static_cast<int>(ev.roundTracks.size()) - 1);
                return ev.roundTracks[idx];
            }
            return ev.roundTracks.front();
        }
        return ev.trackId;
    }

    int CareerManager::CurrentOpponentsForEvent(CareerEvent const &ev) const {
        if (ev.seriesType == SeriesType::Knockout) {
            if (m_activeSeries.active && m_activeSeries.eventId == ev.id) {
                return std::clamp(m_activeSeries.remainingRacers - 1, 1, 7);
            }
            return 7; // 8 车起步，逐轮末位淘汰至 1v1 决赛
        }
        return ev.opponents;
    }

    std::string CareerManager::SeriesStatusText(CareerEvent const &ev) const {
        if (ev.seriesType == SeriesType::Single) return "";
        if (m_activeSeries.active && m_activeSeries.eventId == ev.id) {
            if (ev.seriesType == SeriesType::Tournament) {
                return std::format("IN PROGRESS: Round {}/{}  |  Your Pts: {}  Rival: {}",
                                   m_activeSeries.roundIndex + 1, m_activeSeries.totalRounds,
                                   m_activeSeries.playerPoints, m_activeSeries.rivalTopPoints);
            }
            return std::format("IN PROGRESS: KO Round {}/{}  |  {} Cars Remaining",
                               m_activeSeries.roundIndex + 1, m_activeSeries.totalRounds,
                               m_activeSeries.remainingRacers);
        }
        return ev.seriesType == SeriesType::Tournament
            ? std::format("{}-Round Points Championship (10/6/4/3 pts)", ev.roundTracks.size())
            : std::format("{}-Round Elimination Knockout (8 Cars -> 1 Champion)", ev.roundTracks.size());
    }

    void CareerManager::AbandonActiveSeries() {
        m_activeSeries = {};
        Save();
    }

    bool CareerManager::BeginEvent(std::string const &eventId, std::string &feedbackOut) {
        auto const *ev = FindEvent(eventId);
        if (!ev) {
            feedbackOut = "Event not found.";
            return false;
        }
        bool const continuingSeries = (ev->seriesType != SeriesType::Single && m_activeSeries.active && m_activeSeries.eventId == ev->id);
        std::string reason;
        if (!continuingSeries && !IsEventEligible(*ev, &reason)) {
            feedbackOut = reason;
            return false;
        }
        if (!continuingSeries) {
            m_cash -= ev->entryFee;
            if (ev->seriesType != SeriesType::Single && !ev->roundTracks.empty()) {
                m_activeSeries = {};
                m_activeSeries.active = true;
                m_activeSeries.eventId = ev->id;
                m_activeSeries.type = ev->seriesType;
                m_activeSeries.roundIndex = 0;
                m_activeSeries.totalRounds = static_cast<int>(ev->roundTracks.size());
                m_activeSeries.playerPoints = 0;
                m_activeSeries.rivalTopPoints = 0;
                m_activeSeries.remainingRacers = (ev->seriesType == SeriesType::Knockout) ? 8 : (ev->opponents + 1);
            }
        }
        Save();
        if (ev->seriesType == SeriesType::Tournament) {
            std::string const tid = CurrentTrackForEvent(*ev);
            feedbackOut = std::format("Tournament Round {}/{} on {}!",
                                      m_activeSeries.roundIndex + 1, m_activeSeries.totalRounds, Loc::TrackName(tid, tid));
        } else if (ev->seriesType == SeriesType::Knockout) {
            feedbackOut = std::format("Knockout Round {}/{} ({} cars) - Do NOT finish last!",
                                      m_activeSeries.roundIndex + 1, m_activeSeries.totalRounds, m_activeSeries.remainingRacers);
        } else {
            feedbackOut = ev->isHighStakes
                ? std::format("HIGH STAKES STARTED! Beat {} to win their car!", Loc::CarName(ev->stakeCarId, ev->stakeCarId))
                : std::format("Entered {} (-${} fee).", ev->name, ev->entryFee);
        }
        return true;
    }

    CareerSettlement CareerManager::SettleRace(RaceResults const &results) {
        CareerSettlement s{};
        if (!results.isCareerRace) return s;
        _EnsureStarterCar();

        auto const *ev = FindEvent(results.careerEventId);
        s.valid = true;
        s.eventName = ev ? ev->name : results.careerEventId;
        s.busted = results.busted;
        s.finesDeducted = results.totalFines;
        s.newDamage = std::clamp(results.playerDamagePercent, 0.f, 1.f);

        int playerPos = 99;
        for (auto const &r : results.racers) {
            if (r.player) {
                playerPos = r.standing.position;
                break;
            }
        }
        s.position = playerPos;
        ++m_totalRaces;

        auto &activeCar = m_garage[m_selectedGarageIdx];
        ++activeCar.racesRun;
        activeCar.damage = std::clamp(std::max(activeCar.damage, s.newDamage), 0.f, 1.f);

        // 扣除警车违章罚款
        if (s.finesDeducted > 0) {
            m_cash = std::max(0, m_cash - s.finesDeducted);
        }

        bool const wonFirst = (!s.busted && playerPos == 1);
        if (wonFirst) {
            ++m_totalWins;
            ++activeCar.wins;
        }

        // 锦标赛（多站累计积分）与 8 轮末位淘汰赛（Knockout）结算
        if (ev && ev->seriesType != SeriesType::Single && m_activeSeries.active && m_activeSeries.eventId == ev->id) {
            int const dmgPct = static_cast<int>(std::lround(s.newDamage * 100.f));
            int const roundFinished = m_activeSeries.roundIndex + 1;
            int const totalRounds = m_activeSeries.totalRounds;

            if (ev->seriesType == SeriesType::Tournament) {
                constexpr int kPts[]{0, 10, 6, 4, 3, 2, 1, 0, 0};
                int const earnedPts = (!s.busted && playerPos >= 1 && playerPos <= 8) ? kPts[playerPos] : 0;
                int const rivalPts = (playerPos == 1) ? 6 : 10;
                m_activeSeries.playerPoints += earnedPts;
                m_activeSeries.rivalTopPoints += rivalPts;
                ++m_activeSeries.roundIndex;

                if (m_activeSeries.roundIndex >= totalRounds) {
                    int const finalPos = m_activeSeries.playerPoints >= m_activeSeries.rivalTopPoints ? 1
                                       : (m_activeSeries.playerPoints >= m_activeSeries.rivalTopPoints - 6 ? 2 : 3);
                    s.position = finalPos;
                    s.prizeEarned = finalPos == 1 ? ev->firstPrize : (finalPos == 2 ? ev->firstPrize / 2 : ev->firstPrize / 4);
                    m_cash += s.prizeEarned;
                    auto progIt = std::find_if(m_progress.begin(), m_progress.end(),
                                               [&](auto const &kv) { return kv.first == ev->id; });
                    if (progIt == m_progress.end()) m_progress.push_back({ev->id, {finalPos, 1}});
                    else {
                        if (progIt->second.bestPosition == 0 || finalPos < progIt->second.bestPosition) progIt->second.bestPosition = finalPos;
                        ++progIt->second.completions;
                    }
                    s.headline = std::format("TOURNAMENT COMPLETE! #{}  ({} vs {} PTS)  +${}",
                                             finalPos, m_activeSeries.playerPoints, m_activeSeries.rivalTopPoints, s.prizeEarned);
                    s.detail = std::format("All {} rounds completed! Damage {}%. Balance: ${}", totalRounds, dmgPct, m_cash);
                    m_activeSeries = {};
                } else {
                    s.headline = std::format("TOURNAMENT ROUND {}/{}  #{} (+{} PTS)",
                                             roundFinished, totalRounds, playerPos, earnedPts);
                    std::string const nextTid = CurrentTrackForEvent(*ev);
                    s.detail = std::format("Standings: YOU {} pts vs RIVAL {} pts  |  Next: {}  (Repair/Tune in Career Hub)",
                                           m_activeSeries.playerPoints, m_activeSeries.rivalTopPoints, Loc::TrackName(nextTid, nextTid));
                }
            } else {
                // 8 轮 Knockout 末位淘汰赛：末位直接淘汰，非末位晋级下一轮且参赛人数减 1
                int const fieldSz = std::max(2, m_activeSeries.remainingRacers);
                bool const eliminated = s.busted || (playerPos >= fieldSz);
                if (eliminated) {
                    s.headline = std::format("KNOCKED OUT IN ROUND {}/{}! (Finished #{}/{})",
                                             roundFinished, totalRounds, playerPos, fieldSz);
                    s.detail = std::format("Last place eliminated! Series reset. Damage {}%. Balance: ${}", dmgPct, m_cash);
                    m_activeSeries = {};
                } else {
                    ++m_activeSeries.roundIndex;
                    m_activeSeries.remainingRacers = std::max(2, m_activeSeries.remainingRacers - 1);
                    if (m_activeSeries.roundIndex >= totalRounds || playerPos == 1 && fieldSz <= 2) {
                        s.prizeEarned = ev->firstPrize;
                        m_cash += s.prizeEarned;
                        auto progIt = std::find_if(m_progress.begin(), m_progress.end(),
                                                   [&](auto const &kv) { return kv.first == ev->id; });
                        if (progIt == m_progress.end()) m_progress.push_back({ev->id, {1, 1}});
                        else { progIt->second.bestPosition = 1; ++progIt->second.completions; }
                        std::string bonusText;
                        if (!ev->stakeCarId.empty() && m_garage.size() < 12) {
                            OwnedCar reward{};
                            reward.uid = m_nextUid++;
                            reward.carId = ev->stakeCarId;
                            reward.wonByPinkSlip = true;
                            m_garage.push_back(reward);
                            auto const *spec = FindCatalogCar(ev->stakeCarId);
                            bonusText = std::format(" + BONUS CAR {}!", Loc::CarName(ev->stakeCarId, spec ? spec->name : ev->stakeCarId));
                        }
                        s.headline = std::format("8-ROUND KNOCKOUT CHAMPION! +${}{}", s.prizeEarned, bonusText);
                        s.detail = std::format("Survived all {} rounds undefeated! Balance: ${}", totalRounds, m_cash);
                        m_activeSeries = {};
                    } else {
                        int const roundBonus = 3000 * roundFinished;
                        m_cash += roundBonus;
                        s.prizeEarned = roundBonus;
                        s.headline = std::format("KNOCKOUT ROUND {}/{} SURVIVED! (#{}, +${})",
                                                 roundFinished, totalRounds, playerPos, roundBonus);
                        std::string const nextTid = CurrentTrackForEvent(*ev);
                        s.detail = std::format("{} cars left! Next track: {}  (Return to Career Hub to continue)",
                                               m_activeSeries.remainingRacers, Loc::TrackName(nextTid, nextTid));
                    }
                }
            }
            m_lastSettlement = s;
            Save();
            LOG(INFO) << "[Career] Series settled: " << s.headline << " | " << s.detail;
            return s;
        }

        // 奖金发放与奖杯记录
        if (ev && !s.busted) {
            if (playerPos == 1) s.prizeEarned = ev->firstPrize;
            else if (playerPos == 2) s.prizeEarned = ev->firstPrize / 2;
            else if (playerPos == 3) s.prizeEarned = ev->firstPrize / 4;
            m_cash += s.prizeEarned;

            auto progIt = std::find_if(m_progress.begin(), m_progress.end(),
                                       [&](auto const &kv) { return kv.first == ev->id; });
            if (progIt == m_progress.end()) {
                m_progress.push_back({ev->id, {playerPos, playerPos <= 3 ? 1 : 0}});
            } else {
                if (progIt->second.bestPosition == 0 || playerPos < progIt->second.bestPosition) {
                    progIt->second.bestPosition = playerPos;
                }
                if (playerPos <= 3) ++progIt->second.completions;
            }
        }

        // 孤注一掷（High Stakes Pink Slip）核心赌车结算！
        if (results.isHighStakes && ev && !ev->stakeCarId.empty()) {
            auto const *prizeSpec = FindCatalogCar(ev->stakeCarId);
            auto const *ownSpec = FindCatalogCar(activeCar.carId);
            if (wonFirst) {
                s.pinkSlipWon = true;
                s.pinkSlipCarName = Loc::CarName(ev->stakeCarId, prizeSpec ? prizeSpec->name : ev->stakeCarId);
                ++m_pinkSlipsWon;
                if (m_garage.size() < 12) {
                    OwnedCar trophyCar{};
                    trophyCar.uid = m_nextUid++;
                    trophyCar.carId = ev->stakeCarId;
                    trophyCar.colourIndex = 0;
                    trophyCar.upgradeLevel = 0;
                    trophyCar.damage = 0.f;
                    trophyCar.wonByPinkSlip = true;
                    m_garage.push_back(trophyCar);
                    m_selectedGarageIdx = static_cast<int>(m_garage.size()) - 1;
                } else {
                    int const cashBonus = prizeSpec ? prizeSpec->price : 50000;
                    m_cash += cashBonus;
                    s.prizeEarned += cashBonus;
                }
                s.headline = std::format("PINK SLIP VICTORY! WON {}", s.pinkSlipCarName);
                s.detail = std::format("Added {} to your garage + ${} prize! Cash: ${}", s.pinkSlipCarName, s.prizeEarned, m_cash);
            } else {
                s.pinkSlipLost = true;
                s.pinkSlipCarName = Loc::CarName(activeCar.carId, ownSpec ? ownSpec->name : activeCar.carId);
                ++m_pinkSlipsLost;
                if (m_garage.size() > 1) {
                    m_garage.erase(m_garage.begin() + m_selectedGarageIdx);
                    m_selectedGarageIdx = std::clamp(m_selectedGarageIdx, 0, static_cast<int>(m_garage.size()) - 1);
                    s.headline = std::format("HIGH STAKES LOST! FORFEITED {}", s.pinkSlipCarName);
                    s.detail = std::format("Opponent claimed your {}. Remaining cash: ${}", s.pinkSlipCarName, m_cash);
                } else {
                    // 破产保护：没收豪车并重置回基础入门车，保证生涯存档永不死锁
                    m_garage.clear();
                    _EnsureStarterCar();
                    m_cash = std::max(m_cash, 5000);
                    s.headline = std::format("HIGH STAKES LOST! {} SEIZED", s.pinkSlipCarName);
                    s.detail = std::format("Loaner BMW Z3 provided to rebuild career. Cash: ${}", m_cash);
                }
            }
        } else {
            int const dmgPct = static_cast<int>(std::lround(s.newDamage * 100.f));
            if (s.busted) {
                s.headline = std::format("BUSTED BY POLICE! FINES -${}", s.finesDeducted);
                s.detail = std::format("No prize awarded. Car damage {}%. Cash: ${}", dmgPct, m_cash);
            } else {
                s.headline = std::format("FINISHED #{}  PRIZE +${}", playerPos, s.prizeEarned);
                s.detail = std::format("Fines -${}  Car Damage {}%  Balance: ${}", s.finesDeducted, dmgPct, m_cash);
            }
        }

        m_lastSettlement = s;
        Save();
        LOG(INFO) << "[Career] Settled race: " << s.headline << " | " << s.detail;
        return s;
    }
} // namespace OpenNFS
