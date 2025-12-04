#include <algorithm>
#include <limits>
#include <queue>
#include <vector>

#include "rl_map.h"
#include "../rng.h"

#include <FastNoiseLite.h>

#define JC_VORONOI_IMPLEMENTATION
#include "jc_voronoi.h"
#define JC_VORONOI_CLIP_IMPLEMENTATION
#include "jc_voronoi_clip.h"

#include <spdlog/spdlog.h>

namespace rl {

    tile_type GetTileTypeByName(std::string_view name)
    {
        static const std::map<std::string, tile_type> tile_type_mapping{ 
            { "floor", tile_type::floor },
            { "wall", tile_type::wall },
        };
        const auto it = tile_type_mapping.find(std::string(name));
        if(it == tile_type_mapping.cend()) {
            log_throw("Unable to find a mapping for '{}' to a tile type.", name);
        }
        return it->second;
    }

    /// @brief  Represents a length, typedef'd to make it clear the usage.
    typedef long length_t;

    /// A simple rectangle holding two map locations. Both end points are stored inclusive.
    struct rect {
        map_location p1;
        map_location p2;
        explicit rect(location_t x, location_t y, length_t w, length_t h) : p1(x, y), p2(x + w - 1, y + h - 1) {}
        explicit rect(const map_location& xy1, const map_location& xy2) : p1(xy1), p2(xy2) {}
        length_t width() const { 
            if(p1.x > p2.x) {
                return p1.x - p2.x + 1;
            } else {
                return p2.x - p1.x + 1;
            }
        }
        length_t height() const { 
            if(p1.y > p2.y) {
                return p1.y - p2.y + 1;
            } else {
                return p2.y - p1.y + 1;
            }
        }
        map_location top_left() const {
            if(p1.x >= p2.x) {
                if(p1.y >= p2.y) {
                    return p1;
                } else {
                    return map_location(p1.x, p2.y);
                }
            } else {
                if(p2.y >= p1.y) {
                    return p2;
                } else {
                    return map_location(p2.x, p1.y);
                }
            }
        }
        map_location bottom_right() const {
            if(p1.x <= p2.x) {
                if(p1.y <= p2.y) {
                    return p1;
                } else {
                    return map_location(p2.x, p1.y);
                }
            } else {
                if(p2.y <= p1.y) {
                    return p2;
                } else {
                    return map_location(p1.x, p2.y);
                }
            }
        }
        void expand(location_t x, location_t y) {
            if(x < p1.x) {
                p1.x = x;
            }
            if(y < p1.y) {
                p1.y = y;
            }
            if(x > p2.x) {
                p2.x = x;
            }
            if(y > p2.y) {
                p2.y = y;
            }
        }
    };

    enum class Direction {
        NORTH,
        SOUTH,
        EAST,
        WEST,
        NORTH_EAST,
        NORTH_WEST,
        SOUTH_EAST,
        SOUTH_WEST,
    };

    void dump(const location_t width, const location_t height, const std::vector<int>& map_data)
    {
        for(location_t y = 0; y < height; ++y) {
            for(location_t x = 0; x < width; ++x) {
                const int p{ map_data[y * width + x] };
                const char sym{ p == -1 ? ' ' : p >= static_cast<int>('A') ? static_cast<char>(p) : p == 0 ? '.' : p == 2 ? '+' : '#' };
                fmt::print("{}", sym);
            }
            fmt::print("\n");
        }
    }

    // Helper: Carve a triangular room (roughly equilateral or isosceles)
    void carve_triangle_room(std::vector<int>& map_data, location_t w, location_t h, 
                             int cx, int cy, int size, int border)
    {
        // Pick random orientation: 0=up, 1=down, 2=left, 3=right
        const int orient = rng::randomize(0, 3);
        const int half = size / 2;
        
        for(int dy = -half; dy <= half; ++dy) {
            for(int dx = -half; dx <= half; ++dx) {
                bool inside = false;
                // Check if point is inside triangle based on orientation
                switch(orient) {
                    case 0: // Point up
                        inside = (std::abs(dx) <= half - std::abs(dy)) && dy <= 0;
                        break;
                    case 1: // Point down
                        inside = (std::abs(dx) <= half - std::abs(dy)) && dy >= 0;
                        break;
                    case 2: // Point left
                        inside = (std::abs(dy) <= half - std::abs(dx)) && dx <= 0;
                        break;
                    case 3: // Point right
                        inside = (std::abs(dy) <= half - std::abs(dx)) && dx >= 0;
                        break;
                }
                
                if(inside) {
                    const int x = cx + dx;
                    const int y = cy + dy;
                    if(x >= border && x < w - border && y >= border && y < h - border) {
                        map_data[y * w + x] = 0;
                    }
                }
            }
        }
    }

    // Helper: Carve a pentagonal (5-sided) room
    void carve_pentagon_room(std::vector<int>& map_data, location_t w, location_t h,
                             int cx, int cy, int size, int border)
    {
        // Approximate pentagon with 5 vertices evenly spaced around circle
        const float radius = size / 2.0f;
        const float angle_offset = rng::rand() * 2.0f * 3.14159f; // Random rotation
        
        for(int dy = -size/2; dy <= size/2; ++dy) {
            for(int dx = -size/2; dx <= size/2; ++dx) {
                // Check if point is inside pentagon using angle method
                const float angle = std::atan2(dy, dx) - angle_offset;
                const float normalized_angle = std::fmod(angle + 2.0f * 3.14159f, 2.0f * 3.14159f);
                const int segment = static_cast<int>(normalized_angle / (2.0f * 3.14159f / 5.0f));
                const float segment_angle = segment * 2.0f * 3.14159f / 5.0f + angle_offset;
                
                // Distance from center along this angle
                const float dist = std::sqrt(dx * dx + dy * dy);
                // Pentagon has flat sides - approximate with slightly smaller radius in certain angles
                const float segment_mid = segment_angle + 3.14159f / 5.0f;
                const float angle_diff = std::abs(std::atan2(dy, dx) - segment_mid);
                const float effective_radius = radius * (0.9f + 0.1f * std::cos(angle_diff * 5.0f));
                
                if(dist <= effective_radius) {
                    const int x = cx + dx;
                    const int y = cy + dy;
                    if(x >= border && x < w - border && y >= border && y < h - border) {
                        map_data[y * w + x] = 0;
                    }
                }
            }
        }
    }

    // Helper: Carve a blob-shaped room using multiple overlapping circles
    void carve_blob_room(std::vector<int>& map_data, location_t w, location_t h,
                        int cx, int cy, int size, int border)
    {
        // Create blob with 3-5 overlapping circles
        const int num_circles = rng::randomize(3, 5);
        const int base_radius = size / 3;
        
        for(int i = 0; i < num_circles; ++i) {
            const float angle = (i / static_cast<float>(num_circles)) * 2.0f * 3.14159f + rng::rand() * 0.5f;
            const int offset_dist = rng::randomize(size / 6, size / 3);
            const int circle_cx = cx + static_cast<int>(std::cos(angle) * offset_dist);
            const int circle_cy = cy + static_cast<int>(std::sin(angle) * offset_dist);
            const int circle_radius = base_radius + rng::randomize(-base_radius/3, base_radius/2);
            
            // Draw filled circle
            for(int dy = -circle_radius; dy <= circle_radius; ++dy) {
                for(int dx = -circle_radius; dx <= circle_radius; ++dx) {
                    if(dx * dx + dy * dy <= circle_radius * circle_radius) {
                        const int x = circle_cx + dx;
                        const int y = circle_cy + dy;
                        if(x >= border && x < w - border && y >= border && y < h - border) {
                            map_data[y * w + x] = 0;
                        }
                    }
                }
            }
        }
    }

    // Helper: Connect rooms using spanning tree with optional loops
    // Room template: struct with cx(), cy() methods returning center coordinates
    template<typename Room>
    void connect_rooms_mst(const std::vector<Room>& rooms, location_t w, location_t h, int border, 
                           std::vector<int>& map_data, float loop_chance)
    {
        if(rooms.size() < 2) return;

        // Build edges with Manhattan distances
        struct Edge { size_t a, b; int dist; };
        std::vector<Edge> edges;
        for(size_t i = 0; i < rooms.size(); ++i) {
            for(size_t j = i+1; j < rooms.size(); ++j) {
                int dx = std::abs(rooms[i].cx() - rooms[j].cx());
                int dy = std::abs(rooms[i].cy() - rooms[j].cy());
                edges.push_back({i, j, dx + dy});
            }
        }

        // Sort edges by distance
        std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b){ return a.dist < b.dist; });

        // Kruskal's MST using union-find
        std::vector<size_t> parent(rooms.size());
        for(size_t i = 0; i < rooms.size(); ++i) parent[i] = i;
        
        auto find = [&](size_t x) -> size_t {
            size_t root = x;
            while(parent[root] != root) root = parent[root];
            // Path compression
            while(parent[x] != root) {
                size_t next = parent[x];
                parent[x] = root;
                x = next;
            }
            return root;
        };

        std::vector<Edge> mst_edges;
        std::vector<Edge> extra_edges;
        
        for(const auto& e : edges) {
            size_t root_a = find(e.a);
            size_t root_b = find(e.b);
            if(root_a != root_b) {
                parent[root_a] = root_b;
                mst_edges.push_back(e);
            } else {
                extra_edges.push_back(e);
            }
        }

        // Carve MST corridors
        auto carve_corridor = [&](int x1, int y1, int x2, int y2) {
            int x = x1, y = y1;
            while(x != x2) {
                if(x >= border && x < w - border && y >= border && y < h - border) 
                    map_data[y * w + x] = 0;
                x += (x2 > x) ? 1 : -1;
            }
            while(y != y2) {
                if(x >= border && x < w - border && y >= border && y < h - border) 
                    map_data[y * w + x] = 0;
                y += (y2 > y) ? 1 : -1;
            }
        };

        for(const auto& e : mst_edges) {
            carve_corridor(rooms[e.a].cx(), rooms[e.a].cy(), rooms[e.b].cx(), rooms[e.b].cy());
        }

        // Add random loops from remaining edges
        for(const auto& e : extra_edges) {
            if(rng::rand() < loop_chance) {
                carve_corridor(rooms[e.a].cx(), rooms[e.a].cy(), rooms[e.b].cx(), rooms[e.b].cy());
            }
        }
    }

    // BSP-based room generator
    void bsp_rooms(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const int border = params.value("border", 1);
        const int min_leaf = params.value("min_leaf", 16);
        const int max_leaf = params.value("max_leaf", 64);
        const int room_inset = params.value("room_inset", 1);
        const std::string connection_mode = params.value("connection_mode", "sequential");
        const float loop_chance = params.value("loop_chance", 0.15f);
        const float shape_chance = params.value("shape_chance", 0.0f);

        struct Leaf { int x, y, w, h; int cx() const { return x + w/2; } int cy() const { return y + h/2; } };
        std::vector<Leaf> leaves;

        // Start with a single leaf covering interior (respect border)
        Leaf root{ border, border, static_cast<int>(w - 2*border), static_cast<int>(h - 2*border) };
        if(root.w <= 0 || root.h <= 0) return;
        leaves.push_back(root);

        auto can_split = [&](const Leaf& L){ return L.w >= max_leaf || L.h >= max_leaf; };
        auto split_once = [&](Leaf L){
            // Determine which orientations are valid given min_leaf
            const bool can_vert = (L.w >= 2 * min_leaf);
            const bool can_horz = (L.h >= 2 * min_leaf);

            // Choose orientation preferring the larger dimension, but only among valid options
            bool split_vert = false;
            if(can_vert && can_horz) {
                if(L.w > L.h) split_vert = true; 
                else if(L.h > L.w) split_vert = false; 
                else split_vert = rng::rand() < 0.5f;
            } else if(can_vert) {
                split_vert = true;
            } else if(can_horz) {
                split_vert = false;
            } else {
                // No valid split
                return std::vector<Leaf>{ L };
            }

            if(split_vert) {
                const int split_min = min_leaf;
                const int split_max = std::max(min_leaf + 1, L.w - min_leaf);
                int split = (split_min < split_max) ? rng::randomize(split_min, split_max) : split_min;
                const int clamp_high = std::max(min_leaf, L.w - min_leaf);
                split = std::clamp(split, min_leaf, clamp_high);
                Leaf A{ L.x, L.y, split, L.h };
                Leaf B{ L.x + split, L.y, L.w - split, L.h };
                return std::vector<Leaf>{A,B};
            } else {
                const int split_min = min_leaf;
                const int split_max = std::max(min_leaf + 1, L.h - min_leaf);
                int split = (split_min < split_max) ? rng::randomize(split_min, split_max) : split_min;
                const int clamp_high = std::max(min_leaf, L.h - min_leaf);
                split = std::clamp(split, min_leaf, clamp_high);
                Leaf A{ L.x, L.y, L.w, split };
                Leaf B{ L.x, L.y + split, L.w, L.h - split };
                return std::vector<Leaf>{A,B};
            }
        };

        // Recursively split oversized leaves
        for(size_t i = 0; i < leaves.size(); ++i) {
            if(can_split(leaves[i])) {
                auto children = split_once(leaves[i]);
                // replace current leaf with children
                leaves.erase(leaves.begin() + i);
                leaves.insert(leaves.begin() + i, children.begin(), children.end());
                // reprocess at same index
                --i;
            }
        }

        // Carve rooms in each leaf
        std::vector<Leaf> rooms;
        auto clamp_room = [&](const Leaf& L){
            const int avail_w = L.w - 2*room_inset;
            const int avail_h = L.h - 2*room_inset;
            if(avail_w < 3 || avail_h < 3) return Leaf{0,0,0,0};
            const int rw_low = std::max(3, avail_w / 2);
            const int rw_high = std::max(rw_low + 1, avail_w);
            const int rh_low = std::max(3, avail_h / 2);
            const int rh_high = std::max(rh_low + 1, avail_h);
            const int rw = (rw_low < rw_high) ? rng::randomize(rw_low, rw_high) : rw_low;
            const int rh = (rh_low < rh_high) ? rng::randomize(rh_low, rh_high) : rh_low;
            const int rx_low = L.x + room_inset;
            const int rx_high = L.x + L.w - room_inset - rw;
            const int ry_low = L.y + room_inset;
            const int ry_high = L.y + L.h - room_inset - rh;
            if(rx_high < rx_low || ry_high < ry_low) return Leaf{0,0,0,0};
            const int rx = (rx_low < rx_high) ? rng::randomize(rx_low, rx_high) : rx_low;
            const int ry = (ry_low < ry_high) ? rng::randomize(ry_low, ry_high) : ry_low;
            return Leaf{ rx, ry, rw, rh };
        };

        std::fill(map_data.begin(), map_data.end(), 1);
        for(const auto& L : leaves) {
            auto R = clamp_room(L);
            if(R.w <= 0 || R.h <= 0) continue;
            rooms.push_back(R);
            
            // Decide room shape based on shape_chance
            if(rng::rand() < shape_chance) {
                // Pick irregular shape: 0=triangle, 1=pentagon, 2=blob
                const int shape_type = rng::randomize(0, 2);
                const int size = std::max(R.w, R.h);
                switch(shape_type) {
                    case 0:
                        carve_triangle_room(map_data, w, h, R.cx(), R.cy(), size, border);
                        break;
                    case 1:
                        carve_pentagon_room(map_data, w, h, R.cx(), R.cy(), size, border);
                        break;
                    case 2:
                        carve_blob_room(map_data, w, h, R.cx(), R.cy(), size, border);
                        break;
                }
            } else {
                // Standard rectangular room
                for(int y = R.y; y < R.y + R.h; ++y) {
                    for(int x = R.x; x < R.x + R.w; ++x) {
                        map_data[y * w + x] = 0;
                    }
                }
            }
        }

        // Connect rooms based on connection mode
        if(connection_mode == "sequential" && rooms.size() >= 2) {
            // Sort by center to create simple chain
            std::sort(rooms.begin(), rooms.end(), [](const Leaf& a, const Leaf& b){ return a.cx() < b.cx(); });
            for(size_t i = 1; i < rooms.size(); ++i) {
                const Leaf& A = rooms[i-1];
                const Leaf& B = rooms[i];
                int x = A.cx();
                int y = A.cy();
                while(x != B.cx()) {
                    if(x >= border && x < w - border && y >= border && y < h - border) map_data[y * w + x] = 0;
                    x += (B.cx() > x) ? 1 : -1;
                }
                while(y != B.cy()) {
                    if(x >= border && x < w - border && y >= border && y < h - border) map_data[y * w + x] = 0;
                    y += (B.cy() > y) ? 1 : -1;
                }
            }
        } else if(connection_mode == "mst_loops") {
            connect_rooms_mst(rooms, w, h, border, map_data, loop_chance);
        }
    }

    // Simple random rooms algorithm: place rectangular rooms and connect them
    void rooms_boxes(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const location_t border{ params.value("border", 1) };
        const int room_count = params.value("room_count", 12);
        const int min_w = params.value("min_width", 4);
        const int max_w = params.value("max_width", 12);
        const int min_h = params.value("min_height", 4);
        const int max_h = params.value("max_height", 12);
        const std::string connection_mode = params.value("connection_mode", "sequential");
        const float loop_chance = params.value("loop_chance", 0.15f);
        const float shape_chance = params.value("shape_chance", 0.0f);

        struct Room { int x, y, w, h; int cx() const { return x + w/2; } int cy() const { return y + h/2; } };
        std::vector<Room> rooms;

        // Start with all walls
        std::fill(map_data.begin(), map_data.end(), 1);

        auto carve_room = [&](const Room& r){
            const int x0 = std::max<int>(border, r.x);
            const int y0 = std::max<int>(border, r.y);
            const int x1 = std::min<int>(static_cast<int>(w - border), r.x + r.w);
            const int y1 = std::min<int>(static_cast<int>(h - border), r.y + r.h);
            for(int y = y0; y < y1; ++y) {
                for(int x = x0; x < x1; ++x) {
                    map_data[y * w + x] = 0;
                }
            }
        };

        auto intersects = [&](const Room& a, const Room& b){
            return !(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
        };

        // Compute available interior size (excluding border)
        const location_t avail_w_l = w - 2 * border;
        const location_t avail_h_l = h - 2 * border;
        const int avail_w = std::max<int>(static_cast<int>(avail_w_l), 1);
        const int avail_h = std::max<int>(static_cast<int>(avail_h_l), 1);
        // Clamp requested room sizes to available extents
        const int max_w_eff = std::min<int>(max_w, avail_w);
        const int max_h_eff = std::min<int>(max_h, avail_h);
        const int min_w_eff = std::min<int>(min_w, max_w_eff);
        const int min_h_eff = std::min<int>(min_h, max_h_eff);
        if(max_w_eff <= 0 || max_h_eff <= 0) {
            return; // nothing to place
        }

        // Place rooms, try avoiding overlaps with simple retries
        int attempts = room_count * 10;
        while((int)rooms.size() < room_count && attempts-- > 0) {
            Room r;
            r.w = rng::randomize(min_w_eff, max_w_eff);
            r.h = rng::randomize(min_h_eff, max_h_eff);
            const int x_max = static_cast<int>(w - border - r.w);
            const int y_max = static_cast<int>(h - border - r.h);
            if(x_max < static_cast<int>(border) || y_max < static_cast<int>(border)) {
                continue; // room doesn't fit with current size
            }
            r.x = rng::randomize(static_cast<int>(border), x_max);
            r.y = rng::randomize(static_cast<int>(border), y_max);
            bool ok = true;
            for(const auto& o : rooms) {
                // Add small spacing by expanding existing rooms by 1
                Room e = o; 
                e.x -= 1; 
                e.y -= 1; 
                e.w += 2; 
                e.h += 2;
                
                if(intersects(r, e)) {
                    ok = false; 
                    break;
                }
            }
            if(ok) {
                // Decide room shape based on shape_chance
                if(rng::rand() < shape_chance) {
                    // Pick irregular shape: 0=triangle, 1=pentagon, 2=blob
                    const int shape_type = rng::randomize(0, 2);
                    const int size = std::max(r.w, r.h);
                    switch(shape_type) {
                        case 0:
                            carve_triangle_room(map_data, w, h, r.cx(), r.cy(), size, border);
                            break;
                        case 1:
                            carve_pentagon_room(map_data, w, h, r.cx(), r.cy(), size, border);
                            break;
                        case 2:
                            carve_blob_room(map_data, w, h, r.cx(), r.cy(), size, border);
                            break;
                    }
                } else {
                    // Standard rectangular room
                    carve_room(r);
                }
                rooms.push_back(r);
            }
        }

        // Connect rooms based on connection mode
        if(connection_mode == "sequential" && rooms.size() >= 2) {
            // Sort by center x to create reasonable corridor sequence
            std::sort(rooms.begin(), rooms.end(), [](const Room& a, const Room& b){ return a.cx() < b.cx(); });
            for(size_t i = 1; i < rooms.size(); ++i) {
                const Room& a = rooms[i-1];
                const Room& b = rooms[i];
                int x = a.cx();
                int y = a.cy();
                // Tunnel horizontally
                while(x != b.cx()) {
                    if(x >= border && x < w - border && y >= border && y < h - border) map_data[y * w + x] = 0;
                    x += (b.cx() > x) ? 1 : -1;
                }
                // Then vertically
                while(y != b.cy()) {
                    if(x >= border && x < w - border && y >= border && y < h - border) map_data[y * w + x] = 0;
                    y += (b.cy() > y) ? 1 : -1;
                }
            }
        } else if(connection_mode == "mst_loops") {
            connect_rooms_mst(rooms, w, h, border, map_data, loop_chance);
        }
    }

    map_location flood_fill(location_t x0, location_t y0, location_t w, location_t h, std::vector<int>& map_data, int to, std::function<bool(location_t, location_t, const std::vector<int>&)> fn)
    {
        // (void) h;
        // if(!fn(x0, y0, map_data)) {
        //     return;
        // }

        // std::queue<std::pair<map_location, map_location>> q;
        // q.emplace(std::make_pair(map_location(x0, y0), map_location(x0, 1)));
        // q.emplace(std::make_pair(map_location(x0, y0 - 1), map_location(x0, -1)));
        // while(!q.empty()) {
        //     std::pair<map_location, map_location>& front = q.front();
        //     q.pop();
        //     location_t x = front.first.x;
        //     location_t dy = front.second.y;
        //     if(fn(x, front.first.y, map_data)) {
        //         while(fn(x - 1, front.first.y, map_data)) {
        //             map_data[x - 1 + front.first.y * w] = to;
        //             --x;
        //             if(x < front.first.x) {
        //                 q.emplace(std::make_pair(map_location(x, front.first.y - dy), map_location(front.first.x, -dy)));
        //             }
        //         }
        //     }
        //     while(front.first.x < front.second.x) {
        //         while(fn(front.first.x, front.first.y, map_data)) {
        //             map_data[front.first.x + front.first.y * w] = to;
        //             ++front.first.x;
        //         }
        //         if(front.first.x > x) {
        //             q.emplace(std::make_pair(map_location(x, front.first.y + front.second.y), map_location(front.first.x - 1, front.second.y)));
        //         }
        //         if(front.first.x - 1 > front.second.x) {
        //             q.emplace(std::make_pair(map_location(front.second.x + 1, front.first.y - front.second.y), map_location(front.first.x - 1, -front.second.y)));
        //         }
        //         ++front.first.x;
        //         while(front.first.x < front.second.x && !fn(front.first.x, front.first.y, map_data)) {
        //             ++x;
        //         }
        //         x = front.first.x;
        //     }
        // }

        // Track tiles and compute centroid
        location_t sum_x = 0;
        location_t sum_y = 0;
        size_t count = 0;

        // Basic flood fill
        std::queue<map_location> q;
        q.emplace(x0, y0);
        while(!q.empty()) {
            map_location front = q.front();
            q.pop();
            if(fn(front.x, front.y, map_data)) {
                map_data[front.x + front.y * w] = to;
                sum_x += front.x;
                sum_y += front.y;
                ++count;
                if(front.x - 1 > 0) {
                    q.emplace(front.x - 1, front.y);
                }
                if(front.x + 1 < static_cast<long>(w)) {
                    q.emplace(front.x + 1, front.y);
                }
                if(front.y - 1 > 0) {
                    q.emplace(front.x, front.y - 1);
                }
                if(front.y + 1 < static_cast<long>(h)) {
                    q.emplace(front.x, front.y + 1);
                }
            }
        }

        // Return centroid of the region
        return count == 0 ? map_location(0, 0) : map_location(sum_x / count, sum_y / count);
    }

    int neighbour(location_t x, location_t y, location_t w, location_t h, Direction dir)
    {
        switch(dir) {
            case Direction::NORTH:
                return y > 0 ? x + (y - 1) * w : -1;
            case Direction::SOUTH:
                return y < h - 1 ? x + (y + 1) * w : -1;
            case Direction::EAST:
                return x < w - 1 ? (x + 1) + y * w : -1;
            case Direction::WEST:
                return x > 0 ? (x - 1) + y * w : -1;
            case Direction::NORTH_EAST:
                return (x < w - 1 && y > 0) ? (x + 1) + (y - 1) * w : -1;
            case Direction::NORTH_WEST:
                return (x > 0 && y > 0) ? (x - 1) + (y - 1) * w : -1;
            case Direction::SOUTH_EAST:
                return (x < w - 1 && y < h - 1) ? (x + 1) + (y + 1) * w : -1;
            case Direction::SOUTH_WEST:
                return (x > 0 && y < h - 1) ? (x - 1) + (y + 1) * w : -1;
            default:
                return -1; // Unsupported direction
        }
    }

    void random_walk(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        // Fixed: Use divisor instead of multiplier to get reasonable walk counts
        // walk_scale: higher = fewer walks (e.g., 20 = 1/20th of map area)
        // walk_length_scale: higher = shorter walks (e.g., 100 = 1/100th of map area)
        const float walk_scale = params.value("walk_scale", 20.f);
        const float walk_length_scale = params.value("walk_length_scale", 100.f);
        const location_t border{ params.value("border", 1) };

        const size_t walks = walk_scale > 0.0f ? static_cast<size_t>((w * h) / walk_scale) : 1;
        const size_t walk_length = walk_length_scale > 0.0f ? static_cast<size_t>((w * h) / walk_length_scale) : 10;

        // Static directions to avoid repeated allocations
        static const std::vector<map_location> directions{
            { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
        };

        for(size_t n = 0; n < walks; ++n) {
            location_t x = rng::randomize(border, w - border - 1);
            location_t y = rng::randomize(border, h - border - 1);

            size_t path = 0;
            int last_dir = -1; // Track last direction for momentum
            
            while(path < walk_length) {
                // Add directional momentum (30% chance to continue in same direction)
                int dir;
                if(last_dir >= 0 && rng::rand() < 0.3f) {
                    dir = last_dir;
                } else {
                    dir = rng::randomize(0, static_cast<int>(directions.size()) - 1);
                }

                location_t next_x = x + directions[dir].x;
                location_t next_y = y + directions[dir].y;

                // Continue walking instead of breaking on border hit
                if(next_x < border || next_x >= w - border || next_y < border || next_y >= h - border) {
                    // Pick a new random direction and try again
                    last_dir = -1;
                    continue;
                }

                // Conditional write - avoid redundant operations
                const location_t idx = next_y * w + next_x;
                if(map_data[idx] != 0) {
                    map_data[idx] = 0; // Mark as walkable
                }
                
                x = next_x;
                y = next_y;
                last_dir = dir;

                ++path;
            }
        }
    }

    void random_walk_bounded(std::vector<int>& map_data, int min_x, int max_x, int min_y, int max_y, int must_match_sym, location_t w, const nlohmann::json& params)
    {
        const size_t walk_length = params.value("walk_length", 100);
        const int walks = params.value("walks", 15);
        for(int n = 0; n != walks; ++n) {
            location_t x = rng::randomize(min_x, max_x);
            location_t y = rng::randomize(min_y, max_y);

            size_t path = 1;
            std::vector<map_location> directions{
                { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
            };

            while(path < walk_length) {
                const auto dir = rng::randomize(0, directions.size() - 1);

                location_t next_x = x + directions[dir].x;
                location_t next_y = y + directions[dir].y;

                if(next_x < static_cast<location_t>(min_x) || next_x >= static_cast<location_t>(max_x) || next_y < static_cast<location_t>(min_y) || next_y >= static_cast<location_t>(max_y)) {
                    break;
                }
                location_t loc = next_x + next_y * w;
                if(params.value("symbol_match", true)) {
                    if(map_data[loc] != must_match_sym && map_data[loc] != 0) {
                        break;
                    }
                }

                map_data[loc] = 0; // Mark as walkable
                x = next_x;
                y = next_y;

                ++path;
            }
        }
    }

    static void relax_points(const jcv_diagram* diagram, std::vector<jcv_point>& points)
    {
        const jcv_site* sites = jcv_diagram_get_sites(diagram);
        for(int i = 0; i < diagram->numsites; ++i)
        {
            const jcv_site* site = &sites[i];
            jcv_point sum = site->p;
            int count = 1;

            const jcv_graphedge* edge = site->edges;

            while( edge )
            {
                sum.x += edge->pos[0].x;
                sum.y += edge->pos[0].y;
                ++count;
                edge = edge->next;
            }

            points[site->index].x = sum.x / (jcv_real) count;
            points[site->index].y = sum.y / (jcv_real) count;
        }
    }

    // http://members.chello.at/~easyfilter/bresenham.html
    static void draw_line(std::vector<int>& map_data, int x0, int y0, int x1, int y1, int width, int height)
    {
        (void) height;
        int dx =  abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy, e2; // error value e_xy

        for(;;)
        {  // loop
            if(map_data[x0 + y0 * width] >= 1) {
                map_data[x0 + y0 * width] = 0;
            }
            if(y0 - 1 > 0 && map_data[x0 + (y0 - 1) * width] >= 1) {
                map_data[x0 + (y0 - 1) * width] = 0;
            }
            if(x0 - 1 > 0 && map_data[x0 - 1 + y0 * width] >= 1) {
                map_data[x0 - 1 + y0* width] = 0;
            }
            if(x0 == x1 && y0 == y1) break;
            e2 = 2 * err;
            if(e2 >= dy) { err += dy; x0 += sx; } // e_xy+e_x > 0
            if(e2 <= dx) { err += dx; y0 += sy; } // e_xy+e_y < 0
        }
    }

    jcv_real triangle_area(const jcv_point& a, const jcv_point& b, const jcv_point& c)
    {
        return std::abs((a.x * (b.y - c.y) + b.x * (c.y - a.y) - c.x * (a.y - b.y)) / static_cast<jcv_real>(2.0));
    }

    // bool point_inside_triangle(const jcv_point& p, const jcv_point& a, const jcv_point& b, const jcv_point& c)
    // {
    //     const jcv_real A  = triangle_area(a, b, c);
    //     const jcv_real A1 = triangle_area(p ,b, c);
    //     const jcv_real A2 = triangle_area(a ,p, c);
    //     const jcv_real A3 = triangle_area(a ,b, p);
    //     return core::are_equal(A, A1 + A2 + A3);
    // }

    // http://fgiesen.wordpress.com/2013/02/08/triangle-rasterization-in-practice/
    static inline int orient2d(const jcv_point& a, const jcv_point& b, const jcv_point& c)
    {
        return ((int)b.x - (int)a.x)*((int)c.y - (int)a.y) - ((int)b.y - (int)a.y)*((int)c.x - (int)a.x);
    }

    static inline int min2(int a, int b)
    {
        return (a < b) ? a : b;
    }

    static inline int max2(int a, int b)
    {
        return (a > b) ? a : b;
    }

    static inline int min3(int a, int b, int c)
    {
        return min2(a, min2(b, c));
    }
    static inline int max3(int a, int b, int c)
    {
        return max2(a, max2(b, c));
    }

    static void draw_triangle(const jcv_point& v0, const jcv_point& v1, const jcv_point& v2, std::vector<int>& map_data, location_t width, location_t height, int replace)
    {
        int area = orient2d(v0, v1, v2);
        if(area == 0) {
            return;
        }

        // Compute triangle bounding box
        int minX = min3((int)v0.x, (int)v1.x, (int)v2.x);
        int minY = min3((int)v0.y, (int)v1.y, (int)v2.y);
        int maxX = max3((int)v0.x, (int)v1.x, (int)v2.x);
        int maxY = max3((int)v0.y, (int)v1.y, (int)v2.y);

        // Clip against screen bounds
        minX = max2(minX, 0);
        minY = max2(minY, 0);
        maxX = min2(maxX, width - 1);
        maxY = min2(maxY, height - 1);

        // Rasterize
        jcv_point p;
        for(p.y = (jcv_real)minY; p.y <= (jcv_real)maxY; p.y++) {
            for(p.x = (jcv_real)minX; p.x <= (jcv_real)maxX; p.x++) {
                // Determine barycentric coordinates
                int w0 = orient2d(v1, v2, p);
                int w1 = orient2d(v2, v0, p);
                int w2 = orient2d(v0, v1, p);

                // If p is on or inside all edges, render pixel.
                if(w0 >= 0 && w1 >= 0 && w2 >= 0)
                {
                    map_data[(int)p.x + (int)p.y * width] = replace;
                }
            }
        }
    }

    bool neighbour_match(const std::vector<int>& map_data, int x, int y, location_t w, location_t h, int symbol)
    {
        int n;
        if((n = neighbour(x, y, w, h, Direction::NORTH)) != -1 && map_data[n] == symbol) {
            if((n = neighbour(x, y, w, h, Direction::SOUTH)) != -1 && map_data[n] == symbol) {
                if((n = neighbour(x, y, w, h, Direction::EAST)) != -1 && map_data[n] == symbol) {
                    if((n = neighbour(x, y, w, h, Direction::WEST)) != -1 && map_data[n] == symbol) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void connect_areas(location_t border, location_t w, location_t h, std::vector<int>& map_data)
    {
        std::vector<map_location> region_centroids;
        // Find unconnected regions and collect their centroids
        // Start by flood filling floor tiles with different colors.
        int region_id = 1000;
        for(location_t y = border; y != h - border; ++y) {
            for(location_t x = border; x != w - border; ++x) {
                if(map_data[x + y * w] == 0) {
                    map_location centroid = flood_fill(x, y, w, h, map_data, region_id, [w](location_t x, location_t y, const std::vector<int>& map_data){ return map_data[x + y * w] == 0; });
                    region_centroids.push_back(centroid);
                    ++region_id;
                }
            }
        }

        // Connect regions using MST if we have 2 or more regions
        if(region_centroids.size() >= 2) {
            // Build edge list with distances between all region pairs
            struct Edge {
                size_t from, to;
                int distance;
                bool operator<(const Edge& other) const { return distance < other.distance; }
            };
            std::vector<Edge> edges;
            edges.reserve(region_centroids.size() * (region_centroids.size() - 1) / 2);

            for(size_t i = 0; i < region_centroids.size(); ++i) {
                for(size_t j = i + 1; j < region_centroids.size(); ++j) {
                    const auto& a = region_centroids[i];
                    const auto& b = region_centroids[j];
                    int dist = std::abs(a.x - b.x) + std::abs(a.y - b.y);
                    edges.push_back({i, j, dist});
                }
            }

            // Sort edges by distance (Kruskal's algorithm)
            std::sort(edges.begin(), edges.end());

            // Union-Find for MST
            std::vector<size_t> parent(region_centroids.size());
            std::iota(parent.begin(), parent.end(), 0);
            std::function<size_t(size_t)> find = [&](size_t x) -> size_t {
                return parent[x] == x ? x : (parent[x] = find(parent[x]));
            };

            // Build MST by connecting regions
            for(const auto& edge : edges) {
                size_t root_from = find(edge.from);
                size_t root_to = find(edge.to);
                if(root_from != root_to) {
                    parent[root_from] = root_to;
                    const auto& from_pos = region_centroids[edge.from];
                    const auto& to_pos = region_centroids[edge.to];
                    draw_line(map_data, from_pos.x, from_pos.y, to_pos.x, to_pos.y, w, h);
                }
            }
        }

        // Clear the flood marks to floor.
        for(location_t y = 0; y != h; ++y) {
            for(location_t x = 0; x != w; ++x) {
                location_t loc = x + y * w;
                if(map_data[loc] > 1) {
                    map_data[loc] = 0;
                }
            }
        }
    }

    void set_location(std::vector<int>& map_data, location_t x0, location_t y0, length_t w, length_t h, int must_match_sym, int to)
    {
        if(x0 >= 0 && x0 < w && y0 >= 0 && y0 < h && map_data[x0 + y0 * w] == must_match_sym) {
            map_data[x0 + y0 * w] = to;
        }
    }

    void draw_line_ex(std::vector<int>& map_data, location_t x0, location_t y0, location_t x1, location_t y1, length_t w, length_t h, int must_match_sym, int color)
    {
        int dx =  abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy, e2; // error value e_xy

        while(true) {  
            set_location(map_data, x0, y0, w, h, must_match_sym, color);
            set_location(map_data, x0, y0 - 1, w, h, must_match_sym, color);
            set_location(map_data, x0 - 1, y0, w, h, must_match_sym, color);

            if(x0 == x1 && y0 == y1) break;
            e2 = 2 * err;
            if(e2 >= dy) { err += dy; x0 += sx; } // e_xy+e_x > 0
            if(e2 <= dx) { err += dx; y0 += sy; } // e_xy+e_y < 0
        }
    }

    void draw_circle(std::vector<int>& map_data, location_t x0, location_t y0, length_t w, length_t h, int radius, int must_match_sym)
    {
        int x = -radius, y = 0, err = 2 - 2 * radius;
        do {
            set_location(map_data, x0 - x, y0 - y, w, h, must_match_sym, 0);
            set_location(map_data, x0 - x, y0 + y, w, h, must_match_sym, 0);
            set_location(map_data, x0 + x, y0 + y, w, h, must_match_sym, 0);
            set_location(map_data, x0 + x, y0 - y, w, h, must_match_sym, 0);
            radius = err;
            if(radius <= y) {
                err += ++y*2+1;           /* e_xy+e_y < 0 */
            }
            if(radius > x || err > y) {
                err += ++x*2+1; /* e_xy+e_x > 0 or no 2nd y-step */
            }
        } while(x < 0);
    }

    void draw_filled_circle(std::vector<int>& map_data, location_t x0, location_t y0, length_t w, length_t h, int radius, int must_match_sym)
    {
        int x = -radius, y = 0, err = 2 - 2 * radius;
        do {
            draw_line_ex(map_data, x0 - x, y0 - y, x0 + x, y0 - y, w, h, must_match_sym, 0);
            draw_line_ex(map_data, x0 - x, y0 + y, x0 + x, y0 + y, w, h, must_match_sym, 0);
            radius = err;
            if(radius <= y) {
                err += ++y*2+1;           /* e_xy+e_y < 0 */
            }
            if(radius > x || err > y) {
                err += ++x*2+1; /* e_xy+e_x > 0 or no 2nd y-step */
            }
        } while(x < 0);
    }

    void random_stamp(std::vector<int>& map_data, int min_x, int max_x, int min_y, int max_y, int must_match_sym, length_t w, length_t h, const nlohmann::json& params)
    {
        const int radius{ params.value("stamp_radius", 3) };
        const size_t count{ static_cast<size_t>(params.value("stamp_count", 5)) };
        // Basically stamp out circles, maybe we should have a shape selection as well, 
        // with the given radius and do it count number of times.
        for(size_t n = 0; n != count; ++n) {
            location_t x{ static_cast<location_t>(rng::randomize(min_x, max_x)) };
            location_t y{ static_cast<location_t>(rng::randomize(min_y, max_y)) };

            draw_filled_circle(map_data, x, y, w, h, radius, must_match_sym);
        }
    }

    void voronoi_caves(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        (void) h;
        std::vector<jcv_point> points;

        const location_t border{ params.value("border", 1) };
        const float point_scale{ params.value("point_scale", 0.01f) };
        location_t point_cnt = static_cast<location_t>(w * h * point_scale);
        if(params.contains("points")) {
            point_cnt = params["points"];
        }
        for(location_t n = 0; n != point_cnt; ++n) {
            const jcv_real x = rng::randomize(border, w - border);
            const jcv_real y = rng::randomize(border, h - border);
            points.emplace_back(x, y);
            map_data[(location_t) x + (location_t) y * w] = 2;
        }

        // jcv_clipping_polygon polygon;
        // jcv_clipper polygonclipper;
        // polygon.num_points = clipcount;
        // polygon.points = clippoints;
        // polygonclipper.test_fn = jcv_clip_polygon_test_point;
        // polygonclipper.clip_fn = jcv_clip_polygon_clip_edge;
        // polygonclipper.fill_fn = jcv_clip_polygon_fill_gaps;
        // polygonclipper.ctx = &polygon;
        jcv_rect rect{ 
            .min{ static_cast<jcv_real>(border), static_cast<jcv_real>(border) }, 
            .max{ static_cast<jcv_real>(w - border), static_cast<jcv_real>(h - border) } 
        };

        jcv_diagram diagram;
        memset(&diagram, 0, sizeof(jcv_diagram));
        
        const location_t relaxations = params.value("relaxations", 2);
        for(location_t n = 0; n != relaxations; ++n) {
            jcv_diagram_generate(points.size(), points.data(), &rect, nullptr, &diagram);
            relax_points(&diagram, points);
        }

        //fmt::println("after relax");
        //dump(w, h, map_data);

        const jcv_site* sites = jcv_diagram_get_sites(&diagram);
        int replace = 'A';
        for(location_t n = 0; n != static_cast<location_t>(diagram.numsites); ++n) {
            const jcv_site* site = &sites[n];
            const location_t x = static_cast<location_t>(site->p.x);
            const location_t y = static_cast<location_t>(site->p.y);
            if(x >= 0 && x < w && y >= 0 && y < h) {
                map_data[x + y * w] = 0;
            }

            // compute polygon bounding box.
            int min_x = std::numeric_limits<int>::max();
            int min_y = std::numeric_limits<int>::max();
            int max_x = std::numeric_limits<int>::min();
            int max_y = std::numeric_limits<int>::min();
            const char symbol = replace;

            const jcv_graphedge* e = site->edges;
            while(e != nullptr) {
                const jcv_point p0 = e->pos[0];
                const jcv_point p1 = e->pos[1];

                //wander_triangle(site->p, p0, p1, map_data, w, replace++);
                draw_triangle(site->p, p0, p1, map_data, w, h, replace);

                e = e->next;

                // update bounding box
                if(p0.x < min_x) {
                    min_x = p0.x;
                }
                if(p0.x > max_x) {
                    max_x = p0.x;
                }
                if(p0.y < min_y) {
                    min_y = p0.y;
                }
                if(p0.y > max_y) {
                    max_y = p0.y;
                }
            }
            if(++replace >= 'Z') { replace = 'A'; }

            std::vector<int> clone_map_data = map_data;

            if(params.value("bounded_walk", true)) {
                if(min_x != max_x && min_y != max_y) {
                    random_walk_bounded(map_data, min_x, max_x, min_y, max_y, symbol, w, params);
                }
            } else if(params.value("stamp",  false)) {
                if(min_x != max_x && min_y != max_y) {
                    random_stamp(map_data, min_x, max_x, min_y, max_y, symbol, w, h, params);
                }
            } else {
                // Process the bounding box for symbol X, hollowing it out.
                const int bound_size = ((max_y - min_y) * (max_x - min_x));
                int max_matches = rng::randomize(bound_size / 4, bound_size / 2);
                for(int ny = min_y; ny != max_y && max_matches > 0; ++ny) {
                    for(int nx = min_x; nx != max_x && max_matches > 0; ++nx) {
                        if(neighbour_match(clone_map_data, nx, ny, w, h, symbol)) {
                            map_data[nx + ny * w] = 0;
                            --max_matches;
                        }
                    }
                }
            }
        }

        //fmt::println("after triangulation");
        //dump(w, h, map_data);

        // Convert any remaining temporary data to walls.
        for(auto& n : map_data) {
            if(n >= static_cast<int>('A')) {
                n = 1;
            }
        }

        if(params.value("delauney", true)) {
            // Go over the delauney edges and generate paths between points.
            // This gaurantees that spaces are always reachable.
            jcv_delauney_iter delauney;
            jcv_delauney_begin(&diagram, &delauney);
            jcv_delauney_edge delauney_edge;
            while(jcv_delauney_next( &delauney, &delauney_edge)) {
                jcv_point p0 = delauney_edge.pos[0];
                jcv_point p1 = delauney_edge.pos[1];
                draw_line(map_data, (int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y, w, h);
            }
        }

        jcv_diagram_free(&diagram);
    }

    location_t count_neighbours(location_t x, location_t y, location_t w, location_t h, std::vector<int>& map_data, std::function<bool(int)> fn)
    {
        location_t count = 0;
        std::vector<map_location> directions{
            { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
        };

        for(const auto& d : directions) {
            const location_t nx = x + d.x;
            const location_t ny = y + d.y;
            if(nx >= 0 && nx < w && ny >= 0 && ny < h) {
                if(fn(map_data[nx + ny * w])) {
                    ++count;
                }
            }
        }

        return count;
    }

    void random_map(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const location_t border{ params.value("border", 1) };
        // generate random initial map of walls and floors, keep a border around the edge of walls.
        const float live_cells{ static_cast<float>(params.value("live_cells", 0.5)) };
        for(location_t y = border; y != h - border; ++y) {
            for(location_t x = border; x != w - border; ++x) {
                map_data[x + y * w] = rng::rand() < live_cells ? 1 : 0;
            }
        }
    }

    void cellular_automata(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const location_t border{ params.value("border", 1) };
        const size_t threshold_lo{ static_cast<size_t>(params.value("threshold_lo", 3)) };
        const size_t threshold_hi{ static_cast<size_t>(params.value("threshold_hi", 6)) };
        const size_t iterations{ static_cast<size_t>(params.value("iterations", 15)) };
        for(size_t n = 0; n != iterations; ++n) {
            std::vector<int> clone_map_data{ map_data };
            for(location_t y = border; y != h - border; ++y) {
                for(location_t x = border; x != w - border; ++x) {
                    const location_t loc = x + y * w;
                    //if(map_data[loc] != 2) {
                        // "live" neighbours
                        const size_t live_neighbours = count_neighbours(x, y, w, h, clone_map_data, [](int sym){ return sym == 0; });
                        if(live_neighbours >= threshold_hi) {
                            map_data[loc] = 1;
                        } else if(live_neighbours <= threshold_lo) {
                            map_data[loc] = 0;
                        }
                    //}
                }
            }
        }

        if(params.value("connected_areas", false)) {
            // Find unconnected regions and if there size is greater than some threshold then connect them.
            // Start by flood filling floor tiles with different colors.
            int replace{ static_cast<int>('A') };
            for(location_t y = border; y != h - border; ++y) {
                for(location_t x = border; x != w - border; ++x) {
                    if(map_data[x + y * w] == 0) {
                        flood_fill(x, y, w, h, map_data, replace, [w](location_t x, location_t y, const std::vector<int>& map_data){ return map_data[x + y * w] == 0; });
                        if(++replace >= static_cast<int>('Z')) {
                            replace = static_cast<int>('A');
                        }
                    }
                }
            }
        }
    }

    // Generate caves using FastNoiseLite Cellular noise
    void cellular_noise(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const location_t border{ params.value("border", 1) };
        const float frequency{ params.value("frequency", 0.03f) };
        const float jitter{ params.value("jitter", 1.0f) };
        const float threshold{ params.value("threshold", 0.0f) }; // value threshold: below -> floor, above -> wall
        const bool use_gradient{ params.value("use_gradient", false) };
        const float gradient_threshold_low{ params.value("gradient_low", -0.3f) };
        const float gradient_threshold_high{ params.value("gradient_high", 0.3f) };

        FastNoiseLite noise;
        noise.SetNoiseType(FastNoiseLite::NoiseType_Cellular);
        noise.SetFrequency(frequency);
        noise.SetCellularJitter(jitter);
        
        // Optional distance function
        const std::string dist = params.value("distance", std::string("euclidean"));
        if(dist == "euclidean") {
            noise.SetCellularDistanceFunction(FastNoiseLite::CellularDistanceFunction_Euclidean);
        } else if(dist == "euclidean-sq") {
            noise.SetCellularDistanceFunction(FastNoiseLite::CellularDistanceFunction_EuclideanSq);
        } else if(dist == "manhattan") {
            noise.SetCellularDistanceFunction(FastNoiseLite::CellularDistanceFunction_Manhattan);
        } else if(dist == "hybrid") {
            noise.SetCellularDistanceFunction(FastNoiseLite::CellularDistanceFunction_Hybrid);
        }

        // Optional gradient noise for smooth transitions
        FastNoiseLite gradient_noise;
        if(use_gradient) {
            gradient_noise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
            gradient_noise.SetFrequency(frequency * 0.5f); // Coarser for gradual variation
        }

        // Fill map based on cellular noise with optional gradient modulation
        for(location_t y = border; y != h - border; ++y) {
            for(location_t x = border; x != w - border; ++x) {
                float v = noise.GetNoise(static_cast<float>(x), static_cast<float>(y));
                
                if(use_gradient) {
                    // Modulate threshold based on gradient noise
                    const float g = gradient_noise.GetNoise(static_cast<float>(x), static_cast<float>(y));
                    // Map gradient to threshold range
                    const float adjusted_threshold = threshold + g * (gradient_threshold_high - gradient_threshold_low);
                    map_data[x + y * w] = (v > adjusted_threshold) ? 1 : 0;
                } else {
                    map_data[x + y * w] = (v > threshold) ? 1 : 0;
                }
            }
        }
    }

    void remove_singles(location_t w, location_t h, std::vector<int>& map_data, const nlohmann::json& params)
    {
        const size_t threshold{ static_cast<size_t>(params.value("threshold", 8)) };
        const location_t border{ params.value("border", 1) };
        std::vector<int> clone_map_data{ map_data };
        for(location_t y = border; y != h - border; ++y) {
            for(location_t x = border; x != w - border; ++x) {
                if(clone_map_data[x + y * w] == 1) {
                    const size_t neighbour_floor_tiles = count_neighbours(x, y, w, h, clone_map_data, [](int sym){ return sym == 0; });
                    if(neighbour_floor_tiles >= threshold) {
                        map_data[x + y * w] = 0;
                    }
                }
            }
        }
    }

    bool neighbours_match(location_t x, location_t y, location_t w, location_t h, const std::vector<int>& map_data, int symbol)
    {
        std::vector<map_location> directions{
            { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
        };

        for(const auto& d : directions) {
            const location_t nx = x + d.x;
            const location_t ny = y + d.y;
            if(nx >= 0 && nx < w && ny >= 0 && ny < h) {
                if(map_data[nx + ny * w] != symbol) {
                    return false;
                }
            }
        }
        return true;
    }

    /// Generates a bordered arena map.
    void dungeon_map::generateArena(location_t w, location_t h)
    {
        m_width = w;
        m_height = h;
        m_map_data.resize(w * h, static_cast<int>(tile_type::floor)); 
        m_visibilty.resize(w * h, 0);
        m_render_info.resize(w * h, {});

        m_spawn_points.clear();
        m_exit_points.clear();

        // apply borders
        for(location_t y = 0; y != h; ++y) {
            m_map_data[y * w + 0] = static_cast<int>(tile_type::wall);
            m_map_data[y * w + (w - 1)] = static_cast<int>(tile_type::wall);
        }
        for(location_t x = 0; x != w; ++x) {
            m_map_data[0 * w + x] = static_cast<int>(tile_type::wall);
            m_map_data[(h - 1) * w + x] = static_cast<int>(tile_type::wall);
        }
        const location_t x = 1;
        const location_t y = 1;
        const int index = x + y * w;
        m_spawn_points.emplace_back(index % w , index / w);
    }

    void dungeon_map::generate(const nlohmann::json& params, int w, int h)
    {
        w = params.value("width", w);
        h = params.value("height", h);

        m_map_data.clear();
        m_visibilty.clear();
        m_render_info.clear();

        m_width = w;
        m_height = h;
        m_map_data.resize(w * h, 1); 
        m_visibilty.resize(w * h, 0);
        m_render_info.resize(w * h, {});

        m_spawn_points.clear();
        m_exit_points.clear();

        for(auto it : params["techniques"]) {
            std::string algorithm{ it.value("algorithm", "rogue") };

            //fmt::println("Applying '{}'", algorithm);

            if(algorithm == "voronoi") {
                voronoi_caves(w, h, m_map_data, it);
            } else if(algorithm == "random") {
                random_map(w, h, m_map_data, it);
            } else if(algorithm == "random_walk") {
                random_walk(w, h, m_map_data, it);
            } else if(algorithm == "rooms") {
                rooms_boxes(w, h, m_map_data, it);
            } else if(algorithm == "bsp") {
                bsp_rooms(w, h, m_map_data, it);
            } else if(algorithm == "cellular") {
                cellular_automata(w, h, m_map_data, it);
            } else if(algorithm == "cellular_noise") {
                cellular_noise(w, h, m_map_data, it);
            } else if(algorithm == "singles") {
                remove_singles(w, h, m_map_data, it);
            } else if(algorithm == "connect_areas") {
                connect_areas(params.value("border", 4), w, h, m_map_data);
            } else {
                // rogue boxes
            }
            //dump();
        }

        std::vector<int> clone_map = m_map_data;
        flood_fill(0, 0, w, h, m_map_data, -1, [w, h, &clone_map](location_t x, location_t y, const std::vector<int>& map_data){ 
            return map_data[x + y * w] == 1 && neighbours_match(x, y, w, h, clone_map, 1);
        });
        // dump();

        bool all_walls{ true };
        for(auto& tile : m_map_data) {
            if((tile & 0xeffffffful) == 0) {
                all_walls = false;
                break;
            }
        }

        if(all_walls) {
            log_throw("Map generated that was all walls!");
        }
        
        // place a spawn point in the map.
        // random choose a place in the map data that is a floor tile.
        while(m_spawn_points.empty()) {
            auto index{ rng::randomize(0, m_map_data.size() - 1) };
            if(m_map_data[index] == 0) {
                m_spawn_points.emplace_back(index % w , index / w);
            }
        }
    }

    void dungeon_map::dump() const
    {
        rl::dump(m_width, m_height, m_map_data);
    }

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
                    if(dist_squared <= radius_squared_min) {
                        m_visibilty[Y * m_width + X] = 1.0f;
                        m_map_data[Y * m_width + X] |= 0x10000000; // mark as seen
                    } else if(dist_squared <= radius_squared_max) {
                        m_visibilty[Y * m_width + X] = 
                            1.0f - ((std::sqrt(dist_squared) - static_cast<float>(rmin)) 
                            / (static_cast<float>(rmax) - static_cast<float>(rmin)));
                        m_map_data[Y * m_width + X] |= 0x10000000; // mark as seen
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

        // Clear visibility map: 0.0f = never seen, 0.3f = seen but not visible (fog-of-war)
        for(size_t i = 0; i < m_visibilty.size(); ++i) {
            // Check if tile has been seen (has the 0x10000000 bit set)
            if(m_map_data[i] & 0x10000000) {
                m_visibilty[i] = 0.3f;  // Fog-of-war for seen tiles
            } else {
                m_visibilty[i] = 0.0f;  // Never seen
            }
        }

        m_visibilty[oy * m_width + ox] = 1.0f;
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
        // Find a location to spawn a mob.
        while(true) {
             auto index{ rng::randomize(0, m_map_data.size() - 1) };
            if(m_map_data[index] == 0) {
                return { static_cast<location_t>(index) % m_width, static_cast<location_t>(index) / m_width };
            }
        }
    }

    bool dungeon_map::isWithinRange(const map_location& center, const map_location& loc, int range) const
    {
        const location_t dx = loc.x - center.x;
        const location_t dy = loc.y - center.y;
        const size_t index = loc.x + loc.y * m_width;
        if(index >= m_map_data.size()) {
            return false;
        }
        // N.B. this is very simple, does not account for walls or other obstacles.
        return (dx * dx + dy * dy) <= (range * range);
    }

    void dungeon_map::clearRenderInfo()
    {
        std::fill(m_render_info.begin(), m_render_info.end(), map_render_info{ });
    }
}
