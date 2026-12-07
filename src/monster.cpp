#include "monster.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace {

constexpr const char* creature_names[] = { "Slime", "Ooze", "Spider", "Beetle", "Bat", "Wolf", "Rat", "Floating eye", "Drake" };
static_assert(std::size(creature_names) == creature_count);

constexpr const char* colours[] = { "Moss", "Rust", "Ash", "Bone", "Violet", "Ochre", "Sea", "Blood" };
constexpr const char* sizes[] = { "Small", "Medium", "Large" };
constexpr const char* eye_counts[] = { "Two", "One", "Many" };
constexpr const char* horn_kinds[] = { "None", "Small", "Large" };
constexpr const char* teeth_kinds[] = { "None", "Fangs", "Tusks" };
constexpr const char* patterns[] = { "Plain", "Spots", "Stripes" };

struct trait_info {
    const char* name;
    std::span<const char* const> options;
};

// In the same order as `trait`.
const trait_info traits[] = {
    { "Colour", colours },
    { "Size", sizes },
    { "Eyes", eye_counts },
    { "Horns", horn_kinds },
    { "Teeth", teeth_kinds },
    { "Pattern", patterns },
};
static_assert(std::size(traits) == trait_count);

constexpr uint8_t bit(trait part) { return static_cast<uint8_t>(1u << static_cast<unsigned>(part)); }
constexpr uint8_t common = bit(trait::colour) | bit(trait::size) | bit(trait::eyes) | bit(trait::pattern);

// Which traits each kind shows, in the same order as `creature`.
constexpr uint8_t uses[] = {
    common | bit(trait::teeth), // slime
    common | bit(trait::teeth), // ooze
    common | bit(trait::teeth), // spider: fangs or mandibles
    common | bit(trait::horns) | bit(trait::teeth), // beetle
    common | bit(trait::teeth), // bat
    common | bit(trait::teeth), // wolf
    common | bit(trait::teeth), // rat
    common | bit(trait::teeth), // floating eye: eyes sets its eye stalks
    common | bit(trait::horns) | bit(trait::teeth), // drake
};
static_assert(std::size(uses) == creature_count);

// Body colour, a darker shade for the unlit side and markings, and a pale belly.
struct palette {
    glm::vec4 body, dark, light;
};

palette makePalette(glm::vec3 base)
{
    return { glm::vec4(base, 1), glm::vec4(glm::mix(base, glm::vec3(0.12f, 0.10f, 0.20f), 0.53f), 1), glm::vec4(glm::mix(base, glm::vec3(0.96f, 0.93f, 0.85f), 0.55f), 1) };
}

const glm::vec3 base_colours[] = {
    { 0.45f, 0.62f, 0.36f }, { 0.70f, 0.40f, 0.24f }, { 0.55f, 0.55f, 0.56f }, { 0.86f, 0.82f, 0.70f },
    { 0.52f, 0.38f, 0.64f }, { 0.80f, 0.64f, 0.30f }, { 0.28f, 0.55f, 0.60f }, { 0.66f, 0.20f, 0.22f },
};
static_assert(std::size(base_colours) == std::size(colours));

const glm::vec4 eye_white { 0.97f, 0.96f, 0.93f, 1 };
const glm::vec4 bone { 0.93f, 0.90f, 0.80f, 1 };
const glm::vec4 amber { 0.95f, 0.69f, 0.30f, 1 };
const glm::vec4 rose { 0.74f, 0.46f, 0.42f, 1 };
const glm::vec4 ink_colour { 0.12f, 0.11f, 0.10f, 0.95f };

/// Local coordinates for a creature: 100 units tall from the top of its box (y=0) to the
/// ground (y=100), centred on x=0. Each part is filled, outlined, and its ink committed
/// before the next part, so nearer parts cover the lines of those behind.
class sketch {
public:
    sketch(image& pixels, pen& nib, glm::vec2 origin, glm::vec2 scale)
        : m_pixels(pixels)
        , m_nib(nib)
        , m_origin(origin)
        , m_scale(scale)
    {
    }

    glm::vec2 at(glm::vec2 point) const { return m_origin + point * m_scale; }

    sketch placed(glm::vec2 point, glm::vec2 stretch = { 1, 1 }) const
    {
        return { m_pixels, m_nib, at(point), m_scale * stretch };
    }

    void shape(const std::vector<glm::vec2>& points, glm::vec4 colour, float outline = 1) const
    {
        m_pixels.compositeInk(ink_colour);
        std::vector<glm::vec2> contour;
        for (const auto& point : points)
            contour.push_back(at(point));
        m_pixels.fillPolygon(contour, colour);
        if (outline > 0)
            m_nib.polyline(m_pixels, contour, true, outline);
    }
    void roundedShape(const std::vector<glm::vec2>& corners, glm::vec4 colour) const
    {
        std::vector<glm::vec2> contour;
        contour.reserve(corners.size() * 2);
        for (size_t i = 0; i < corners.size(); ++i) {
            const auto& a = corners[i];
            const auto& b = corners[(i + 1) % corners.size()];
            contour.push_back(glm::mix(a, b, 0.2f));
            contour.push_back(glm::mix(a, b, 0.8f));
        }
        shape(contour, colour);
    }

    void oval(glm::vec2 centre, glm::vec2 radius, glm::vec4 colour, float outline = 1) const
    {
        shape(ellipsePoints(centre, radius), colour, outline);
    }
    void stroke(const std::vector<glm::vec2>& points, float strength = 1) const
    {
        std::vector<glm::vec2> path;
        for (const auto& point : points)
            path.push_back(at(point));
        m_nib.polyline(m_pixels, path, false, strength);
    }
    void dot(glm::vec2 point, float radius, float strength = 1) const { m_nib.dot(m_pixels, at(point), radius * m_scale.y, strength); }

private:
    image& m_pixels;
    pen& m_nib;
    glm::vec2 m_origin;
    glm::vec2 m_scale;
};

class beast_artist {
public:
    beast_artist(const creature_spec& spec, const sketch& d)
        : m_spec(spec)
        , m_d(d)
        , m_colour(makePalette(base_colours[spec[trait::colour]]))
    {
    }

    void draw()
    {
        switch (m_spec.kind) {
        case creature::slime: slime(); break;
        case creature::ooze: ooze(); break;
        case creature::spider: spider(); break;
        case creature::beetle: beetle(); break;
        case creature::bat: bat(); break;
        case creature::wolf: wolf(); break;
        case creature::rat: rat(); break;
        case creature::floating_eye: floatingEye(); break;
        case creature::drake: drake(); break;
        case creature::count: break;
        }
    }

private:
    int pick(trait part) const { return m_spec[part]; }

    // Broken bands and spots leave some of the underlying wash visible.
    void pattern(glm::vec2 centre, glm::vec2 radius) const
    {
        const auto patch = m_d.placed(centre, radius);
        if (pick(trait::pattern) == 1) {
            patch.oval({ -0.55f, -0.28f }, { 0.20f, 0.25f }, m_colour.dark, 0);
            patch.oval({ -0.12f, 0.38f }, { 0.14f, 0.17f }, m_colour.dark, 0);
            patch.oval({ 0.20f, -0.55f }, { 0.13f, 0.16f }, m_colour.dark, 0);
            patch.oval({ 0.57f, 0.08f }, { 0.23f, 0.28f }, m_colour.dark, 0);
        } else if (pick(trait::pattern) == 2) {
            for (float x : { -0.58f, -0.04f, 0.5f })
                patch.shape({ { x - 0.17f, -0.58f }, { x + 0.12f, -0.69f }, { x + 0.20f, -0.06f },
                                { x - 0.02f, 0.68f }, { x, 0.03f } }, m_colour.dark, 0);
        }
    }

    void eye(glm::vec2 at, float radius) const
    {
        m_d.oval(at, { radius, radius * 0.92f }, eye_white, 0.8f);
        m_d.oval(at + glm::vec2(-radius * 0.17f, 0), { radius * 0.47f, radius * 0.65f }, ink_colour, 0);
        if (radius >= 3)
            m_d.oval(at + glm::vec2(-radius * 0.32f, -radius * 0.32f), glm::vec2(radius * 0.21f), eye_white, 0);
    }

    void eyes(glm::vec2 centre, float spacing, float size) const
    {
        if (pick(trait::eyes) == 1) {
            eye(centre, size * 1.45f);
            return;
        }
        eye(centre - glm::vec2(spacing, 0.7f), size * 0.85f);
        eye(centre + glm::vec2(spacing, 0), size);
        if (pick(trait::eyes) == 2) {
            for (float side : { -1.0f, 1.0f }) {
                eye(centre + glm::vec2(side * spacing * 0.56f, -size * 1.7f), size * 0.48f);
                eye(centre + glm::vec2(side * spacing * 1.25f, -size * 1.38f), size * 0.43f);
            }
        }
    }

    void mouth(glm::vec2 centre, float width) const
    {
        const auto jaw = m_d.placed(centre, glm::vec2(width / 10));
        jaw.shape({ { -10, -2 }, { -3, 0 }, { 4, 0 }, { 10, -3 }, { 7, 2 }, { 1, 4 }, { -5, 3 } }, ink_colour, 0);
        if (pick(trait::teeth) == 0)
            return;
        for (float side : { -1.0f, 1.0f }) {
            const auto tooth = jaw.placed({ side * 6, 0 }, { side, 1 });
            if (pick(trait::teeth) == 1)
                tooth.shape({ { -2, -0.7f }, { 2, -1.4f }, { 0.5f, 3 }, { -1.5f, 6 } }, bone, 0.6f);
            else
                tooth.shape({ { -2, 2 }, { 0, 0 }, { 3, -6 }, { 3, -1 }, { 1, 2.7f } }, bone, 0.6f);
        }
    }

    void slime() const
    {
        m_d.roundedShape({ { -36, 95 }, { -37, 89 }, { -32, 81 }, { -30, 70 }, { -25, 63 }, { -22, 51 },
                      { -15, 42 }, { -6, 38 }, { 3, 39 }, { 10, 44 }, { 14, 52 }, { 24, 56 }, { 29, 63 },
                      { 30, 72 }, { 27, 81 }, { 31, 87 }, { 38, 91 }, { 39, 96 }, { 34, 99 }, { 22, 99 },
                      { 15, 96 }, { 8, 101 }, { -3, 102 }, { -12, 98 }, { -18, 100 }, { -28, 100 } }, m_colour.body);
        m_d.shape({ { 27, 62 }, { 29, 72 }, { 26, 82 }, { 30, 88 }, { 37, 92 }, { 38, 96 }, { 31, 98 },
                      { 21, 97 }, { 15, 94 }, { 6, 100 }, { -3, 100 }, { -12, 96 }, { -21, 99 }, { -32, 96 },
                      { -29, 92 }, { -18, 92 }, { -7, 95 }, { 4, 93 }, { 13, 85 }, { 18, 84 }, { 23, 79 } }, m_colour.dark, 0);
        pattern({ 6, 60 }, { 17, 8 });
        m_d.shape({ { -25, 68 }, { -21, 53 }, { -16, 46 }, { -10, 43 }, { -7, 44 }, { -10, 49 },
                      { -15, 53 }, { -19, 64 } }, m_colour.light, 0);
        m_d.oval({ 22, 76 }, { 2.8f, 3.5f }, m_colour.light, 0);
        m_d.oval({ 18, 81 }, { 1.3f, 1.3f }, m_colour.light, 0);
        m_d.oval({ -27, 74 }, { 2.3f, 3.4f }, eye_white, 0);
        eyes({ -3, 71 }, 8, 4.8f);
        mouth({ -3, 81 }, 8);
    }

    void ooze() const
    {
        // Unequal pseudopods frame a sunken face. The low lip spreads onto the ground.
        m_d.roundedShape({ { -48, 96 }, { -43, 91 }, { -35, 88 }, { -31, 82 }, { -33, 75 }, { -38, 71 }, { -39, 64 },
                      { -37, 61 }, { -32, 63 }, { -27, 71 }, { -22, 74 }, { -15, 68 }, { -5, 67 }, { 2, 70 },
                      { 10, 67 }, { 17, 57 }, { 19, 49 }, { 24, 45 }, { 29, 46 }, { 32, 51 }, { 31, 56 },
                      { 26, 60 }, { 24, 68 }, { 29, 79 }, { 28, 85 }, { 34, 88 }, { 43, 87 }, { 48, 92 },
                      { 45, 96 }, { 32, 98 }, { 23, 96 }, { 13, 101 }, { -2, 102 }, { -12, 98 }, { -25, 101 },
                      { -40, 100 } }, m_colour.body);
        m_d.shape({ { 29, 49 }, { 30, 54 }, { 24, 60 }, { 22, 70 }, { 27, 80 }, { 25, 87 }, { 33, 91 },
                      { 44, 90 }, { 46, 93 }, { 32, 96 }, { 22, 94 }, { 12, 99 }, { 0, 100 }, { -12, 96 },
                      { -27, 99 }, { -38, 97 }, { -23, 95 }, { -13, 91 }, { 0, 94 }, { 12, 90 }, { 18, 79 }, { 17, 72 } }, m_colour.dark, 0);
        m_d.oval({ 23, 52 }, { 2.6f, 3.6f }, m_colour.light, 0);
        m_d.shape({ { -32, 88 }, { -26, 80 }, { -21, 77 }, { -22, 80 }, { -27, 86 } }, m_colour.light, 0);
        m_d.oval({ 9, 76 }, { 2.9f, 2.3f }, m_colour.light, 0);
        m_d.oval({ -33, 66 }, { 1.5f, 2.3f }, m_colour.light, 0);
        pattern({ -3, 89 }, { 30, 8 });
        eyes({ -8, 78 }, 8, 3.6f);
        mouth({ -6, 85 }, 13);
    }

    void jointedLeg(const sketch& side, glm::vec2 hip, glm::vec2 knee, glm::vec2 foot, float width) const
    {
        side.shape({ hip - glm::vec2(0, width), knee - glm::vec2(0, width), knee + glm::vec2(width, 0),
                       foot, foot + glm::vec2(-width, -3), knee + glm::vec2(-0.8f, width), hip + glm::vec2(0, width) }, m_colour.dark, 0.8f);
    }

    void spider() const
    {
        for (float sign : { -1.0f, 1.0f }) {
            const auto side = m_d.placed({ 0, 0 }, { sign, 1 });
            jointedLeg(side, { 10, 65 }, { 32, 31 }, { 42, 42 }, 1.8f);
            jointedLeg(side, { 11, 68 }, { 43, 49 }, { 51, 63 }, 2.0f);
            jointedLeg(side, { 13, 71 }, { 45, 68 }, { 48, 90 }, 2.1f);
            jointedLeg(side, { 12, 75 }, { 32, 82 }, { 34, 100 }, 2.2f);
        }
        m_d.roundedShape({ { -13, 64 }, { -23, 55 }, { -25, 42 }, { -21, 30 }, { -12, 22 }, { -2, 19 }, { 11, 21 },
                      { 21, 29 }, { 25, 40 }, { 23, 53 }, { 13, 64 }, { 6, 69 }, { -4, 69 } }, m_colour.body);
        m_d.shape({ { -13, 27 }, { -4, 23 }, { 5, 24 }, { 1, 28 }, { -9, 31 }, { -18, 39 } }, m_colour.light, 0);
        m_d.shape({ { 20, 31 }, { 24, 41 }, { 21, 53 }, { 11, 64 }, { 2, 67 }, { 9, 54 }, { 17, 47 } }, m_colour.dark, 0);
        pattern({ 0, 43 }, { 23, 21 });
        m_d.shape({ { -15, 65 }, { -9, 60 }, { 6, 59 }, { 15, 63 }, { 18, 72 }, { 14, 81 }, { 6, 85 },
                      { -7, 85 }, { -15, 80 }, { -18, 72 } }, m_colour.dark);
        eyes({ 0, 72 }, 6.7f, 3.7f);
        for (float sign : { -1.0f, 1.0f }) {
            const auto palp = m_d.placed({ sign * 6, 81 }, { sign, 1 });
            palp.oval({ 0, 0 }, { 3.8f, 4.5f }, m_colour.body, 0.8f);
            if (pick(trait::teeth)) {
                const float tip = pick(trait::teeth) == 1 ? 10 : 15;
                palp.shape({ { -2, 3 }, { 3, 1 }, { 4, 8 }, { -2, tip }, { 0, 7 } }, bone, 0.7f);
            }
        }
    }

    void beetle() const
    {
        for (float sign : { -1.0f, 1.0f }) {
            const auto side = m_d.placed({ 0, 0 }, { sign, 1 });
            jointedLeg(side, { 14, 46 }, { 32, 39 }, { 37, 27 }, 1.8f);
            jointedLeg(side, { 19, 56 }, { 38, 57 }, { 44, 67 }, 2);
            jointedLeg(side, { 19, 68 }, { 34, 78 }, { 36, 93 }, 2.2f);
            side.stroke({ { 7, 36 }, { 17, 25 }, { 24, 23 } }, 0.8f);
            side.oval({ 24, 23 }, { 3, 1.6f }, m_colour.dark, 0.6f);
        }
        m_d.oval({ 0, 41 }, { 16, 13 }, m_colour.dark);
        m_d.oval({ 0, 54 }, { 25, 17 }, m_colour.body);
        m_d.shape({ { -24, 52 }, { -14, 49 }, { 0, 52 }, { 14, 48 }, { 24, 52 }, { 29, 64 }, { 28, 78 },
                      { 20, 91 }, { 10, 98 }, { 1, 101 }, { -11, 98 }, { -22, 89 }, { -28, 76 }, { -28, 63 } }, m_colour.body);
        m_d.shape({ { 15, 50 }, { 23, 53 }, { 28, 65 }, { 26, 78 }, { 19, 90 }, { 8, 97 }, { 2, 99 },
                      { 11, 86 }, { 20, 77 }, { 22, 63 } }, m_colour.dark, 0);
        pattern({ 0, 71 }, { 26, 22 });
        m_d.shape({ { -22, 62 }, { -18, 55 }, { -12, 53 }, { -9, 55 }, { -15, 59 }, { -21, 71 } }, m_colour.light, 0);
        m_d.shape({ { 4, 54 }, { 13, 51 }, { 18, 53 }, { 11, 54 }, { 5, 59 } }, m_colour.light, 0);
        m_d.stroke({ { 0, 52 }, { -1, 67 }, { 1, 85 }, { 1, 99 } }, 1);
        eyes({ 0, 39 }, 9, 3);
        for (float sign : { -1.0f, 1.0f }) {
            const auto jaw = m_d.placed({ sign * 8, 33 }, { sign, 1 });
            if (pick(trait::teeth)) {
                const float length = pick(trait::teeth) == 2 ? 13 : 8;
                jaw.shape({ { -2, 0 }, { 3, 1 }, { 5, -5 }, { -1, -length }, { 1, -5 } }, m_colour.dark, 0.8f);
            }
        }
        if (pick(trait::horns)) {
            const float tip = pick(trait::horns) == 2 ? 8 : 20;
            m_d.shape({ { -4, 36 }, { -4, 27 }, { -2, tip + 4 }, { -6, tip }, { 0, tip + 1 },
                          { 4, tip - 2 }, { 2, tip + 6 }, { 2, 27 }, { 4, 35 } }, m_colour.body, 0.9f);
        }
    }

    void bat() const
    {
        for (float sign : { -1.0f, 1.0f }) {
            const auto wing = m_d.placed({ 0, 0 }, { sign, 1 });
            wing.shape({ { 6, 55 }, { 18, 41 }, { 28, 22 }, { 32, 18 }, { 31, 25 }, { 43, 31 }, { 54, 44 },
                           { 47, 42 }, { 42, 44 }, { 39, 49 }, { 37, 58 }, { 30, 53 }, { 24, 55 },
                           { 21, 66 }, { 16, 61 }, { 11, 64 }, { 7, 70 } }, m_colour.dark);
            wing.shape({ { 10, 55 }, { 28, 27 }, { 22, 49 }, { 19, 59 }, { 15, 57 } }, m_colour.body, 0);
            wing.shape({ { 32, 28 }, { 42, 34 }, { 48, 40 }, { 42, 40 }, { 37, 48 } }, m_colour.body, 0);
            wing.stroke({ { 7, 56 }, { 19, 44 }, { 29, 26 }, { 33, 39 }, { 37, 55 } }, 0.8f);
            wing.stroke({ { 29, 27 }, { 25, 44 }, { 21, 63 } }, 0.6f);
            wing.stroke({ { 3, 70 }, { 7, 79 }, { 11, 81 }, { 11, 78 } }, 0.85f);
        }
        m_d.shape({ { -10, 49 }, { 9, 48 }, { 12, 57 }, { 9, 64 }, { 6, 72 }, { 1, 78 }, { -3, 74 }, { -7, 75 }, { -11, 62 } }, m_colour.body);
        pattern({ 0, 62 }, { 10, 12 });
        for (float sign : { -1.0f, 1.0f }) {
            const auto ear = m_d.placed({ sign * 6, 43 }, { sign, 1 });
            ear.shape({ { -2, -6 }, { 3, -19 }, { 11, -28 }, { 12, -15 }, { 8, -3 }, { 2, 0 } }, m_colour.body);
            ear.shape({ { 2, -6 }, { 5, -16 }, { 9, -22 }, { 8, -13 }, { 5, -5 } }, rose, 0);
        }
        m_d.shape({ { -13, 39 }, { -6, 34 }, { 0, 36 }, { 6, 34 }, { 13, 38 }, { 12, 44 }, { 14, 48 },
                      { 9, 47 }, { 6, 53 }, { 2, 53 }, { 0, 57 }, { -6, 53 }, { -12, 48 } }, m_colour.body);
        eyes({ 0, 40.5f }, 5.6f, 2.9f);
        m_d.shape({ { -3, 47 }, { 0, 44.5f }, { 3, 47 }, { 0, 49 } }, rose, 0.6f);
        mouth({ 0, 50 }, 5.5f);
    }

    void wolf() const
    {
        // The far legs and raised brush sit behind the long flank.
        m_d.shape({ { -22, 68 }, { -12, 67 }, { -13, 82 }, { -20, 91 }, { -21, 96 }, { -31, 96 }, { -29, 92 }, { -25, 90 } }, m_colour.dark);
        m_d.shape({ { 8, 67 }, { 21, 66 }, { 16, 78 }, { 19, 83 }, { 12, 94 }, { 3, 94 }, { 4, 91 }, { 9, 89 }, { 11, 83 }, { 5, 77 } }, m_colour.dark);
        m_d.shape({ { 17, 61 }, { 30, 53 }, { 38, 42 }, { 42, 31 }, { 44, 39 }, { 49, 32 }, { 48, 44 },
                      { 51, 41 }, { 47, 55 }, { 40, 63 }, { 31, 66 }, { 23, 72 } }, m_colour.body);
        m_d.shape({ { 37, 46 }, { 42, 33 }, { 43, 42 }, { 48, 35 }, { 46, 46 }, { 49, 44 }, { 44, 55 }, { 40, 57 }, { 41, 51 }, { 36, 54 } }, m_colour.light, 0);
        m_d.shape({ { -27, 48 }, { -14, 42 }, { 0, 48 }, { 17, 50 }, { 27, 56 }, { 30, 66 }, { 25, 78 },
                      { 30, 84 }, { 27, 96 }, { 24, 100 }, { 14, 100 }, { 15, 96 }, { 22, 94 }, { 22, 86 },
                      { 12, 80 }, { 6, 72 }, { -7, 75 }, { -12, 81 }, { -12, 96 }, { -15, 101 }, { -26, 101 },
                      { -25, 97 }, { -19, 94 }, { -20, 81 }, { -28, 72 }, { -33, 60 } }, m_colour.body);
        m_d.shape({ { -7, 74 }, { 6, 69 }, { 13, 71 }, { 19, 66 }, { 23, 58 }, { 26, 59 }, { 25, 69 }, { 20, 76 },
                      { 19, 80 }, { 24, 85 }, { 23, 88 }, { 15, 81 }, { 10, 79 }, { 5, 73 }, { -8, 76 } }, m_colour.dark, 0);
        pattern({ 4, 58 }, { 18, 9 });
        m_d.stroke({ { -22, 99 }, { -20, 97 } }, 0.65f);
        m_d.stroke({ { 18, 98 }, { 20, 96 } }, 0.65f);
        m_d.shape({ { -28, 52 }, { -14, 47 }, { -7, 53 }, { -2, 57 }, { -9, 57 }, { -4, 63 }, { -12, 61 },
                      { -10, 70 }, { -18, 67 }, { -21, 75 }, { -29, 68 }, { -27, 63 }, { -34, 61 } }, m_colour.light, 0.65f);
        m_d.shape({ { -43, 49 }, { -36, 40 }, { -38, 25 }, { -29, 31 }, { -23, 29 }, { -12, 23 },
                      { -14, 35 }, { -8, 45 }, { -4, 50 }, { -13, 49 }, { -9, 55 }, { -18, 54 }, { -24, 60 },
                      { -33, 58 }, { -39, 54 }, { -47, 55 }, { -51, 50 } }, m_colour.body);
        m_d.shape({ { -22, 32 }, { -14, 26 }, { -17, 36 } }, m_colour.dark, 0);
        m_d.shape({ { -26, 37 }, { -19, 34 }, { -15, 37 }, { -18, 41 }, { -24, 44 }, { -21, 40 } }, m_colour.dark, 0);
        eyes({ -31, 42 }, 5, 2.9f);
        m_d.shape({ { -49, 49 }, { -38, 47 }, { -33, 49 }, { -28, 51 }, { -34, 55 }, { -43, 55 } }, m_colour.light, 0);
        m_d.shape({ { -52, 48 }, { -46, 47 }, { -44, 50 }, { -48, 53 }, { -51, 52 } }, ink_colour, 0.4f);
        mouth({ -39, 54 }, 6.5f);
    }

    void rat() const
    {
        m_d.shape({ { 16, 81 }, { 30, 75 }, { 42, 69 }, { 47, 60 }, { 46, 54 }, { 40, 49 }, { 31, 48 },
                      { 27, 45 }, { 34, 46 }, { 42, 46 }, { 49, 51 }, { 52, 59 }, { 50, 67 }, { 43, 75 }, { 25, 87 } }, rose, 0.85f);
        m_d.shape({ { -16, 85 }, { -12, 86 }, { -15, 97 }, { -26, 98 }, { -27, 96 }, { -18, 93 } }, rose, 0.8f);
        m_d.roundedShape({ { -28, 72 }, { -20, 62 }, { -9, 52 }, { 4, 47 }, { 15, 47 }, { 24, 52 }, { 30, 62 },
                      { 32, 74 }, { 30, 85 }, { 22, 91 }, { 10, 95 }, { -7, 94 }, { -19, 89 }, { -30, 83 } }, m_colour.body);
        m_d.shape({ { 26, 58 }, { 31, 70 }, { 30, 82 }, { 22, 90 }, { 12, 93 }, { 4, 93 }, { 14, 87 }, { 21, 81 }, { 25, 69 } }, m_colour.dark, 0);
        m_d.shape({ { -6, 55 }, { 4, 50 }, { 14, 50 }, { 17, 52 }, { 7, 53 }, { 0, 56 } }, m_colour.light, 0);
        pattern({ 8, 67 }, { 19, 15 });
        m_d.stroke({ { 14, 75 }, { 9, 78 }, { 7, 84 }, { 10, 88 } }, 0.6f);
        m_d.shape({ { 10, 88 }, { 17, 88 }, { 15, 94 }, { 9, 98 }, { -1, 99 }, { -3, 97 }, { 2, 94 }, { 7, 93 } }, rose, 0.8f);
        m_d.oval({ -31, 60 }, { 6.5f, 8 }, m_colour.dark);
        m_d.shape({ { -46, 78 }, { -40, 72 }, { -36, 63 }, { -27, 59 }, { -17, 60 }, { -11, 69 }, { -12, 78 },
                      { -17, 83 }, { -26, 85 }, { -36, 84 }, { -46, 81 } }, m_colour.body);
        m_d.oval({ -16, 59 }, { 8.5f, 10 }, m_colour.body);
        m_d.oval({ -15, 59 }, { 5.5f, 6.4f }, rose, 0);
        m_d.stroke({ { -19, 61 }, { -18, 57 }, { -15, 56 } }, 0.55f);
        eyes({ -31, 71 }, 4.3f, 2.9f);
        if (pick(trait::teeth)) {
            const float tip = pick(trait::teeth) == 2 ? 90 : 86;
            m_d.shape({ { -43, 81 }, { -38, 81 }, { -39, tip }, { -42, tip - 1 } }, bone, 0.65f);
        }
        m_d.oval({ -46, 79 }, { 3.5f, 2.5f }, rose, 0.7f);
        m_d.stroke({ { -40, 79 }, { -45, 75 }, { -52, 73 } }, 0.55f);
        m_d.stroke({ { -39, 81 }, { -48, 82 }, { -53, 85 } }, 0.55f);
    }

    void floatingEye() const
    {
        m_d.oval({ 0, 98 }, { 15, 1.7f }, glm::vec4(0.78f, 0.75f, 0.70f, 1), 0);
        for (float sign : { -1.0f, 1.0f }) {
            const auto fin = m_d.placed({ sign * 12, 72 }, { sign, 1 });
            fin.shape({ { -6, -6 }, { 5, -8 }, { 7, 3 }, { 3, 11 }, { 3, 16 }, { 7, 20 },
                          { 1, 18 }, { -2, 12 }, { 1, 3 } }, m_colour.dark, 0.8f);
        }
        const int stalks = std::array { 2, 0, 6 }[pick(trait::eyes)];
        for (int stalk = 0; stalk < stalks; ++stalk) {
            const float fan = (stalk - (stalks - 1) * 0.5f) / stalks;
            const glm::vec2 tip { fan * 85, 7 + std::abs(fan) * 46 };
            const float root = fan * 52;
            m_d.shape({ { root - 2.5f, 36 }, { tip.x - 2, tip.y + 9 }, { tip.x - 1.5f, tip.y },
                          { tip.x + 1.5f, tip.y }, { tip.x + 1, tip.y + 8 }, { root + 3, 34 } }, m_colour.dark, 0.65f);
            eye(tip, 3.5f);
        }
        m_d.roundedShape({ { -31, 49 }, { -27, 36 }, { -15, 26 }, { -3, 23 }, { 11, 24 }, { 24, 32 }, { 31, 46 },
                      { 32, 56 }, { 25, 69 }, { 14, 77 }, { 3, 82 }, { -12, 78 }, { -24, 70 }, { -30, 60 } }, m_colour.body);
        pattern({ 0, 62 }, { 25, 16 });
        m_d.shape({ { -25, 47 }, { -18, 38 }, { -8, 34 }, { 5, 34 }, { 16, 38 }, { 24, 47 }, { 21, 54 },
                      { 11, 61 }, { -1, 63 }, { -14, 60 }, { -22, 55 } }, eye_white);
        m_d.oval({ -4, 48 }, { 11, 12.5f }, amber, 0.85f);
        m_d.oval({ -5, 48 }, { 4, 10 }, ink_colour, 0);
        m_d.oval({ -8, 43 }, { 2.8f, 2.6f }, eye_white, 0);
        m_d.stroke({ { -23, 40 }, { -14, 33 }, { -5, 31 } }, 0.7f);
        m_d.stroke({ { 8, 64 }, { 18, 61 }, { 24, 55 } }, 0.7f);
        mouth({ 0, 71 }, 10);
    }

    void drake() const
    {
        // The near wing folds over the haunch. The long throat and far wing show beyond it.
        m_d.shape({ { -7, 68 }, { -24, 48 }, { -34, 23 }, { -38, 17 }, { -39, 38 }, { -45, 51 },
                      { -35, 50 }, { -28, 55 }, { -25, 64 }, { -18, 61 }, { -12, 73 } }, m_colour.dark);
        m_d.shape({ { 8, 84 }, { 26, 88 }, { 37, 84 }, { 44, 75 }, { 43, 68 }, { 48, 72 }, { 48, 81 },
                      { 43, 89 }, { 31, 96 }, { 14, 98 }, { 2, 94 } }, m_colour.body);
        m_d.shape({ { -14, 41 }, { -7, 40 }, { -7, 45 }, { -1, 46 }, { -3, 50 }, { 2, 53 }, { 0, 59 }, { -11, 55 } }, m_colour.dark, 0.8f);
        m_d.shape({ { -25, 39 }, { -10, 38 }, { -7, 52 }, { 4, 59 }, { 17, 67 }, { 22, 81 }, { 17, 93 },
                      { 9, 96 }, { -6, 95 }, { -17, 87 }, { -24, 75 }, { -26, 64 }, { -21, 52 } }, m_colour.body);
        m_d.shape({ { -24, 43 }, { -19, 43 }, { -16, 57 }, { -17, 68 }, { -12, 79 }, { -2, 90 },
                      { -7, 92 }, { -17, 84 }, { -23, 74 }, { -25, 64 }, { -21, 52 } }, m_colour.light, 0);
        for (float y : { 56.0f, 63.0f, 70.0f })
            m_d.stroke({ { -23, y }, { -17.5f, y + 2 } }, 0.5f);
        m_d.shape({ { 0, 69 }, { 9, 50 }, { 23, 33 }, { 36, 18 }, { 38, 12 }, { 40, 23 }, { 37, 39 },
                      { 41, 51 }, { 33, 50 }, { 28, 53 }, { 23, 64 }, { 17, 62 }, { 9, 73 }, { 4, 77 } }, m_colour.body);
        m_d.shape({ { 35, 24 }, { 33, 38 }, { 37, 48 }, { 29, 48 }, { 24, 55 }, { 25, 43 } }, m_colour.dark, 0);
        m_d.stroke({ { 4, 70 }, { 14, 51 }, { 35, 23 }, { 26, 46 }, { 23, 61 } }, 0.85f);
        m_d.shape({ { 16, 52 }, { 29, 33 }, { 24, 45 }, { 12, 66 } }, m_colour.light, 0);
        pattern({ 1, 79 }, { 13, 10 });
        m_d.shape({ { -14, 76 }, { -8, 80 }, { -9, 89 }, { -13, 95 }, { -18, 97 }, { -24, 97 }, { -22, 93 }, { -17, 91 } }, m_colour.dark);
        m_d.shape({ { 10, 78 }, { 16, 78 }, { 20, 85 }, { 17, 92 }, { 13, 95 }, { 15, 98 }, { 7, 100 },
                      { -2, 100 }, { 0, 96 }, { 6, 94 }, { 10, 89 }, { 6, 86 } }, m_colour.body);
        m_d.shape({ { 0, 96 }, { 4, 96 }, { 3, 99 }, { -3, 100 } }, bone, 0.5f);
        m_d.shape({ { 6, 97 }, { 9, 96 }, { 9, 99 }, { 5, 101 } }, bone, 0.5f);
        if (pick(trait::horns)) {
            const float rise = pick(trait::horns) == 2 ? 13 : 6;
            for (float x : { -25.0f, -12.0f })
                m_d.shape({ { x - 3, 30 }, { x - 1, 22 }, { x + 6, 19 - rise }, { x + 5, 20 },
                              { x + 2, 28 } }, bone, 0.8f);
        }
        m_d.shape({ { -41, 38 }, { -32, 33 }, { -28, 26 }, { -18, 24 }, { -11, 26 }, { -2, 24 },
                      { -6, 32 }, { 1, 34 }, { -8, 38 }, { -5, 42 }, { -16, 43 }, { -21, 48 }, { -33, 47 }, { -41, 44 } }, m_colour.body);
        eyes({ -23, 33 }, 4.4f, 2.9f);
        m_d.shape({ { -41, 38 }, { -33, 36 }, { -27, 39 }, { -23, 40 }, { -29, 44 }, { -39, 44 } }, m_colour.light, 0);
        m_d.dot({ -37, 39 }, 1);
        mouth({ -32, 44 }, 8);
    }

    const creature_spec& m_spec;
    const sketch& m_d;
    palette m_colour;
};

}

const char* creatureName(creature kind)
{
    return creature_names[static_cast<size_t>(kind)];
}

const char* traitName(trait part)
{
    return traits[static_cast<size_t>(part)].name;
}

std::span<const char* const> traitOptions(trait part)
{
    return traits[static_cast<size_t>(part)].options;
}

bool creatureUses(creature kind, trait part)
{
    return uses[static_cast<size_t>(kind)] & bit(part);
}

creature_spec& creature_spec::set(trait part, int option)
{
    const int count = static_cast<int>(traitOptions(part).size());
    choice[static_cast<size_t>(part)] = static_cast<uint8_t>(((option % count) + count) % count);
    return *this;
}

creature_spec creature_spec::random(uint32_t seed)
{
    std::mt19937 rng(seed);
    creature_spec spec;
    spec.seed = seed;
    spec.kind = static_cast<creature>(rng() % creature_count);
    for (size_t part = 0; part < trait_count; ++part)
        spec.set(static_cast<trait>(part), static_cast<int>(rng() % traitOptions(static_cast<trait>(part)).size()));
    return spec;
}

image drawCreature(const creature_spec& spec, int size)
{
    const float scale = static_cast<float>(size) / 128.0f;
    const float height = std::array { 70.0f, 88.0f, 104.0f }[spec[trait::size]];
    image pixels(size, size, glm::u8vec4(0));
    pen nib;
    nib.seed(spec.seed);
    nib.thickness = 1.55f * scale;
    nib.amplitude = 0.75f * scale;
    nib.frequency = 0.10f / scale;
    nib.pressure = 0.35f;
    // The ground sits at 118 of 128, leaving room for drips, feet and shadows below it at small sizes.
    const sketch d(pixels, nib, glm::vec2(64, 118 - height) * scale, glm::vec2(height * scale / 100));
    beast_artist(spec, d).draw();
    pixels.compositeInk(ink_colour);
    return pixels;
}

std::optional<monster_spec> monster_spec::named(std::string_view kind, uint32_t seed)
{
    const auto species = featureOptions(feature::species);
    for (size_t index = 0; index < species.size(); ++index) {
        if (kind != species[index])
            continue;
        monster_spec spec;
        spec.humanoid = true;
        spec.body = index ? character_spec::randomMonster(seed) : character_spec::random(seed);
        spec.body.set(feature::species, static_cast<int>(index)).suitSpecies();
        return spec;
    }
    for (size_t index = 0; index < creature_count; ++index) {
        if (kind != creature_names[index])
            continue;
        monster_spec spec;
        spec.beast = creature_spec::random(seed);
        spec.beast.kind = static_cast<creature>(index);
        return spec;
    }
    return std::nullopt;
}

monster_spec monster_spec::random(uint32_t seed)
{
    monster_spec spec;
    spec.humanoid = seed % 2 == 0;
    if (spec.humanoid)
        spec.body = character_spec::randomMonster(seed);
    else
        spec.beast = creature_spec::random(seed);
    return spec;
}

image drawMonster(const monster_spec& spec, int size)
{
    return spec.humanoid ? drawCharacter(spec.body, size) : drawCreature(spec.beast, size);
}

image drawStandee(const monster_spec& spec, int size)
{
    const float scale = static_cast<float>(size) / 128;
    const int inner = static_cast<int>(std::lround(size * 0.84f));
    const image figure = drawMonster(spec, inner);
    // Figures stand at 121 of 128, creatures on the ground at 118.
    const float ground = (spec.humanoid ? 121.0f : 118.0f) / 128 * static_cast<float>(inner);
    const glm::ivec2 offset { (size - inner) / 2, static_cast<int>(std::lround(standee_ground * static_cast<float>(size) - ground)) };
    const auto solid = [&](int x, int y) { return figure.getPixel(x - offset.x, y - offset.y).a >= 128; };

    image out(size, size, glm::u8vec4(0));
    pen nib;
    nib.seed(spec.humanoid ? spec.body.seed : spec.beast.seed);
    nib.thickness = 1.55f * scale;
    nib.amplitude = 0.5f * scale;
    nib.frequency = 0.10f / scale;
    nib.pressure = 0.35f;

    // The card: the silhouette grown by `border`, then an ink edge fading over the next 1.5px.
    const float border = 3.0f * scale;
    const int reach = static_cast<int>(std::ceil(border + 1.5f));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float nearest = border + 2;
            for (int dy = -reach; dy <= reach; ++dy) {
                for (int dx = -reach; dx <= reach; ++dx) {
                    if (solid(x + dx, y + dy))
                        nearest = std::min(nearest, std::sqrt(static_cast<float>(dx * dx + dy * dy)));
                }
            }
            if (nearest <= border)
                out.setPixel(x, y, glm::u8vec4(250, 249, 245, 255));
            else if (nearest < border + 1.5f)
                out.ink(x, y, 1.0f - (nearest - border) / 1.5f);
        }
    }
    out.compositeInk(ink_colour);

    // The base the card stands in, in front of the card's foot.
    const glm::vec2 centre { static_cast<float>(size) * 0.5f, standee_ground * static_cast<float>(size) };
    const glm::vec2 radius { 0.3f * static_cast<float>(size), 0.06f * static_cast<float>(size) };
    std::vector<glm::vec2> rim;
    for (int step = 0; step < 48; ++step) {
        const float angle = static_cast<float>(step) * 6.2831853f / 48;
        rim.push_back(centre + radius * glm::vec2(std::cos(angle), std::sin(angle)));
    }
    out.fillPolygon(rim, { 0.33f, 0.34f, 0.38f, 1.0f });
    nib.ellipse(out, centre, radius);
    out.compositeInk(ink_colour);

    // The figure over both.
    for (int y = 0; y < inner; ++y) {
        for (int x = 0; x < inner; ++x) {
            const glm::vec4 top = glm::vec4(figure.getPixel(x, y)) / 255.0f;
            if (top.a <= 0)
                continue;
            const glm::vec4 under = glm::vec4(out.getPixel(x + offset.x, y + offset.y)) / 255.0f;
            const float alpha = top.a + under.a * (1 - top.a);
            const glm::vec3 colour = (glm::vec3(top) * top.a + glm::vec3(under) * under.a * (1 - top.a)) / alpha;
            out.setPixel(x + offset.x, y + offset.y, glm::u8vec4(glm::round(glm::vec4(colour, alpha) * 255.0f)));
        }
    }
    return out;
}
