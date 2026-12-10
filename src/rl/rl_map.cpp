#include <algorithm>
#include <cstdint>

#include "rl_map.h"
#include "../rng.h"

namespace rl {

    void dungeon_map::load(const std::string& filename)
    {
        (void) filename;
    }

    void dungeon_map::save(const std::string& filename) const
    {
        (void) filename;
    }

    void dungeon_map::castLight(int cx, int cy, int row, float start_slope, float end_slope, int rmin, int rmax, const int* transform)
    {
        if(start_slope < end_slope) {
            return;
        }

        const int xx = transform[0];
        const int xy = transform[1]; 
        const int yx = transform[2];
        const int yy = transform[3];

        const float radius_squared_min = static_cast<float>(rmin) * static_cast<float>(rmin);
        const float radius_squared_max = static_cast<float>(rmax) * static_cast<float>(rmax);

        for(int i = row; i <= rmax; ++i) {
            bool blocked = false;
            float newStartSlope = start_slope;

            for(int dx = -i, dy = -i; dx <= 0; ++dx) {
                const int X = cx + dx * xx + dy * xy;
                const int Y = cy + dx * yx + dy * yy;

                const float lSlope = (dx - 0.5) / (dy + 0.5);
                const float rSlope = (dx + 0.5) / (dy - 0.5);

                if(start_slope < rSlope) {
                    continue;
                }

                if(end_slope > lSlope) {
                    break;
                }

                if(X >= 0 && X < m_width && Y >= 0 && Y < m_height) {
                    const float dist_squared = dx * dx + dy * dy;
                    if (dist_squared <= radius_squared_max)
                        m_visible[Y * m_width + X] = true;
                    if(dist_squared <= radius_squared_min) {
                        m_visibilty[Y * m_width + X] = 1.0f;
                        m_map_data[Y * m_width + X] |= visited_bit; // mark as seen
                    } else if(dist_squared <= radius_squared_max) {
                        // Fade to fog rather than black, so the edge of sight is never darker than memory.
                        const float fade = (std::sqrt(dist_squared) - static_cast<float>(rmin))
                            / (static_cast<float>(rmax) - static_cast<float>(rmin));
                        m_visibilty[Y * m_width + X] = 1.0f - fade * (1.0f - fog_visibility);
                        m_map_data[Y * m_width + X] |= visited_bit; // mark as seen
                    }

                    // if(m_visibilty[Y * m_width + X] > 0.0f) {
                    //     spdlog::debug("{} {} is visible {}", X, Y, m_visibilty[Y * m_width + X]);
                    // }

                    if(blocked) {
                        if(isOpaque(X, Y)) {
                            newStartSlope = rSlope;
                            continue;
                        } else {
                            blocked = false;
                            start_slope = newStartSlope;
                        }
                    } else {
                        if(isOpaque(X, Y) && i < rmax) {
                            blocked = true;
                            castLight(cx, cy, i + 1, start_slope, lSlope, rmin, rmax, transform);
                            newStartSlope = rSlope;
                        }
                    }
                }
            }

            if(blocked) {
                break;
            }
        }
    }

    /// Compute visible tiles from the given origin (ox, oy) within the given range.
    /// Uses a simple shadow-casting algorithm to determine visibility.
    /// @param ox The x-coordinate of the origin.
    /// @param oy The y-coordinate of the origin.
    /// @param range_min Th range at which visibility starts to drop off.
    /// @param range_max The maximum range for visibility. i.e. the radius 
    ///  and past this point nothing is visible.
    void dungeon_map::computeVisibility(int ox, int oy, int range_min, int range_max)
    {
        // spdlog::debug("Compute visibility from {},{} range {}-{}", ox, oy, range_min, range_max);

         const int octant_transforms[8][4] = {
            {  1,  0,  0,  1 }, // Octant 0
            {  0,  1,  1,  0 }, // Octant 1
            { -1,  0,  0,  1 }, // Octant 2
            {  0, -1,  1,  0 }, // Octant 3
            { -1,  0,  0, -1 }, // Octant 4
            {  0, -1, -1,  0 }, // Octant 5
            {  1,  0,  0, -1 }, // Octant 6
            {  0,  1, -1,  0 }, // Octant 7
        };

        // Clear visibility map: 0.0f = never seen, fog_visibility = seen but not visible (fog-of-war)
        for(size_t i = 0; i < m_visibilty.size(); ++i) {
            // Check if tile has been seen (has the 0x10000000 bit set)
            if(m_map_data[i] & visited_bit) {
                m_visibilty[i] = fog_visibility;
            } else {
                m_visibilty[i] = 0.0f;  // Never seen
            }
        }

        std::fill(m_visible.begin(), m_visible.end(), false);
        const size_t origin = mapIndex(ox, oy);
        if (origin >= m_visible.size())
            return;
        m_visible[origin] = true;
        m_visibilty[origin] = 1.0f;
        for(int oct = 0; oct < 8; ++oct) {
            castLight(
                ox, oy, 
                1, 
                1.0f, 0.0f, 
                range_min, range_max,
                octant_transforms[oct]
            );
        }
    }

    bool dungeon_map::visibleFrom(const map_location& from, const map_location& to) const
    {
        // Bresenham's line algorithm to determine if 'to' is visible from 'from'.
        const int dx = std::abs(to.x - from.x);
        const int dy = std::abs(to.y - from.y);
        const int sx = (from.x < to.x) ? 1 : -1;
        const int sy = (from.y < to.y) ? 1 : -1;
        int x = from.x;
        int y = from.y;
        int err = dx - dy;

        while (true) {
            if(isOpaque(x, y)) {
                return false; // blocked
            }

            if(x == to.x && y == to.y) {
                break;
            }

            int e2 = 2 * err;
            if(e2 > -dy) {
                err -= dy;
                x += sx;
            }
            if(e2 < dx) {
                err += dx;
                y += sy;
            }
        }
        return true;
    }

    map_location dungeon_map::getMobSpawnPoint() const
    {
        if (m_map_data.empty() || m_width <= 0 || m_height <= 0)
            log_throw("Cannot find mob spawn point on an empty map.");

        const size_t count = m_map_data.size();
        const size_t maxAttempts = std::min<size_t>(count, 256);
        for (size_t attempt = 0; attempt < maxAttempts; ++attempt) {
            const size_t index = static_cast<size_t>(rng::randomize(0, static_cast<int64_t>(count - 1)));
            if ((m_map_data[index] & tile_bit_mask) == 0)
                return { static_cast<location_t>(index) % m_width, static_cast<location_t>(index) / m_width };
        }

        const size_t start = static_cast<size_t>(rng::randomize(0, static_cast<int64_t>(count - 1)));
        for (size_t step = 0; step < count; ++step) {
            const size_t index = (start + step) % count;
            if ((m_map_data[index] & tile_bit_mask) == 0)
                return { static_cast<location_t>(index) % m_width, static_cast<location_t>(index) / m_width };
        }

        log_throw("Map has no walkable tiles available for mob spawn.");
    }

    bool dungeon_map::isWithinRange(const map_location& center, const map_location& loc, int range) const
    {
        if (range < 0 || !isValid(center) || !isValid(loc))
            return false;
        const auto dx = static_cast<int64_t>(loc.x) - center.x;
        const auto dy = static_cast<int64_t>(loc.y) - center.y;
        return dx * dx + dy * dy <= static_cast<int64_t>(range) * range;
    }

}
