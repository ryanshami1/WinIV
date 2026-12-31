// WinIV: small sums about places and directions, shared by everything that moves.
#pragma once
#include "anim.h"
#include <algorithm>
#include <cmath>

namespace iv {
constexpr float pi = 3.14159265f; inline Vec3 heading(float yaw) { return {-std::sin(yaw), std::cos(yaw), 0}; } inline float yawOf(Vec3 d) { return std::atan2(-d.x, d.y); } inline float half(float a) { return a - std::round(a / (2 * pi)) * 2 * pi; } inline float level(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y); } inline float apart(Vec3 a, Vec3 b) { return length(a - b); } inline float soon(float k) { return std::min(1.f, k); } inline Vec3 unit(Vec3 a) { return a * (1 / std::max(1e-9f, length(a))); }
inline float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); } /* the short way round */ inline float bend(float a, float b, float u) { return a + half(b - a) * u; }
} // namespace iv
