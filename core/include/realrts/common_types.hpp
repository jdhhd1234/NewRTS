#pragma once

#include <cmath>
#include <cstdint>
#include <limits>

namespace rts {

using UnitId = std::uint32_t;
inline constexpr UnitId kNoUnit = std::numeric_limits<UnitId>::max();

// 집단군 → 군단 → 사단 → 여단 → 대대 → 중대 (값이 작을수록 하위 제대)
enum class Echelon : std::uint8_t { Company = 0, Battalion, Brigade, Division, Corps, ArmyGroup };
inline constexpr int kEchelonCount = 6;

enum class Side : std::uint8_t { Blue = 0, Red = 1 };

enum class UnitFunction : std::uint8_t { Infantry = 0, Armor, Mechanized, Artillery };

struct Vec2d {
    double x = 0.0;
    double y = 0.0;
};

inline Vec2d operator+(Vec2d a, Vec2d b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2d operator-(Vec2d a, Vec2d b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2d operator*(Vec2d a, double s) { return {a.x * s, a.y * s}; }
inline double length(Vec2d v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline double distance(Vec2d a, Vec2d b) { return length(a - b); }

}  // namespace rts
