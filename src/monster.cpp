#include "monster.h"

#include <algorithm>
#include <cmath>
#include <numbers>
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
    return { glm::vec4(base, 1), glm::vec4(base * 0.68f, 1), glm::vec4(glm::mix(base, glm::vec3(0.96f, 0.93f, 0.85f), 0.55f), 1) };
}

const glm::vec3 base_colours[] = {
    { 0.45f, 0.62f, 0.36f }, { 0.70f, 0.40f, 0.24f }, { 0.55f, 0.55f, 0.56f }, { 0.86f, 0.82f, 0.70f },
    { 0.52f, 0.38f, 0.64f }, { 0.80f, 0.64f, 0.30f }, { 0.28f, 0.55f, 0.60f }, { 0.66f, 0.20f, 0.22f },
};
static_assert(std::size(base_colours) == std::size(colours));

const glm::vec4 eye_white { 0.97f, 0.96f, 0.93f, 1 };
const glm::vec4 bone { 0.93f, 0.90f, 0.80f, 1 };
const glm::vec4 ink_colour { 0.12f, 0.11f, 0.10f, 0.95f };

/// Local coordinates for a creature: 100 units tall from the top of its box (y=0) to the
/// ground (y=100), centred on x=0. Each part is filled, outlined, and its ink committed
/// before the next part, so nearer parts cover the lines of those behind.
class sketch {
public:
    sketch(image& pixels, pen& nib, glm::vec2 origin, float scale)
        : m_pixels(pixels)
        , m_nib(nib)
        , m_origin(origin)
        , m_scale(scale)
    {
    }

    glm::vec2 at(glm::vec2 point) const { return m_origin + point * m_scale; }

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
    void dot(glm::vec2 point, float radius, float strength = 1) const { m_nib.dot(m_pixels, at(point), radius * m_scale, strength); }
    float unit() const { return m_nib.unit(); }

private:
    image& m_pixels;
    pen& m_nib;
    glm::vec2 m_origin;
    float m_scale;
};

std::vector<glm::vec2> mirrored(std::vector<glm::vec2> points)
{
    for (auto& point : points)
        point.x = -point.x;
    return points;
}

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

    // Spots or stripes over an elliptical area of the body.
    void pattern(glm::vec2 centre, glm::vec2 radius) const
    {
        if (pick(trait::pattern) == 1) {
            for (int spot = 0; spot < 6; ++spot) {
                const float angle = static_cast<float>(spot) * 2.4f + 0.5f;
                const float reach = 0.35f + 0.45f * static_cast<float>((spot * 7) % 5) / 4.0f;
                m_d.oval(centre + radius * reach * glm::vec2(std::cos(angle), std::sin(angle)), radius * 0.12f, m_colour.dark, 0.4f);
            }
        } else if (pick(trait::pattern) == 2) {
            for (float band : { -0.45f, 0.0f, 0.45f }) {
                const float y = centre.y + band * radius.y;
                const float half = radius.x * std::sqrt(std::max(0.0f, 1 - band * band)) * 0.85f;
                m_d.stroke({ { centre.x - half, y - 1 }, { centre.x, y + 1.5f }, { centre.x + half, y - 1 } }, 1.2f);
            }
        }
    }

    // Eyes centred on a point: a pair, one big eye, or a cluster.
    void eyes(glm::vec2 centre, float spacing, float size) const
    {
        const auto eye = [&](glm::vec2 at, float radius) {
            m_d.oval(at, glm::vec2(radius), eye_white, 0.7f);
            m_d.dot(at + glm::vec2(0, radius * 0.15f), radius * 0.5f);
        };
        switch (pick(trait::eyes)) {
        case 0:
            eye(centre - glm::vec2(spacing, 0), size);
            eye(centre + glm::vec2(spacing, 0), size);
            break;
        case 1:
            eye(centre, size * 1.6f);
            break;
        default:
            for (int index = 0; index < 6; ++index) {
                const float x = (static_cast<float>(index % 3) - 1) * spacing * 0.8f;
                const float y = (index < 3 ? -0.55f : 0.55f) * size * 1.5f;
                eye(centre + glm::vec2(x, y), size * 0.6f);
            }
            break;
        }
    }

    // A mouth across a point: a plain line, two fangs, or a tusked grin.
    void mouth(glm::vec2 centre, float width) const
    {
        m_d.stroke({ centre - glm::vec2(width, 1), centre + glm::vec2(0, 1.5f), centre + glm::vec2(width, -1) }, 0.9f);
        if (pick(trait::teeth) == 1) {
            for (float side : { -1.0f, 1.0f })
                m_d.shape({ centre + glm::vec2(side * width * 0.45f - 1.6f, 0.6f), centre + glm::vec2(side * width * 0.45f + 1.6f, 0.6f),
                              centre + glm::vec2(side * width * 0.45f, 6) }, bone, 0.6f);
        } else if (pick(trait::teeth) == 2) {
            for (float side : { -1.0f, 1.0f })
                m_d.shape({ centre + glm::vec2(side * width * 0.8f - 1.8f, -0.4f), centre + glm::vec2(side * width * 0.8f + 1.8f, -0.4f),
                              centre + glm::vec2(side * width * 0.95f, -9) }, bone, 0.6f);
        }
    }

    void slime() const
    {
        // A soft dome that bulges at the sides and settles flat on the ground.
        std::vector<glm::vec2> blob { { -34, 100 }, { 34, 100 } };
        for (int step = 0; step <= 28; ++step) {
            const float angle = std::numbers::pi_v<float> * static_cast<float>(step) / 28.0f;
            const float wobble = 1 + 0.04f * std::sin(static_cast<float>(step) * 0.9f);
            const float bulge = 1 + 0.12f * std::sin(angle) * std::sin(angle);
            blob.push_back({ 32 * std::cos(angle) * wobble * bulge, 100 - 60 * std::pow(std::max(0.0f, std::sin(angle)), 0.8f) * wobble });
        }
        m_d.shape(blob, m_colour.body);
        m_d.shape({ { 10, 46 }, { 28, 62 }, { 33, 98 }, { 20, 99 }, { 22, 70 } }, m_colour.dark, 0);
        pattern({ 0, 74 }, { 26, 20 });
        m_d.oval({ -15, 54 }, { 5, 7 }, m_colour.light, 0);
        for (float x : { -30.0f, 22.0f })
            m_d.oval({ x, 101 }, { 3, 2 }, m_colour.body, 0.6f);
        eyes({ 0, 70 }, 10, 5);
        mouth({ 0, 86 }, 9);
    }

    void ooze() const
    {
        m_d.shape({ { -46, 100 }, { -44, 90 }, { -36, 84 }, { -30, 74 }, { -18, 70 }, { -8, 66 }, { 4, 68 },
                      { 14, 64 }, { 26, 72 }, { 36, 78 }, { 44, 88 }, { 46, 100 } }, m_colour.body);
        m_d.shape({ { 14, 64 }, { 26, 72 }, { 36, 78 }, { 44, 88 }, { 46, 100 }, { 30, 100 }, { 30, 84 } }, m_colour.dark, 0);
        pattern({ 0, 88 }, { 36, 10 });
        for (glm::vec3 bubble : { glm::vec3 { -28, 86, 3 }, glm::vec3 { 30, 90, 2.5f }, glm::vec3 { 8, 76, 2 } })
            m_d.oval({ bubble.x, bubble.y }, glm::vec2(bubble.z), m_colour.light, 0.6f);
        eyes({ -4, 80 }, 10, 4.5f);
        mouth({ -4, 92 }, 10);
    }

    void spider() const
    {
        for (float side : { -1.0f, 1.0f }) {
            for (int leg = 0; leg < 4; ++leg) {
                const float y = 62 + leg * 5.0f;
                const glm::vec2 hip { side * 12, y }, knee { side * (34 + leg * 3.0f), y - 24 + leg * 3 }, foot { side * (40 + leg * 2.0f), 98 };
                m_d.stroke({ hip, knee, foot }, 1.6f);
            }
        }
        m_d.oval({ 0, 44 }, { 26, 24 }, m_colour.body);
        pattern({ 0, 44 }, { 22, 20 });
        m_d.oval({ 0, 74 }, { 17, 13 }, m_colour.dark);
        eyes({ 0, 70 }, 7, 3.2f);
        if (pick(trait::teeth)) {
            const float size = pick(trait::teeth) == 2 ? 1.6f : 1.0f;
            for (float side : { -1.0f, 1.0f })
                m_d.shape({ { side * 3, 84 }, { side * 7 * size, 85 }, { side * 4 * size, 84 + 9 * size }, { side * 2, 88 } }, m_colour.dark, 0.8f);
        }
    }

    void beetle() const
    {
        for (float side : { -1.0f, 1.0f }) {
            for (int leg = 0; leg < 3; ++leg) {
                const float y = 58 + leg * 10.0f;
                m_d.stroke({ { side * 24, y }, { side * 40, y + 4 }, { side * 42, 99 - (2 - leg) * 3.0f } }, 1.4f);
            }
        }
        m_d.oval({ 0, 62 }, { 31, 30 }, m_colour.body);
        m_d.shape({ { 0, 32 }, { 12, 40 }, { 26, 58 }, { 30, 72 }, { 22, 86 }, { 0, 92 } }, m_colour.dark, 0);
        m_d.stroke({ { 0, 34 }, { 0, 92 } }, 0.9f);
        pattern({ 0, 64 }, { 24, 22 });
        m_d.oval({ 0, 86 }, { 15, 10 }, m_colour.dark);
        if (pick(trait::horns) == 1)
            m_d.shape({ { -3, 80 }, { 3, 80 }, { 1, 66 }, { -1, 66 } }, m_colour.dark, 0.8f);
        else if (pick(trait::horns) == 2)
            m_d.shape({ { -4, 80 }, { 4, 80 }, { 6, 60 }, { 2, 42 }, { 8, 36 }, { 9, 44 }, { 1, 62 } }, m_colour.dark, 0.9f);
        eyes({ 0, 86 }, 7, 2.6f);
        if (pick(trait::teeth)) {
            const float size = pick(trait::teeth) == 2 ? 1.5f : 1.0f;
            for (float side : { -1.0f, 1.0f })
                m_d.shape({ { side * 4, 94 }, { side * 10 * size, 93 }, { side * 4, 94 + 5 * size } }, m_colour.dark, 0.7f);
        }
    }

    void bat() const
    {
        for (float side : { -1.0f, 1.0f }) {
            const std::vector<glm::vec2> wing { { 8, 48 }, { 24, 32 }, { 46, 28 }, { 44, 46 }, { 36, 42 }, { 32, 58 },
                { 24, 50 }, { 18, 64 }, { 10, 58 } };
            m_d.shape(side > 0 ? wing : mirrored(wing), side > 0 ? m_colour.dark : m_colour.body);
            m_d.stroke(side > 0 ? std::vector<glm::vec2> { { 24, 32 }, { 32, 58 } } : mirrored({ { 24, 32 }, { 32, 58 } }), 0.5f);
        }
        m_d.oval({ 0, 62 }, { 12, 17 }, m_colour.body);
        pattern({ 0, 64 }, { 9, 13 });
        for (float side : { -1.0f, 1.0f })
            m_d.shape({ { side * 4, 36 }, { side * 13, 22 }, { side * 12, 38 } }, m_colour.body, 0.8f);
        m_d.oval({ 0, 42 }, { 11, 10 }, m_colour.body);
        eyes({ 0, 40 }, 4.5f, 2.6f);
        mouth({ 0, 47 }, 4.5f);
        for (float side : { -1.0f, 1.0f })
            m_d.stroke({ { side * 4, 78 }, { side * 5, 84 } }, 0.8f);
    }

    void wolf() const
    {
        m_d.shape({ { 22, 84 }, { 34, 76 }, { 40, 62 }, { 44, 66 }, { 40, 82 }, { 28, 92 } }, m_colour.dark); // tail
        m_d.shape({ { -18, 52 }, { 18, 52 }, { 24, 80 }, { 20, 100 }, { -20, 100 }, { -24, 80 } }, m_colour.body);
        m_d.shape({ { -9, 56 }, { 9, 56 }, { 7, 80 }, { 0, 86 }, { -7, 80 } }, m_colour.light, 0.6f);
        pattern({ 0, 76 }, { 16, 16 });
        for (float side : { -1.0f, 1.0f }) {
            m_d.shape({ { side * 6, 78 }, { side * 16, 78 }, { side * 15, 98 }, { side * 6, 98 } }, m_colour.body, 0.9f);
            m_d.oval({ side * 11, 98 }, { 6, 3 }, m_colour.body, 0.8f);
        }
        for (float side : { -1.0f, 1.0f })
            m_d.shape({ { side * 6, 26 }, { side * 15, 10 }, { side * 17, 28 } }, m_colour.body, 0.9f);
        m_d.shape({ { -18, 32 }, { -14, 22 }, { 0, 18 }, { 14, 22 }, { 18, 32 }, { 14, 44 }, { 0, 50 }, { -14, 44 } }, m_colour.body);
        m_d.oval({ 0, 44 }, { 8, 8 }, m_colour.light, 0.8f);
        m_d.oval({ 0, 39 }, { 3, 2.2f }, ink_colour, 0.5f);
        eyes({ 0, 31 }, 7, 2.6f);
        mouth({ 0, 47 }, 5);
    }

    void rat() const
    {
        m_d.stroke({ { 18, 92 }, { 34, 88 }, { 42, 74 }, { 36, 64 } }, 1.4f); // tail
        m_d.shape({ { -14, 56 }, { 14, 56 }, { 22, 80 }, { 18, 98 }, { -18, 98 }, { -22, 80 } }, m_colour.body);
        m_d.oval({ 0, 82 }, { 9, 12 }, m_colour.light, 0.5f);
        pattern({ 0, 76 }, { 15, 16 });
        for (float side : { -1.0f, 1.0f })
            m_d.oval({ side * 14, 30 }, { 9, 9 }, m_colour.light, 0.9f);
        m_d.shape({ { -15, 36 }, { -10, 28 }, { 0, 26 }, { 10, 28 }, { 15, 36 }, { 8, 52 }, { 0, 60 }, { -8, 52 } }, m_colour.body);
        m_d.oval({ 0, 58 }, { 2.6f, 2 }, glm::vec4(0.82f, 0.52f, 0.52f, 1), 0.5f);
        for (float side : { -1.0f, 1.0f }) {
            m_d.stroke({ { side * 4, 56 }, { side * 16, 52 } }, 0.4f);
            m_d.stroke({ { side * 4, 58 }, { side * 16, 60 } }, 0.4f);
        }
        eyes({ 0, 40 }, 5.5f, 2.4f);
        if (pick(trait::teeth))
            m_d.shape({ { -2, 60 }, { 2, 60 }, { 2, pick(trait::teeth) == 2 ? 67.0f : 64.0f }, { -2, pick(trait::teeth) == 2 ? 67.0f : 64.0f } }, bone, 0.6f);
    }

    void floatingEye() const
    {
        m_d.oval({ 0, 97 }, { 18, 2.5f }, glm::vec4(0.75f, 0.72f, 0.66f, 1), 0); // shadow
        const int stalks = std::array { 2, 0, 6 }[pick(trait::eyes)];
        for (int stalk = 0; stalk < stalks; ++stalk) {
            const float x = (static_cast<float>(stalk) - static_cast<float>(stalks - 1) * 0.5f) * 9;
            const glm::vec2 tip { x * 1.3f, 8 + std::abs(x) * 0.3f };
            m_d.stroke({ { x * 0.6f, 30 }, { x * 1.1f, 18 }, tip }, 1.2f);
            m_d.oval(tip, glm::vec2(3), eye_white, 0.7f);
            m_d.dot(tip, 1.4f);
        }
        m_d.oval({ 0, 52 }, { 30, 30 }, m_colour.body);
        m_d.shape({ { 14, 26 }, { 28, 40 }, { 30, 58 }, { 22, 74 }, { 8, 82 }, { 18, 62 }, { 20, 44 } }, m_colour.dark, 0);
        pattern({ -6, 52 }, { 20, 24 });
        m_d.oval({ 0, 46 }, { 16, 13 }, eye_white, 0.9f);
        m_d.oval({ 0, 46 }, { 8, 8 }, m_colour.dark, 0.7f);
        m_d.dot({ 0, 46 }, 3.5f);
        mouth({ 0, 68 }, 12);
    }

    void drake() const
    {
        for (float side : { -1.0f, 1.0f }) {
            const std::vector<glm::vec2> wing { { 10, 52 }, { 26, 30 }, { 46, 20 }, { 42, 40 }, { 46, 56 }, { 34, 52 }, { 26, 66 }, { 16, 60 } };
            m_d.shape(side > 0 ? wing : mirrored(wing), m_colour.dark);
        }
        m_d.shape({ { 18, 86 }, { 34, 88 }, { 44, 78 }, { 46, 84 }, { 36, 96 }, { 20, 96 } }, m_colour.body); // tail
        m_d.oval({ 0, 72 }, { 20, 24 }, m_colour.body);
        m_d.shape({ { -9, 54 }, { 9, 54 }, { 10, 86 }, { 0, 92 }, { -10, 86 } }, m_colour.light, 0.6f);
        for (float y : { 62.0f, 70.0f, 78.0f, 86.0f })
            m_d.stroke({ { -8, y }, { 8, y } }, 0.5f);
        if (pick(trait::pattern))
            pattern({ 0, 72 }, { 18, 20 });
        for (float side : { -1.0f, 1.0f }) {
            m_d.shape({ { side * 10, 84 }, { side * 20, 84 }, { side * 19, 98 }, { side * 9, 98 } }, m_colour.body, 0.9f);
            for (int claw = 0; claw < 3; ++claw)
                m_d.stroke({ { side * (11 + claw * 3.5f), 97 }, { side * (11 + claw * 3.5f), 100 } }, 0.6f);
        }
        if (pick(trait::horns)) {
            const float length = pick(trait::horns) == 2 ? 1.6f : 1.0f;
            for (float side : { -1.0f, 1.0f })
                m_d.shape({ { side * 6, 24 }, { side * 10, 22 }, { side * (10 + 6 * length), 22 - 12 * length }, { side * 8, 18 } }, bone, 0.8f);
        }
        m_d.oval({ 0, 34 }, { 14, 13 }, m_colour.body);
        m_d.oval({ 0, 44 }, { 9, 7 }, m_colour.body, 0.8f);
        m_d.dot({ -3, 42 }, 0.9f);
        m_d.dot({ 3, 42 }, 0.9f);
        eyes({ 0, 31 }, 6, 2.6f);
        mouth({ 0, 48 }, 6);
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
    const sketch d(pixels, nib, glm::vec2(64, 118 - height) * scale, height * scale / 100);
    beast_artist(spec, d).draw();
    pixels.compositeInk(ink_colour);
    return pixels;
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
