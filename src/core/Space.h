#pragma once
// SPDX-License-Identifier: MIT
//
// Positions for ULANA's spatial sound. The game gives world positions in metres (x east, y north, z up) and
// headings in radians (0 = north, clockwise). ULANA wants each character relative to a frame: metres, +X right,
// +Y up, +Z forward, measured from the player character's head.

#include <cmath>

namespace core
{
	struct Vec3
	{
		double x = 0, y = 0, z = 0;
	};

	inline Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline double Length(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

	// A world offset (metres) -> the frame facing a_heading.
	inline Vec3 ToFrame(const Vec3& a_d, double a_heading)
	{
		const double fx = std::sin(a_heading), fy = std::cos(a_heading);   // forward
		const double rx = std::cos(a_heading), ry = -std::sin(a_heading);  // right
		return { a_d.x * rx + a_d.y * ry, a_d.z, a_d.x * fx + a_d.y * fy };
	}
}
