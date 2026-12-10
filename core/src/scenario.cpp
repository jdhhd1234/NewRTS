#include "realrts/scenario.hpp"

namespace rts {
namespace {

// 자식 제대 사이 간격 (m): 인덱스 = 부모 제대
constexpr std::array<double, kEchelonCount> kChildSpacing{0.0, 4'000.0, 12'000.0, 35'000.0, 100'000.0, 300'000.0};
constexpr std::int32_t kCompanySupply = 100;

const char* sideName(Side side) { return side == Side::Blue ? "Blue" : "Red"; }

std::string ordinal(int n)
{
    const int mod100 = n % 100;
    const char* suffix = "th";
    if (mod100 < 11 || mod100 > 13) {
        switch (n % 10) {
        case 1: suffix = "st"; break;
        case 2: suffix = "nd"; break;
        case 3: suffix = "rd"; break;
        default: break;
        }
    }
    return std::to_string(n) + suffix;
}

std::string roman(int n)
{
    static const std::array<std::pair<int, const char*>, 7> table{
        {{50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}}};
    std::string out;
    for (const auto& [value, text] : table) {
        while (n >= value) {
            out += text;
            n -= value;
        }
    }
    return out;
}

}  // namespace

bool ScenarioBuilder::build(const ScenarioConfig& config, const TerrainGrid* terrain, ScenarioResult& out,
                            std::string& error)
{
    builder_ = OrbatBuilder{};
    rows_.clear();
    rng_.seed(config.seed);
    terrain_ = terrain;
    config_ = &config;
    counters_ = {};

    addSubtree(kNoUnit, Echelon::ArmyGroup, Side::Blue, UnitFunction::Infantry, config.blueAnchor, 0);
    addSubtree(kNoUnit, Echelon::ArmyGroup, Side::Red, UnitFunction::Infantry, config.redAnchor, 0);

    if (!builder_.finalize(out.orbat, error)) {
        return false;
    }
    out.initialRows = std::move(rows_);
    rows_.clear();
    return true;
}

void ScenarioBuilder::addSubtree(UnitId parent, Echelon echelon, Side side, UnitFunction function, Vec2d center,
                                 int indexInParent)
{
    const bool company = echelon == Echelon::Company;
    const UnitId id = builder_.add(parent, echelon, side, function, makeName(echelon, side, indexInParent),
                                   company ? kCompanySupply : 0);
    if (company) {
        std::uniform_int_distribution<int> supply(60, kCompanySupply);
        ActiveRow row;
        row.unit = id;
        row.pos = placeOnLand(center, side == Side::Blue ? config_->blueAnchor : config_->redAnchor);
        row.target = row.pos;
        row.supply = supply(rng_);
        row.maxSupply = kCompanySupply;
        row.leafCount = 1;
        rows_.push_back(row);
        return;
    }

    const int count = config_->branching;
    const double spacing = kChildSpacing[static_cast<std::size_t>(echelon)];
    std::uniform_real_distribution<double> jitter(-0.2, 0.2);
    const auto childEchelon = static_cast<Echelon>(static_cast<int>(echelon) - 1);
    for (int k = 0; k < count; ++k) {
        // 전선(남북 방향)을 따라 배치하고 약간의 동서 편차를 준다.
        const double along = (k - (count - 1) * 0.5) * spacing;
        const Vec2d childCenter = center + Vec2d{jitter(rng_) * spacing, along + jitter(rng_) * spacing};
        UnitFunction childFunction = function;
        if (echelon == Echelon::Division) {
            constexpr std::array<UnitFunction, 3> brigadeTypes{UnitFunction::Infantry, UnitFunction::Armor,
                                                               UnitFunction::Mechanized};
            childFunction = brigadeTypes[static_cast<std::size_t>(k % 3)];
        } else if (echelon == Echelon::Brigade && k == count - 1 && count >= 3) {
            childFunction = UnitFunction::Artillery;
        }
        addSubtree(id, childEchelon, side, childFunction, childCenter, k);
    }
}

Vec2d ScenarioBuilder::placeOnLand(Vec2d desired, Vec2d anchor) const
{
    if (terrain_ == nullptr || !terrain_->loaded() || terrain_->isLand(desired)) {
        return desired;
    }
    for (int step = 1; step <= 20; ++step) {
        const Vec2d candidate = desired + (anchor - desired) * (step / 20.0);
        if (terrain_->isLand(candidate)) {
            return candidate;
        }
    }
    return anchor;
}

std::string ScenarioBuilder::makeName(Echelon echelon, Side side, int indexInParent)
{
    const int n = ++counters_[static_cast<std::size_t>(side)][static_cast<std::size_t>(echelon)];
    switch (echelon) {
    case Echelon::ArmyGroup: return std::string(sideName(side)) + " Army Group";
    case Echelon::Corps: return roman(n) + " Corps";
    case Echelon::Division: return ordinal(n) + " Division";
    case Echelon::Brigade: return ordinal(n) + " Brigade";
    case Echelon::Battalion: return ordinal(n) + " Battalion";
    case Echelon::Company: {
        const char letter = static_cast<char>('A' + indexInParent % 26);
        const int battalion = counters_[static_cast<std::size_t>(side)][static_cast<std::size_t>(Echelon::Battalion)];
        return std::string(1, letter) + " Co / " + std::to_string(battalion) + " Bn";
    }
    }
    return "Unit";
}

}  // namespace rts
