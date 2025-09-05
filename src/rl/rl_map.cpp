#include <algorithm>
#include <limits>
#include <queue>
#include <vector>
#include <spdlog/spdlog.h>

#include "rl_map.h"
#include "../rng.h"

#define JC_VORONOI_IMPLEMENTATION
#include "jc_voronoi.h"
#define JC_VORONOI_CLIP_IMPLEMENTATION
#include "jc_voronoi_clip.h"

namespace rl {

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

    std::vector<map_location> floor_tiles;

    // Basic flood fill
    std::queue<map_location> q;
    q.emplace(x0, y0);
    while(!q.empty()) {
        map_location& front = q.front();
        q.pop();
        if(fn(front.x, front.y, map_data)) {
            map_data[front.x + front.y * w] = to;
            floor_tiles.emplace_back(front.x, front.y);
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

    // Select a random floor tile from the set of tiles.
    return floor_tiles.size() == 0 ? map_location(0, 0) : floor_tiles[rng::randomize(0, floor_tiles.size())];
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
    const float walk_scale = params.value("walk_scale", 20.f);
    const float walk_length_scale = params.value("walk_length_scale", 100.f);
    const location_t border{ params.value("border", 1) };

    // const location_t walk_length = params.value("walk_length", 100);
    // const location_t walks = params.value("walks", 15);

    const size_t walks = static_cast<size_t>(w * h * walk_scale);
    size_t walk_length = static_cast<size_t>(w * h * walk_length_scale);

    for(size_t n = 0; n < walks; ++n) {
        location_t x = rng::randomize(0, w);
        location_t y = rng::randomize(0, h);

        size_t path = 1;
        std::vector<map_location> directions{
            { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
        };
        
        while(path < walk_length) {
            const auto dir = rng::randomize(0, directions.size() - 1);

            location_t next_x = x + directions[dir].x;
            location_t next_y = y + directions[dir].y;

            if(next_x < border || next_x >= w - border || next_y < border || next_y >= h - border) {
                break;
            }

            map_data[next_y * w + next_x] = 0; // Mark as walkable
            x = next_x;
            y = next_y;

            ++path;
        }
    }

    //diffusion_aggregation(map_data_, width_, height_);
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

// template<typename T>
// static bool are_equal(T f1, T f2) { 
//     return (std::fabs(f1 - f2) <= std::numeric_limits<T>::epsilon() * std::fmax(std::fabs(f1), std::fabs(f2)));
// }

// bool point_inside_triangle(const jcv_point& p, const jcv_point& a, const jcv_point& b, const jcv_point& c)
// {
//     const jcv_real A  = triangle_area(a, b, c);
//     const jcv_real A1 = triangle_area(p ,b, c);
//     const jcv_real A2 = triangle_area(a ,p, c);
//     const jcv_real A3 = triangle_area(a ,b, p);
//     return are_equal(A, A1 + A2 + A3);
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
    std::queue<map_location> region_points;
    // Find unconnected regions and if there size is greater than some threshold then connect them.
    // Start by flood filling floor tiles with different colors.
    int replace{ 1000 };
    for(location_t y = border; y != h - border; ++y) {
        for(location_t x = border; x != w - border; ++x) {
            if(map_data[x + y * w] == 0) {
                map_location loc = flood_fill(x, y, w, h, map_data, replace, [w](location_t x, location_t y, const std::vector<int>& map_data){ return map_data[x + y * w] == 0; });
                region_points.push(loc);
                if(++replace >= static_cast<int>('Z')) {
                    replace = static_cast<int>('A');
                }
            }
        }
    }

    // one unconnected region is fine.
    if(region_points.size() >= 2) {
        map_location front = region_points.front(); region_points.pop();
        while(!region_points.empty()) {
            // connect from front next point.
            map_location next = region_points.front(); region_points.pop();
            draw_line(map_data, front.x, front.y, next.x, next.y, w, h);
            // Set the point at the front to the next point.
            front = next;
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

void dungeon_map::generate(location_t w, location_t h, const nlohmann::json& params)
{
    fmt::print("Generate map: {}x{}\n", w, h);
    width_ = w;
    height_ = h;
    map_data_.resize(w * h, 1); 

    spawn_points_.clear();
    exit_points_.clear();

    for(auto it : params["techniques"]) {
        std::string algorithm{ it.value("algorithm", "rogue") };

        fmt::println("Applying '{}'", algorithm);

        if(algorithm == "voronoi") {
            voronoi_caves(w, h, map_data_, it);
        } else if(algorithm == "random") {
            random_map(w, h, map_data_, it);
        } else if(algorithm == "random_walk") {
            random_walk(w, h, map_data_, it);
        } else if(algorithm == "cellular") {
            cellular_automata(w, h, map_data_, it);
        } else if(algorithm == "singles") {
            remove_singles(w, h, map_data_, it);
        } else if(algorithm == "connect_areas") {
            connect_areas(params.value("border", 4), w, h, map_data_);
        } else {            
            // rogue boxes
        }
        //dump();
    }

    std::vector<int> clone_map = map_data_;
    flood_fill(0, 0, w, h, map_data_, -1, [w, h, &clone_map](location_t x, location_t y, const std::vector<int>& map_data){ 
        return map_data[x + y * w] == 1 && neighbours_match(x, y, w, h, clone_map, 1);
    });
    //dump();
    
    // place a spawn point in the map.
    // random choose a place in the map data that is a floor tile.
    while(spawn_points_.empty()) {
        auto index{ rng::randomize(0, map_data_.size() - 1) };
        if(map_data_[index] == 0) {
            spawn_points_.emplace_back(index % w , index / w);
        }
    }
}

void dungeon_map::dump() const
{
    rl::dump(width_, height_, map_data_);
}

void dungeon_map::load(const std::string& filename)
{
    (void) filename;
}

void dungeon_map::save(const std::string& filename) const
{
    (void) filename;
}

}