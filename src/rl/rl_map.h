#pragma once

#include <string>
#include <tuple>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "core_util.h"

namespace rl {

    typedef long location_t;

    struct map_location
    {
        map_location() = default;
        map_location(location_t x0, location_t y0) : x(x0), y(y0) {}
        location_t x{ 0 };
        location_t y{ 0 };
    };

    inline auto operator<=>(const map_location& lhs, const map_location& rhs) {
        if(auto cmp = lhs.x <=> rhs.x; cmp != 0) {
            return cmp;
        }
        return lhs.y <=> rhs.y;
    }
    
    inline bool operator<(const map_location& lhs, const map_location& rhs) {
        return (lhs.x < rhs.x) || (lhs.x == rhs.x && lhs.y < rhs.y);
    }

    struct map_render_info
    {
        map_render_info() = default;
        map_render_info(const glm::u8vec4& c, float dt) : end_color(c), flash_duration(dt) {}
        map_render_info(const glm::u8vec4& s, const glm::u8vec4& e, float dt) 
            : start_color(s)
            , end_color(e)
            , flash_duration(dt) 
        {}

        /// Color to render the tile. (active color)
        glm::u8vec4 color{ 255, 255, 255, 255 };

        /// When flashing, this is the start color.
        glm::u8vec4 start_color{ 255, 255, 255, 255 };
        /// When flashing, this is the end color.
        glm::u8vec4 end_color{ 255, 255, 255, 255 };
        /// This is the time for one flash cycle, in seconds.
        float flash_duration{ 0.0f };
        /// Whether this tile is currently highlighted for targeting.
        bool highlighted{ false };
    };

    inline bool operator==(const map_location& lhs, const map_location& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y;
    }
    inline bool operator!=(const map_location& lhs, const map_location& rhs) {
        return !operator==(lhs, rhs);
    }

    enum class tile_type : int {
        floor = 0,
        wall = 1,
        MAX = 2,
    };

    tile_type GetTileTypeByName(std::string_view name);

    class dungeon_map 
    {
    public:

        using iterator_value_t = std::tuple<int, int, int>;
        class const_iterator
        {
        public:
            const_iterator(const dungeon_map& map, size_t offset = 0) 
                : m_map(map)
                , m_it(map.getMapData().begin() + offset) 
                , m_x(offset % map.getWidth())
                , m_y(offset / map.getWidth())
            {
            }
            const_iterator operator++() 
            { 
                ++m_it; 
                if(++m_x >= m_map.getWidth()) {
                    m_x = 0; ++m_y;
                }
                return *this; 
            }
            bool operator!=(const const_iterator& other) const { return m_it != other.m_it; }
            const iterator_value_t operator*() const { return std::make_tuple(m_x, m_y, *m_it); }
        private:
            const dungeon_map& m_map;
            std::vector<int>::const_iterator m_it{ };
            int m_x{ 0 };
            int m_y{ 0 };
        };
        dungeon_map() = default;
        virtual ~dungeon_map() = default;
        void generate(const nlohmann::json& params, int w = 10, int h = 10);
        void generateArena(location_t w, location_t h);
        void load(const std::string& filename);
        void save(const std::string& filename) const;
        void dump() const;

        // Getters for map properties
        location_t getWidth() const { return m_width; }
        location_t getHeight() const { return m_height; }
        const std::vector<map_location>& getSpawnPoints() const { return m_spawn_points; }
        const std::vector<map_location>& getExitPoints() const { return m_exit_points; }
        const std::vector<int>& getMapData() const { return m_map_data; }
        const std::vector<float>& getVisibilityData() const { return m_visibilty; }

        bool isWithinRange(const map_location& center, const map_location& loc, int range) const;
        bool isValid(const map_location& loc) const {
            return mapIndex(loc) < m_render_info.size();
        }

        void setRenderInfo(const map_location& loc, map_render_info&& info) {
            const size_t index = mapIndex(loc);
            if(index >= m_render_info.size()) {
                log_throw("map location out of bounds");
            }
            m_render_info[index] = std::move(info);
        }
        const map_render_info& getRenderInfo(const map_location& loc) const {
            const size_t index = mapIndex(loc);
            if(index >= m_render_info.size()) {
                log_throw("map location out of bounds");
            }
            return m_render_info[index];
        }
        map_render_info& getRenderInfo(const map_location& loc) {
            const size_t index = mapIndex(loc);
            if(index >= m_render_info.size()) {
                log_throw("map location out of bounds");
            }
            return m_render_info[index];
        }
        void clearRenderInfo();

        map_location getMobSpawnPoint() const;

        const_iterator begin() const { return const_iterator(*this); };
        const_iterator end() const { return const_iterator(*this, m_map_data.size()); };

        bool isWalkable(int x, int y) const {
            const size_t index = mapIndex(x, y);
            return (index >= m_map_data.size()) ? false : (m_map_data[index] & 0xeffffffful) == 0;
        }
        bool isWalkable(const map_location& loc) const {
            const size_t index = mapIndex(loc);
            return (index >= m_map_data.size()) ? false : (m_map_data[index] & 0xeffffffful) == 0;
        }

        bool isVisible(const map_location& loc) const {
            const size_t index = mapIndex(loc);
            return (index >= m_visibilty.size()) ? false : m_visibilty[index] > 0.0f;
        }

        bool isOpaque(int x, int y) const {
            const size_t index = mapIndex(x, y);
            return (index >= m_map_data.size()) ? false : (m_map_data[index] & 0xeffffffful) != 0;
        }

        float visibility(int x, int y) const {
            const size_t index = mapIndex(x, y);
            return (index >= m_visibilty.size()) ? 0.0f : m_visibilty[index];
        }

        tile_type getTileType(int x, int y) const {
            const size_t index = mapIndex(x, y);
            if(index >= m_map_data.size()) {
                return tile_type::wall;
            }
            return (m_map_data[index] & 0xeffffffful) == 0 ? tile_type::floor : tile_type::wall;
        }

        void computeVisibility(int ox, int oy, int range_min, int range_max);
        bool visibleFrom(const map_location& from, const map_location& to) const;

        dungeon_map(const dungeon_map&) = default;
        dungeon_map(dungeon_map&&) = default;
        dungeon_map& operator=(const dungeon_map&) = default;
        dungeon_map& operator=(dungeon_map&&) = default;
    private:
        size_t mapIndex(const map_location& loc) const {
            return static_cast<size_t>(loc.x) + static_cast<size_t>(loc.y) * static_cast<size_t>(m_width);
        }
        size_t mapIndex(location_t x, location_t y) const {
            return static_cast<size_t>(x) + static_cast<size_t>(y) * static_cast<size_t>(m_width);
        }
        // Recursive light casting function for a single octant.
        void castLight(int cx, int cy, int row, float start_slope, float end_slope, int rmin, int rmax, const int* transform);
        // Map data, stored as a single vector for simplicity.
        std::vector<int> m_map_data; 
        /// Visibility data, 1.0 = visible, 0.0 = not visible
        /// Fractional values for partial visibility (e.g. fog of war)
        std::vector<float> m_visibilty;
        // Render info for each map cell.
        std::vector<map_render_info> m_render_info;
        // When we are flashing a cells, this is the time remaining for the flash.
        [[maybe_unused]] float m_flash_time{ 0.0f };
        // Width of the map.
        location_t m_width{ 0 };
        // Height of the map.
        location_t m_height{ 0 };
        // List of spawn locations in the map.
        std::vector<map_location> m_spawn_points{ };
        // List of exit locations in the map.
        std::vector<map_location> m_exit_points{ };
    };

}
