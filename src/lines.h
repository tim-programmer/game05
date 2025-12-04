#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

struct image
{
    image() = default;
    explicit image(int width, int height) 
        : width(width)
        , height(height)
        {
            data.resize(width * height * 4, 0xff);
        }

    void plotPixel(int x, int y, const glm::vec4& col, float alpha = 1.0f);
    glm::vec4 getPixel(int x, int y) const
    {
        if(x < 0 || y < 0 || x >= width || y >= height) {
            return glm::vec4(0);
        }
        const size_t index = (y * width + x) * 4;
        return glm::vec4(
            (data[index + 0] / 255.0f),
            (data[index + 1] / 255.0f),
            (data[index + 2] / 255.0f),
            (data[index + 3] / 255.0f)
        );
    }

    void plot(int x, int y, float c, const glm::vec4& col, bool steep, int dash_interval);
    void write(const char* filename) const;
    const std::vector<uint8_t>& getData() const { return data; }

    void setDimensions(int w, int h) 
    {
        width = w;
        height = h;
        data.resize(width * height * 4, 0xff);
    }

    constexpr int getWidth() const { return width; }
    constexpr int getHeight() const { return height; }
private:
    int width{ 0 };
    int height{ 0 };
    std::vector<uint8_t> data;
};

class lines
{
public:
    lines() = default;
    lines& setThickness(int thickness) { m_thickness = thickness; return *this; }
    lines& setPerturbationChance(float chance) { m_perturbation_chance = chance; return *this; }
    lines& setAmplitude(int amplitude) { m_amplitude = amplitude; return *this; }
    lines& setColor(const glm::vec4& color) { m_color = color; return *this; }
    lines& setBorder(int border_x, int border_y) { m_border[0] = border_x; m_border[1] = border_y; return *this; }
    lines& setColorA(const glm::vec4& color) { m_color_a = color; return *this; }
    lines& setColorB(const glm::vec4& color) { m_color_b = color; return *this; }

    void drawLine(image& img, int x1, int y1, int x2, int y2);
    void drawSingleLine(image& img, int x1, int y1, int x2, int y2);
    void drawQuadBezier(image& img, int x0, int y0, int x1, int y1, int x2, int y2);
    void plotLineWidth(image& img, int x0, int y0, int x1, int y1, float wd);

    void genTiles(image& img, int tile_w, int tile_h);
private:
    void plotQuadRationalBezierWidth(image& img, int x0, int y0, int x1, int y1, int x2, int y2, double w);
    void plotQuadRationalBezierWidthSeg(image& img, int x0, int y0, int x1, int y1, int x2, int y2, double w);

    void drawTile(image& img, int x, int y, int tile_w, int tile_h, int bits);

    int m_thickness{ 1 };
    float m_perturbation_chance{ 0.2f };
    int m_amplitude{ 2 };
    std::array<int, 2> m_border{ 3, 3 };
    // line color
    glm::vec4 m_color{ 0, 0, 0, 255 };
    // fill color
    glm::vec4 m_color_a{ 0x47 / 255.0f, 0x44 / 255.0f, 0x41 / 255.0f, 0xff / 255.0f };  // #474441ff
    glm::vec4 m_color_b{ 0x49 / 255.0f, 0x30 / 255.0f, 0x01 / 255.0f, 0xff / 255.0f };  // #493001ff
};
