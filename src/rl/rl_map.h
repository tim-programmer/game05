#pragma once

#include <vector>
#include <string>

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

    dungeon_map(const dungeon_map&) = default;
    dungeon_map(dungeon_map&&) = default;
    dungeon_map& operator=(const dungeon_map&) = default;
    dungeon_map& operator=(dungeon_map&&) = default;
};

}
