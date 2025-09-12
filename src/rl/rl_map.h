#pragma once

#include <string>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

namespace rl {

typedef long location_t;

struct map_location
{
    location_t x{ 0 };
    location_t y{ 0 };
};

class dungeon_map 
{
public:
    using iterator_value_t = std::tuple<int, int, int>;
    class const_iterator
    {
    public:
        const_iterator(const dungeon_map& map, size_t offset = 0) 
            : m_map(map)
            , m_it(map.get_map_data().begin() + offset) 
            , m_x(offset % map.get_width())
            , m_y(offset / map.get_width())
        {
        }
        const_iterator operator++() 
        { 
            ++m_it; 
            if(++m_x >= m_map.get_width()) {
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
    void generate(location_t w, location_t h, const nlohmann::json& params);
    void load(const std::string& filename);
    void save(const std::string& filename) const;
    void dump() const;

    // Getters for map properties
    location_t get_width() const { return width_; }
    location_t get_height() const { return height_; }
    const std::vector<map_location>& get_spawn_points() const { return spawn_points_; }
    const std::vector<map_location>& get_exit_points() const { return exit_points_; }
    const std::vector<int>& get_map_data() const { return map_data_; }

    const_iterator begin() const { return const_iterator(*this); };
    const_iterator end() const { return const_iterator(*this, map_data_.size()); };

    dungeon_map(const dungeon_map&) = default;
    dungeon_map(dungeon_map&&) = default;
    dungeon_map& operator=(const dungeon_map&) = default;
    dungeon_map& operator=(dungeon_map&&) = default;
private:
    // Map data, stored as a single vector for simplicity.
    std::vector<int> map_data_; 
    // Width of the map.
    location_t width_{ 0 };
    // Height of the map.
    location_t height_{ 0 };
    // List of spawn locations in the map.
    std::vector<map_location> spawn_points_{ };
    // List of exit locations in the map.
    std::vector<map_location> exit_points_{ };
};

}
