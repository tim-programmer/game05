// Bezier curve code 
// https://stackoverflow.com/questions/69362718/bresenhams-algorithm-anti-aliased-quadratic-b%C3%A9zier-curve-with-line-thickness

#include <algorithm>
#include <concepts>
#include <cmath>
#include <random>
#include <type_traits>

#include <spdlog/spdlog.h>

#include "rng.h"
#include "core_util.h"

#include "lines.h"

#include "tr/stb_image_write.h"

enum class border : uint8_t {
    north = 1,
    north_east = 2,
    east = 4,
    south_east = 8,
    south = 16,
    south_west = 32,
    west  = 64,
    north_west = 128,
};
static inline border operator&(border lhs, border rhs) {
    return static_cast<border>(static_cast<uint8_t>(lhs) & static_cast<uint8_t>(rhs));
}
static inline border operator|(border lhs, border rhs) {
    return static_cast<border>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

template<std::floating_point T, std::integral U>
U ipart(T x) 
{
    return static_cast<U>(std::floor(x));
}

template<std::floating_point T>
T fpart(T x) 
{
    return x - std::floor(x);
}

template<std::floating_point T>
T rfpart(T x) 
{
    return T(1) - fpart(x);
}

void image::write(const char* filename) const
{
    stbi_write_png(filename, width, height, 4, data.data(), width * 4);
}

void image::plot(int x, int y, float c, const glm::vec4& col, bool steep, int dash_interval)
{
    // Draws an antiliased pixel on a line.
    if(steep) {
        std::swap(x, y);
    }
    if(x < width && y < height && x >= 0 && y >= 0) {
        c *= col.a;
        auto p = getPixel(x, y);
        if(dash_interval) {
            auto d = dash_interval - 1;
            if((x / dash_interval) % d == 0 && (y / dash_interval) % d == 0) {
                return;
            }
        }

        const float r = p.r * (1 - c) + col.r * c;
        const float g = p.g * (1 - c) + col.g * c;
        const float b = p.b * (1 - c) + col.b * c;

        plotPixel(x, y, glm::vec4(r, g, b, 255.0f), 1.0f);
    }
}

void image::plotPixel(int x, int y, const glm::vec4& col, float alpha)
{
    if(x < 0 || y < 0 || x >= width || y >= height) {
        return;
    }
    // spdlog::warn("Plotting pixel at {},{} color={:08x} alpha={}", x, y, col, alpha);
    const size_t index = (y * width + x) * 4;
    // data[index + 0] = static_cast<uint8_t>(col.r * 255.0f);
    // data[index + 1] = static_cast<uint8_t>(col.g * 255.0f);
    // data[index + 2] = static_cast<uint8_t>(col.b * 255.0f);
    //data[index + 3] = static_cast<uint8_t>(std::clamp(255.0f * alpha, 0.0f, 255.0f));
    // data[index + 3] = 255; (void) alpha;
    // const float r = (255.0f - ((col >> 16) & 0xff)) * (1.0f - alpha);
    // const float g = (255.0f - ((col >>  8) & 0xff)) * (1.0f - alpha);
    // const float b = (255.0f - ((col >>  0) & 0xff)) * (1.0f - alpha);
    data[index + 0] = static_cast<uint8_t>(std::clamp(col.r * 255.0f, 0.0f, 255.0f));
    data[index + 1] = static_cast<uint8_t>(std::clamp(col.g * 255.0f, 0.0f, 255.0f));
    data[index + 2] = static_cast<uint8_t>(std::clamp(col.b * 255.0f, 0.0f, 255.0f));
    data[index + 3] = static_cast<uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
}


void lines::plotQuadRationalBezierWidthSeg(image& img, int x0, int y0, int x1, int y1, int x2, int y2, double w) 
{
    /* plot a limited rational Bezier segment of thickness th, squared weight */
    int sx = x2 - x1, sy = y2 - y1;
    /* relative values for checks */
    int dx = x0 - x2, dy = y0 - y2, xx = x0 - x1, yy = y0 - y1;
    /* curvature */
    double xy = xx * sy + yy * sx, cur = xx * sy - yy * sx, err, e2, ed; 
    bool fullBreak = false;

    /* no straight line */
    if(cur != 0.0 && w > 0.0) {
        /* begin with longer part */
        if (sx * sx + sy * sy > xx * xx + yy * yy) {
            x2 = x0;
            x0 -= dx;
            y2 = y0;
            y0 -= dy;
            /* swap P0 P2 */
            cur = -cur;
        }
        /* differences 2nd degree */
        xx = 2.0 * (4.0 * w * sx * xx + dx * dx);
        yy = 2.0 * (4.0 * w * sy * yy + dy * dy);
        /* x step direction */
        sx = x0 < x2 ? 1 : -1;
        /* y step direction */
        sy = y0 < y2 ? 1 : -1;
        xy = -2.0 * sx * sy * (2.0 * w * xy + dx * dy);

        if (cur * sx * sy < 0) {
            /* negated curvature? */
            xx = -xx;
            yy = -yy;
            cur = -cur;
            xy = -xy;
        }
        /* differences 1st degree */
        dx = 4.0 * w * (x1 - x0) * sy * cur + xx / 2.0;
        dy = 4.0 * w * (y0 - y1) * sx * cur + yy / 2.0;

        /* flat ellipse, algo fails */
        if (w < 0.5 && (dx + xx <= 0 || dy + yy >= 0)) {
            cur = (w + 1.0) / 2.0;
            w = std::sqrtf(w);
            xy = 1.0 / (w + 1.0);
            /* subdivide curve  */
            sx = std::floor((x0 + 2.0 * w * x1 + x2) * xy / 2.0 + 0.5);
            /* plot separately */
            sy = std::floor((y0 + 2.0 * w * y1 + y2) * xy / 2.0 + 0.5); 
            dx = std::floor((w * x1 + x0) * xy + 0.5);
            dy = std::floor((y1 * w + y0) * xy + 0.5);
            plotQuadRationalBezierWidthSeg(img, x0, y0, dx, dy, sx, sy, cur);
            dx = std::floor((w * x1 + x2) * xy + 0.5);
            dy = std::floor((y1 * w + y2) * xy + 0.5);
            return plotQuadRationalBezierWidthSeg(img, sx, sy, dx, dy, x2, y2, cur);
        }
        
        /* loop of steep/flat curve */
        for(err = 0; dy + 2 * yy < 0 && dx + 2 * xx > 0; )
             /* steep curve */
            if(dx + dy + xy < 0) {
                do {
                    /* approximate sqrt */
                    ed = -dy - 2 * dy * dx * dx / (4.0 * dy * dy + dx * dx);
                    /* scale line width */
                    w = (m_thickness - 1) * ed;
                    /* start offset */
                    x1 = std::floor((err - ed - w / 2.0) / dy);
                    /* error value at offset */
                    e2 = err - x1 * dy - w / 2.0;
                    /* start point */
                    x1 = x0 - x1 * sx;
                    /* aliasing pre-pixel */
                    if(m_perturbation_chance > 0 && rng::rand() < m_perturbation_chance) {
                        x1 += rng::rand(-m_amplitude, m_amplitude);
                    }
                    img.plotPixel(x1, y0, m_color, e2 / ed);
                    for(e2 = -w - dy - e2; e2 - dy < ed; e2 -= dy) {
                        /* pixel on thick line */
                        x1 += sx;
                        img.plotPixel(x1, y0, m_color);
                    }
                    /* aliasing post-pixel */
                    img.plotPixel(x1 + sx, y0, m_color, std::abs(e2 / ed));
                    /* last pixel -> curve finished */
                    if (y0 == y2) {
                        return;
                    }
                    y0 += sy;
                    dy += xy;
                    err += dx;
                    /* y step */
                    dx += xx;
                    /* e_x+e_xy > 0 */
                    if(2 * err + dy > 0) {
                        x0 += sx;
                        dx += xy;
                        err += dy;
                        /* x step */
                        dy += yy;
                    }
                    if(x0 != x2 && (dx + 2 * xx <= 0 || dy + 2 * yy >= 0)) {
                        if(std::abs(y2 - y0) > std::abs(x2 - x0)) {
                            fullBreak = true;
                        }
                        break;
                    }
                /* gradient still steep? */
                } while (dx + dy + xy < 0);

                if(fullBreak) {
                    break;
                }

                /* change from steep to flat curve */
                for(cur = err - dy - w / 2.0, y1 = y0; cur < ed; y1 += sy, cur += dx) {
                    for(e2 = cur, x1 = x0; e2 - dy < ed; e2 -= dy) {
                        /* pixel on thick line */
                        x1 -= sx;
                        img.plotPixel(x1, y1, m_color);
                    }
                    /* aliasing post-pixel */
                    img.plotPixel(x1 - sx, y1, m_color, std::abs(e2 / ed));
                }
            } else { /* flat curve */
                do {
                    /* approximate sqrt */
                    ed = dx + 2 * dx * dy * dy / (4. * dx * dx + dy * dy);
                    /* scale line width */
                    w = (m_thickness - 1) * ed;
                    /* start offset */
                    y1 = std::floor((err + ed + w / 2.0) / dx);
                    /* error value at offset */
                    e2 = y1 * dx - w / 2.0 - err;
                    /* start point */
                    y1 = y0 - y1 * sy;
                    if(m_perturbation_chance > 0 && rng::rand() < m_perturbation_chance) {
                        y1 += rng::rand(-m_amplitude, m_amplitude);
                    }
                    /* aliasing pre-pixel */
                    img.plotPixel(x0, y1, m_color, e2 / ed);
                    for(e2 = dx - e2 - w; e2 + dx < ed; e2 += dx) {
                        /* pixel on thick line */
                        y1 += sy;
                        img.plotPixel(x0, y1, m_color);
                    }
                    /* aliasing post-pixel */
                    img.plotPixel(x0, y1 + sy, m_color, std::abs(e2 / ed));
                    /* last pixel -> curve finished */
                    if (x0 == x2) { 
                        return;
                    }
                    x0 += sx;
                    dx += xy;
                    err += dy;
                    /* x step */
                    dy += yy;
                    if (2.0 * err + dx < 0) {
                        /* e_y+e_xy < 0 */
                        y0 += sy;
                        dy += xy;
                        err += dx;
                        /* y step */
                        dx += xx;
                    }
                    if(y0 != y2 && (dx + 2 * xx <= 0 || dy + 2 * yy >= 0)) {
                        if(std::abs(y2 - y0) <= std::abs(x2 - x0)) {
                            fullBreak = true;
                        }
                        break;
                    }
                /* gradient still flat? */
                } while(dx + dy + xy >= 0);

                if(fullBreak) {
                    break;
                }

                /* change from flat to steep curve */
                for(cur = -err + dx - w / 2.0, x1 = x0; cur < ed; x1 += sx, cur -= dy) {
                    for(e2 = cur, y1 = y0; e2 + dx < ed; e2 += dx) {
                        /* pixel on thick line */
                        y1 -= sy;
                        img.plotPixel(x1, y1, m_color);
                    }
                    /* aliasing post-pixel */
                    img.plotPixel(x1, y1 - sy, m_color, std::abs(e2 / ed));
                }
            }
    }
    /* confusing error values  */
    drawLine(img, x0, y0, x2, y2);
}

/* plot any anti-aliased quadratic rational Bezier curve */
void lines::plotQuadRationalBezierWidth(image& img, int x0, int y0, int x1, int y1, int x2, int y2, double w)
{ 
    int x = x0 - 2 * x1 + x2, y = y0 - 2 * y1 + y2;
    double xx = x0 - x1, yy = y0 - y1, ww, t, q;

    /* horizontal cut at P4? */
    if(xx * (x2 - x1) > 0) {
        /* vertical cut at P6 too? */
        if(yy * (y2 - y1) > 0) {
            if(std::abs(xx * y) > std::abs(yy * x)) {
                /* which first? */
                x0 = x2;
                x2 = xx + x1;
                y0 = y2;
                /* swap points */
                y2 = yy + y1;
            }
            /* now horizontal cut at P4 comes first */
        }
        if (x0 == x2 || core::are_equal(w, 1.0)) {
            t = (x0 - x1) / x;
        } else { 
            /* non-rational or rational case */
            q = std::sqrt(4.0 * w * w * (x0 - x1) * (x2 - x1) + (x2 - x0) * (x2 - x0));
            if (x1 < x0) {
                q = -q;
            }
            /* t at P4 */
            t = (2.0 * w * (x0 - x1) - x0 + x2 + q) / (2.0 * (1.0 - w) * (x2 - x0));
        }
        /* sub-divide at t */
        q = 1.0 / (2.0 * t * (1.0 - t) * (w - 1.0) + 1.0);
        /* = P4 */
        xx = (t * t * (x0 - 2.0 * w * x1 + x2) + 2.0 * t * (w * x1 - x0) + x0) * q;
        yy = (t * t * (y0 - 2.0 * w * y1 + y2) + 2.0 * t * (w * y1 - y0) + y0) * q;
        ww = t * (w - 1.0) + 1.0;
        /* squared weight P3 */
        ww *= ww * q;
        /* weight P8 */
        w = ((1.0 - t) * (w - 1.0) + 1.0) * std::sqrt(q);
        /* P4 */
        x = std::floor(xx + 0.5);
        y = std::floor(yy + 0.5);
        /* intersect P3 | P0 P1 */
        yy = (xx - x0) * (y1 - y0) / (x1 - x0) + y0;
        plotQuadRationalBezierWidthSeg(img, x0, y0, x, std::floor(yy + 0.5), x, y, ww);
        /* intersect P4 | P1 P2 */
        yy = (xx - x2) * (y1 - y2) / (x1 - x2) + y2;
        y1 = std::floor(yy + 0.5);
        x0 = x1 = x;
        /* P0 = P4, P1 = P8 */
        y0 = y; 
    }
    if ((y0 - y1) * (y2 - y1) > 0) {
        /* vertical cut at P6? */
        if (y0 == y2 || core::are_equal(w, 1.0)) {
            t = (y0 - y1) / (y0 - 2.0 * y1 + y2);
        } else {
            /* non-rational or rational case */
            q = std::sqrt(4.0 * w * w * (y0 - y1) * (y2 - y1) + (y2 - y0) * (y2 - y0));
            if (y1 < y0) {
                q = -q;
            }
            /* t at P6 */
            t = (2.0 * w * (y0 - y1) - y0 + y2 + q) / (2.0 * (1.0 - w) * (y2 - y0)); 
        }
        /* sub-divide at t */
        q = 1.0 / (2.0 * t * (1.0 - t) * (w - 1.0) + 1.0);
        /* = P6 */
        xx = (t * t * (x0 - 2.0 * w * x1 + x2) + 2.0 * t * (w * x1 - x0) + x0) * q;
        yy = (t * t * (y0 - 2.0 * w * y1 + y2) + 2.0 * t * (w * y1 - y0) + y0) * q;
        ww = t * (w - 1.0) + 1.0;
        /* squared weight P5 */
        ww *= ww * q; 
        /* weight P7 */
        w = ((1.0 - t) * (w - 1.0) + 1.0) * std::sqrt(q);
        /* P6 */
        x = std::floor(xx + 0.5);
        y = std::floor(yy + 0.5);
        /* intersect P6 | P0 P1 */
        xx = (x1 - x0) * (yy - y0) / (y1 - y0) + x0;
        plotQuadRationalBezierWidthSeg(img, x0, y0, std::floor(xx + 0.5), y, x, y, ww);
        /* intersect P7 | P1 P2 */
        xx = (x1 - x2) * (yy - y2) / (y1 - y2) + x2;
        x1 = std::floor(xx + 0.5);
        /* P0 = P6, P1 = P7 */
        x0 = x;
        y0 = y1 = y; 
    }
    plotQuadRationalBezierWidthSeg(img, x0, y0, x1, y1, x2, y2, w * w);
}

void lines::drawQuadBezier(image& img, int x0, int y0, int x1, int y1, int x2, int y2)
{
    plotQuadRationalBezierWidth(img, x0, y0, x1, y1, x2, y2, 1.0);
}

void lines::plotLineWidth(image& img, int x0, int y0, int x1, int y1, float wd)
{ 
    // plot an anti-aliased line of width wd 
    int dx = abs(x1-x0), sx = x0 < x1 ? 1 : -1;
    int dy = abs(y1-y0), sy = y0 < y1 ? 1 : -1;
    // error value e_xy
    int err = dx - dy, e2, x2, y2;
    float ed = (dx + dy) == 0 ? 1.0f : std::sqrt((float) dx * dx + (float) dy * dy);

    for(wd = (wd + 1.0f) / 2.0f; ; ) { 
        /* pixel loop */
        img.plotPixel(x0, y0, m_color, std::abs(err - dx + dy) / ed - wd + 1.0f);
        // fmt::print("Plotting pixel at ({}, {}) with alpha {}\n", x0, y0, std::abs(err - dx + dy) / ed - wd + 1.0f);
        e2 = err;
        x2 = x0;
        if(2 * e2 >= -dx) { 
            /* x step */
            for(e2 += dy, y2 = y0; e2 < ed * wd && (y1 != y2 || dx > dy); e2 += dx) {
                y2 += sy;
                img.plotPixel(x0, y2, m_color, std::abs(e2) / ed - wd + 1.0f);
                // fmt::print("Plotting pixel at ({}, {}) with alpha {}\n", x0, y2, std::abs(e2) / ed - wd + 1.0f);
            }
            if(x0 == x1) {
                break;
            }
            e2 = err; 
            err -= dy; 
            x0 += sx;
        }
        if(2 * e2 <= dy) {
            /* y step */
            for(e2 = dx - e2; e2 < ed * wd && (x1 != x2 || dx < dy); e2 += dy) {
                x2 += sx;
                img.plotPixel(x2, y0, m_color, std::abs(e2) / ed - wd + 1.0f);
                // fmt::print("Plotting pixel at ({}, {}) with alpha {}\n", x0, y2, std::abs(e2) / ed - wd + 1.0f);
            }
            if(y0 == y1) {
                break;
            }
        }
        err += dx; 
        y0 += sy;
    }
}

void lines::drawSingleLine(image& img, int x1, int y1, int x2, int y2)
{
    if(x1 == x2) {
        // vertical line
        const int min_y = std::min(y1, y2);
        const int max_y = std::max(y1, y2);

        auto random_offsets = rng::generateRandomOffsets(
            max_y - min_y + 1, 
            m_perturbation_chance, 
            -m_amplitude, 
            m_amplitude
        );
        auto it = random_offsets.begin();

        for (int y = min_y; y <= max_y && it != random_offsets.end(); ++y, ++it) {
            if(core::are_equal(*it, 0.0f) || m_amplitude == 0) {
                // no perturbation
                img.plotPixel(x1, y, m_color);
            } else {
                // some perturbation
                for(auto a = -m_amplitude - 1; a <= m_amplitude + 1; ++a) {
                    const float err = std::abs((a - *it) / static_cast<float>(m_amplitude));
                    const float alpha = (err < 1.0f) ? 1.0f - err : 0.0f;
                    img.plotPixel(x1 + a, y, m_color, alpha);
                }
            }
        }
    } else if(y1 == y2) {
        // horizontal line
        const int min_x = std::min(x1, x2);
        const int max_x = std::max(x1, x2);

        auto random_offsets = rng::generateRandomOffsets(
            max_x - min_x + 1, 
            m_perturbation_chance, 
            -m_amplitude, 
            m_amplitude
        );
        auto it = random_offsets.begin();

        for (int x = min_x; x <= max_x && it != random_offsets.end(); ++x, ++it) {
            if(core::are_equal(*it, 0.0f) || m_amplitude == 0) {
                // no perturbation
                img.plotPixel(x, y1, m_color);
            } else {
                // some perturbation
                for(auto a = -m_amplitude - 1; a <= m_amplitude + 1; ++a) {
                    const float err = std::abs((a - *it) / static_cast<float>(m_amplitude));
                    const float alpha = (err < 1.0f) ? 1.0f - err : 0.0f;
                    img.plotPixel(x, y1 + a, m_color, alpha);
                }
            }
        }
    }
}

void lines::drawLine(image& img, int x1, int y1, int x2, int y2)
{
    const int dash_interval = 0;

    int dx = x2 - x1;
    if(dx == 0) {
        const int ox1 = x1;

        const int min_y = std::min(y1, y2);
        const int max_y = std::max(y1, y2);

        auto random_offsets = rng::generateRandomOffsets(
            max_y - min_y + 1, 
            m_perturbation_chance, 
            -m_amplitude, 
            m_amplitude
        );
        auto it = random_offsets.begin();

        // vertical line
        // feather edges if width is odd
        for (int y = min_y; y <= max_y; ++y) {
            if (it != random_offsets.end())
                x1 += static_cast<int>(*it++);
            for(int wd_offset = -m_thickness / 2; wd_offset <= m_thickness / 2; ++wd_offset) {
                img.plotPixel(x1 + wd_offset, y, m_color);
            }
        }
        for(int wd_offset = -m_thickness / 2; wd_offset <= m_thickness / 2; ++wd_offset) {
            img.plotPixel(ox1 + wd_offset, y1, m_color);
            img.plotPixel(x2 + wd_offset, y2, m_color);
            // img.plot(ox1 + wd_offset, y1, 1.0f, m_color, false, 0);
            // img.plot(x2 + wd_offset, y2, 1.0f, m_color, false, 0);
        }
        return;
    }

    int dy = y2 - y1;
    const bool steep = std::abs(dy) > std::abs(dx);
    if(steep) {
        std::swap(x1, y1);
        std::swap(x2, y2);
        std::swap(dx, dy);
    }
    if(x2 < x1) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }
    const float gradient = float(dy) / float(dx);

    // handle first endpoint
    int xend = std::floor(x1);
    int yend = y1 + gradient * (xend - x1);
    float xgap = rfpart(x1 + 0.5);
    // this will be used in the main loop
    const int xpxl1 = xend;
    const int ypxl1 = ipart<float, int>(yend);
    img.plot(xpxl1, ypxl1, rfpart<float>(yend) * xgap, m_color, steep, dash_interval);
    img.plot(xpxl1, ypxl1 + 1, fpart<float>(yend) * xgap, m_color, steep, dash_interval);
    // first y-intersection for the main loop
    float intery = yend + gradient;

    // handle second endpoint
    xend = std::ceil(x2);
    yend = y2 + gradient * (xend - x2);
    xgap = fpart(x2 + 0.5);
    // this will be used in the main loop
    const int xpxl2 = xend;
    const int ypxl2 = ipart<float, int>(yend);
    img.plot(xpxl2, ypxl2, rfpart<float>(yend) * xgap, m_color, steep, dash_interval);
    img.plot(xpxl2, ypxl2 + 1, fpart<float>(yend) * xgap, m_color, steep, dash_interval);

    // main loop
    auto random_offsets = rng::generateRandomOffsets(
        xpxl2 - xpxl1 + 1, 
        m_perturbation_chance, 
        -m_amplitude, 
        m_amplitude
    );
    auto it = random_offsets.begin();

    for(int x = xpxl1 + 1; x < xpxl2; ++x) {
        img.plot(x, 
            ipart<float, int>(intery - (m_thickness + 1.0f) / 2.0f), 
            rfpart<float>(intery - m_thickness / 2.0f), 
            m_color, 
            steep, 
            dash_interval
        );

        if(m_thickness > 1) {
            for(int wd_offset = -m_thickness / 2; wd_offset <= m_thickness / 2; ++wd_offset) {
                img.plot(x, ipart<float, int>(intery) + wd_offset, 1.0f, m_color, steep, dash_interval);
                img.plot(x, ipart<float, int>(intery) + wd_offset + 1, 1.0f, m_color, steep, dash_interval);
            }
        } else {
            img.plot(x, ipart<float, int>(intery), 1.0f, m_color, steep, dash_interval);
            img.plot(x, ipart<float, int>(intery) + 1, 1.0f, m_color, steep, dash_interval);
        }
        img.plot(x, 
            ipart<float, int>(intery + (m_thickness + 1.0f) / 2.0f) + 1, 
            fpart<float>(intery + m_thickness / 2.0f), 
            m_color, 
            steep, 
            dash_interval
        );
        intery += gradient + (it != random_offsets.end() ? *it++ : 0.0f);
    }
}

void lines::genTiles(image& img, int tile_w, int tile_h)
{
    img.setDimensions(tile_w * 16, tile_h * 16);
    for(int y = 0; y != 16; ++y) {
        for(int x = 0; x != 16; ++x) {
            drawTile(img, x * tile_w, y * tile_h, tile_w, tile_h, x + y * 16);
        }
    }
}

struct offsets
{
    int ox;
    int oy;
    int rx;
    int by;
    int lix;
    int rix;
    int tiy;
    int biy;
};

void drawN(image& img, lines& line, const offsets& offs, border border_bits)
{
    if(((border_bits & (border::north | border::north_east)) == border::north)
        || ((border_bits & (border::north | border::north_east)) == border::north_east)) {
        // !NE && N  ||  NE && !N
        line.drawLine(img, offs.rix,  offs.oy, offs.rix, offs.tiy);
        // spdlog::info("Drawing N north-east line");
    } 
    if(((border_bits & (border::north | border::north_west)) == border::north)
        || ((border_bits & (border::north | border::north_west)) == border::north_west)) {
        // !NW && N  ||  NW && !N
        line.drawLine(img, offs.lix,  offs.oy, offs.lix, offs.tiy);
        // spdlog::info("Drawing N north-west line");
    } 

    if((border_bits & border::north) == border::north) {
        int lx = offs.lix;
        int rx = offs.rix;
        if((border_bits & (border::north_east | border::east)) == border::north_east) {
            rx = offs.rx;
        }
        if((border_bits & (border::north_west | border::west)) == border::north_west) {
            lx = offs.ox;
        }
        line.drawLine(img, lx, offs.tiy, rx, offs.tiy);
        // spdlog::info("Drawing N north line");
    }
}

void drawE(image& img, lines& line, const offsets& offs, border border_bits)
{
    if(((border_bits & (border::east | border::north_east)) == border::east)
        || ((border_bits & (border::east | border::north_east)) == border::north_east)) {
        // !NE && E  ||  NE && !E
        line.drawLine(img, offs.rx, offs.tiy, offs.rix, offs.tiy);
        // spdlog::info("Drawing E north-east line");
    } 
    if(((border_bits & (border::east | border::south_east)) == border::east)
        || ((border_bits & (border::east | border::south_east)) == border::south_east)) {
        // !SE && E  ||  SE && !E
        line.drawLine(img, offs.rix, offs.biy, offs.rx, offs.biy);
        // spdlog::info("Drawing E south-east line");
    } 

    if((border_bits & border::east) == border::east) {
        int ty = offs.tiy;
        int by = offs.biy;
        if((border_bits & (border::north_east | border::north)) == border::north_east) {
            ty = offs.oy;
        }
        if((border_bits & (border::south_east | border::south)) == border::south_east) {
            by = offs.by;
        }
        line.drawLine(img, offs.rix, ty, offs.rix, by);
        // spdlog::info("Drawing E east line");
    }
}

void drawS(image& img, lines& line, const offsets& offs, border border_bits)
{
    if(((border_bits & (border::south | border::south_east)) == border::south)
        || ((border_bits & (border::south | border::south_east)) == border::south_east)) {
        // !SE && S  ||  SE && !S
        line.drawLine(img, offs.rix, offs.biy, offs.rix, offs.by);
        // spdlog::info("Drawing S south-east line");
    } 
    if(((border_bits & (border::south | border::south_west)) == border::south)
        || ((border_bits & (border::south | border::south_west)) == border::south_west)) {
        // !SW && S  ||  SW && !S
        line.drawLine(img, offs.lix, offs.biy, offs.lix, offs.by);
        // spdlog::info("Drawing S south-west line");
    } 

    if((border_bits & border::south) == border::south) {
        int lx = offs.lix;
        int rx = offs.rix;
        if((border_bits & (border::south_east | border::east)) == border::south_east) {
            rx = offs.rx;
        }
        if((border_bits & (border::south_west | border::west)) == border::south_west) {
            lx = offs.ox;
        }
        line.drawLine(img, lx, offs.biy, rx, offs.biy);
        // spdlog::info("Drawing S south line");
    }
}

void drawW(image& img, lines& line, const offsets& offs, border border_bits)
{
    if(((border_bits & (border::west | border::north_west)) == border::west)
        || ((border_bits & (border::west | border::north_west)) == border::north_west)) {
        // !NW && W  ||  NW && !W
        line.drawLine(img, offs.ox, offs.tiy, offs.lix, offs.tiy);
        // spdlog::info("Drawing W north-west line");
    } 
    if(((border_bits & (border::west | border::south_west)) == border::west)
        || ((border_bits & (border::west | border::south_west)) == border::south_west)) {
        // !SW && W  ||  SW && !W
        line.drawLine(img, offs.ox, offs.biy, offs.lix, offs.biy);
        // spdlog::info("Drawing W south-west line");
    } 

    if((border_bits & border::west) == border::west) {
        int ty = offs.tiy;
        int by = offs.biy;
        if((border_bits & (border::north_west | border::north)) == border::north_west) {
            ty = offs.oy;
        }
        if((border_bits & (border::south_west | border::south)) == border::south_west) {
            by = offs.by;
        }
        line.drawLine(img, offs.lix, ty, offs.lix, by);
        // spdlog::info("Drawing W west line");
    }
}

void lines::drawTile(image& img, int ox, int oy, int tile_w, int tile_h, int bits)
{
    if(bits == 0) {
        // color with all A
        for(int y = oy; y < oy + tile_h; ++y) {
            for(int x = ox; x < ox + tile_w; ++x) {
                img.plotPixel(x, y, m_color_a);
            }
        }
        return;
    } else if(bits == 255) {
        // color with all B
        for(int y = oy; y < oy + tile_h; ++y) {
            for(int x = ox; x < ox + tile_w; ++x) {
                img.plotPixel(x, y, m_color_b);
            }
        }
        return;
    }

    const border border_bits = border(bits);

    offsets offs;
    offs.ox = ox;
    offs.oy = oy;
    // left inset x
    offs.lix = ox + m_border[0];
    // right inset x
    offs.rix = ox + tile_w - m_border[0] - 1;
    // top inset y
    offs.tiy = oy + m_border[1];
    // bottom inset y
    offs.biy = oy + tile_h - m_border[1] - 1;

    // right edge
    offs.rx = ox + tile_w - 1;
    // bottom edge
    offs.by = oy + tile_h - 1;

    drawN(img, *this, offs, border_bits);
    drawE(img, *this, offs, border_bits);
    drawS(img, *this, offs, border_bits);
    drawW(img, *this, offs, border_bits);
}