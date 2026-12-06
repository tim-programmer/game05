#include "character.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

namespace {

constexpr const char* sexes[] = { "Male", "Female" };
constexpr const char* builds[] = { "Slim", "Average", "Heavy" };
constexpr const char* heights[] = { "Short", "Average", "Tall" };
constexpr const char* skins[] = { "Pale", "Fair", "Tan", "Olive", "Brown", "Dark" };
constexpr const char* faces[] = { "Oval", "Round", "Square" };
constexpr const char* eyes[] = { "Dots", "Almond", "Wide" };
constexpr const char* brows[] = { "Thin", "Thick", "Arched" };
constexpr const char* noses[] = { "Button", "Long", "Broad" };
constexpr const char* mouths[] = { "Smile", "Flat", "Frown" };
constexpr const char* hairs[] = { "Bald", "Short", "Long", "Ponytail", "Spiky", "Bun" };
constexpr const char* hair_colours[] = { "Black", "Brown", "Auburn", "Blond", "Grey", "White" };
constexpr const char* beards[] = { "None", "Stubble", "Short", "Long", "Goatee" };
constexpr const char* clothes[] = { "Tunic", "Robe", "Dress" };
constexpr const char* cloth_colours[] = { "Red", "Blue", "Green", "Ochre", "Purple", "Grey" };
constexpr const char* armours[] = { "None", "Leather", "Chain", "Plate" };
constexpr const char* helmets[] = { "None", "Hood", "Cap", "Helm" };
constexpr const char* weapons[] = { "None", "Sword", "Axe", "Spear", "Staff", "Bow", "Dagger" };
constexpr const char* shields[] = { "None", "Round", "Kite" };

struct feature_info {
    const char* name;
    std::span<const char* const> options;
};

// In the same order as `feature`.
const feature_info features[] = {
    { "Sex", sexes },
    { "Build", builds },
    { "Height", heights },
    { "Skin", skins },
    { "Face", faces },
    { "Eyes", eyes },
    { "Brows", brows },
    { "Nose", noses },
    { "Mouth", mouths },
    { "Hair", hairs },
    { "Hair colour", hair_colours },
    { "Beard", beards },
    { "Clothing", clothes },
    { "Cloth colour", cloth_colours },
    { "Armour", armours },
    { "Helmet", helmets },
    { "Weapon", weapons },
    { "Shield", shields },
};
static_assert(std::size(features) == feature_count);

// Muted, ink-wash colours.
const glm::vec4 skin_tones[] = {
    { 0.98f, 0.89f, 0.80f, 1 }, { 0.95f, 0.80f, 0.66f, 1 }, { 0.85f, 0.66f, 0.48f, 1 },
    { 0.76f, 0.62f, 0.45f, 1 }, { 0.55f, 0.38f, 0.25f, 1 }, { 0.38f, 0.26f, 0.18f, 1 },
};
const glm::vec4 hair_tones[] = {
    { 0.20f, 0.18f, 0.17f, 1 }, { 0.42f, 0.28f, 0.17f, 1 }, { 0.62f, 0.30f, 0.16f, 1 },
    { 0.88f, 0.76f, 0.45f, 1 }, { 0.62f, 0.62f, 0.62f, 1 }, { 0.93f, 0.93f, 0.90f, 1 },
};
const glm::vec4 cloth_tones[] = {
    { 0.68f, 0.30f, 0.26f, 1 }, { 0.32f, 0.42f, 0.63f, 1 }, { 0.36f, 0.53f, 0.33f, 1 },
    { 0.79f, 0.63f, 0.31f, 1 }, { 0.48f, 0.34f, 0.57f, 1 }, { 0.57f, 0.57f, 0.54f, 1 },
};
const glm::vec4 leather { 0.56f, 0.39f, 0.23f, 1 };
const glm::vec4 metal { 0.73f, 0.75f, 0.78f, 1 };
const glm::vec4 wood { 0.63f, 0.46f, 0.28f, 1 };
const glm::vec4 boots { 0.32f, 0.24f, 0.17f, 1 };
const glm::vec4 eye_white { 0.97f, 0.96f, 0.93f, 1 };
const glm::vec4 ink_colour { 0.12f, 0.11f, 0.10f, 0.95f };

glm::vec4 darker(glm::vec4 colour, float amount = 0.75f)
{
    return { colour.r * amount, colour.g * amount, colour.b * amount, colour.a };
}

std::vector<glm::vec2> mirrored(const std::vector<glm::vec2>& points, float axis)
{
    std::vector<glm::vec2> flipped;
    for (const auto& point : points)
        flipped.push_back({ 2.0f * axis - point.x, point.y });
    return flipped;
}

/// Draws one character. Geometry is laid out on a 128 x 128 canvas, feet at the bottom, and
/// scaled to the output size. Each part is filled and outlined, and its ink is committed before
/// the next part is filled, so later parts (armour, a shield) cover the lines beneath them.
class artist {
public:
    artist(const character_spec& spec, int size)
        : m_spec(spec)
        , m_scale(static_cast<float>(size) / 128.0f)
        , m_image(size, size, glm::u8vec4(0))
    {
        m_pen.thickness = 1.6f * m_scale;
        m_pen.amplitude = 0.5f * m_scale;
        m_pen.frequency = 0.1f / m_scale;
        m_pen.pressure = 0.3f;
        m_pen.seed(spec.seed);
        layout();
    }

    image draw()
    {
        drawHairBack();
        drawArms();
        drawLegs();
        drawClothing();
        drawArmour();
        drawHead();
        drawWeapon();
        drawShield();
        flush();
        return std::move(m_image);
    }

private:
    int pick(feature part) const { return m_spec[part]; }
    glm::vec2 at(glm::vec2 point) const { return point * m_scale; }
    std::vector<glm::vec2> at(const std::vector<glm::vec2>& points) const
    {
        std::vector<glm::vec2> scaled;
        for (const auto& point : points)
            scaled.push_back(at(point));
        return scaled;
    }

    void flush() { m_image.compositeInk(ink_colour); }
    void shape(const std::vector<glm::vec2>& points, glm::vec4 colour, float strength = 1.0f)
    {
        flush();
        m_image.fillPolygon(at(points), colour);
        m_pen.polyline(m_image, at(points), true, strength);
    }
    void oval(glm::vec2 centre, glm::vec2 radius, glm::vec4 colour, float strength = 1.0f)
    {
        shape(ellipsePoints(centre, radius), colour, strength);
    }
    void stroke(const std::vector<glm::vec2>& points, float strength = 1.0f) { m_pen.polyline(m_image, at(points), false, strength); }
    void line(glm::vec2 from, glm::vec2 to, float strength = 1.0f) { m_pen.line(m_image, at(from), at(to), strength); }
    void dot(glm::vec2 centre, float radius, float strength = 1.0f) { m_pen.dot(m_image, at(centre), radius * m_scale, strength); }

    void layout()
    {
        // Leave headroom above the tallest figure for a bun, spiky hair or a helm.
        const float height = std::array { 96.0f, 104.0f, 112.0f }[static_cast<size_t>(pick(feature::height))];
        m_feet = 124.0f;
        m_top = m_feet - height;
        m_u = height / 3.6f; // about 3.6 heads tall: big enough heads to read at sprite size
        m_female = pick(feature::sex) == 1;
        const float build = std::array { -0.08f, 0.0f, 0.14f }[static_cast<size_t>(pick(feature::build))] * m_u;
        m_build = build;
        m_shoulder_w = (m_female ? 0.62f : 0.75f) * m_u + build;
        m_waist_w = (m_female ? 0.40f : 0.50f) * m_u + build;
        m_hip_w = (m_female ? 0.62f : 0.55f) * m_u + build;
        m_head = { 64.0f, m_top + 0.5f * m_u };
        m_head_r = std::array { glm::vec2 { 0.38f, 0.48f }, glm::vec2 { 0.45f, 0.46f }, glm::vec2 { 0.42f, 0.47f } }[static_cast<size_t>(pick(feature::face))] * m_u;
        m_shoulder_y = m_top + 1.15f * m_u;
        m_waist_y = m_top + 2.0f * m_u;
        m_hip_y = m_top + 2.3f * m_u;
        m_crotch_y = m_top + 2.5f * m_u;
        m_knee_y = m_top + 3.0f * m_u;
        m_hand_y = m_top + 2.35f * m_u;
        m_hand_x = m_shoulder_w + 0.12f * m_u;
        m_skin = skin_tones[pick(feature::skin)];
        m_hair = hair_tones[pick(feature::hair_colour)];
        m_cloth = cloth_tones[pick(feature::cloth_colour)];
    }

    std::vector<glm::vec2> headOutline() const
    {
        if (pick(feature::face) != 2)
            return ellipsePoints(m_head, m_head_r);
        // Square: a rounded box with a broad jaw.
        const glm::vec2 c = m_head, r = m_head_r;
        return { { c.x - r.x, c.y - r.y * 0.6f }, { c.x - r.x * 0.6f, c.y - r.y }, { c.x + r.x * 0.6f, c.y - r.y },
            { c.x + r.x, c.y - r.y * 0.6f }, { c.x + r.x, c.y + r.y * 0.5f }, { c.x + r.x * 0.6f, c.y + r.y },
            { c.x - r.x * 0.6f, c.y + r.y }, { c.x - r.x, c.y + r.y * 0.5f } };
    }

    // Hair that hangs behind the head and shoulders.
    void drawHairBack()
    {
        const int style = pick(feature::hair);
        if (pick(feature::helmet) == 1 || pick(feature::helmet) == 3)
            return; // hidden under a hood or helm

        if (style == 2) { // long
            shape({ { m_head.x - m_head_r.x * 1.12f, m_head.y - m_head_r.y * 0.2f }, { m_head.x + m_head_r.x * 1.12f, m_head.y - m_head_r.y * 0.2f },
                      { m_head.x + m_head_r.x * 1.2f, m_shoulder_y + 0.35f * m_u }, { m_head.x - m_head_r.x * 1.2f, m_shoulder_y + 0.35f * m_u } },
                m_hair);
        } else if (style == 3) { // ponytail, hanging to one side
            const glm::vec2 root { m_head.x + m_head_r.x * 0.75f, m_head.y - m_head_r.y * 0.4f };
            shape({ root, { root.x + 0.32f * m_u, root.y + 0.35f * m_u }, { root.x + 0.25f * m_u, root.y + 1.1f * m_u },
                      { root.x + 0.05f * m_u, root.y + 0.9f * m_u } },
                m_hair);
        }
    }

    void drawArms()
    {
        const float arm = 0.2f * m_u + m_build * 0.5f;
        const std::vector<glm::vec2> left { { 64 - m_shoulder_w, m_shoulder_y }, { 64 - m_shoulder_w + arm, m_shoulder_y + 0.15f * m_u },
            { 64 - m_hand_x + arm * 0.9f, m_hand_y }, { 64 - m_hand_x, m_hand_y } };
        const auto sleeveColour = pick(feature::clothing) == 2 ? m_skin : m_cloth; // dresses are sleeveless
        for (const auto& side : { left, mirrored(left, 64) }) {
            shape(side, m_skin);
            // Sleeves: to the elbow on a tunic, to the wrist on a robe.
            const float reach = pick(feature::clothing) == 1 ? 0.95f : 0.5f;
            if (pick(feature::clothing) != 2) {
                const glm::vec2 cuffOuter = glm::mix(side[0], side[3], reach), cuffInner = glm::mix(side[1], side[2], reach);
                shape({ side[0], side[1], cuffInner, cuffOuter }, sleeveColour);
            }
        }
        for (float sign : { -1.0f, 1.0f })
            oval({ 64 + sign * (m_hand_x - 0.08f * m_u), m_hand_y + 0.06f * m_u }, glm::vec2(0.11f * m_u), m_skin);
    }

    void drawLegs()
    {
        const int clothing = pick(feature::clothing);
        if (clothing == 1)
            return; // a robe reaches the feet
        const glm::vec4 legColour = clothing == 0 ? darker(m_cloth, 0.7f) : m_skin; // trousers, or bare legs under a dress
        const std::vector<glm::vec2> left { { 64 - m_hip_w * 0.95f, m_hip_y }, { 64 - 0.03f * m_u, m_crotch_y },
            { 64 - 0.08f * m_u, m_feet - 0.15f * m_u }, { 64 - 0.34f * m_u - m_build * 0.3f, m_feet - 0.15f * m_u } };
        for (const auto& side : { left, mirrored(left, 64) })
            shape(side, legColour);
        for (float sign : { -1.0f, 1.0f })
            oval({ 64 + sign * (0.22f * m_u + m_build * 0.15f), m_feet - 0.12f * m_u }, { 0.2f * m_u, 0.11f * m_u }, boots);
    }

    void drawClothing()
    {
        const int clothing = pick(feature::clothing);
        const glm::vec2 ls { 64 - m_shoulder_w, m_shoulder_y }, rs { 64 + m_shoulder_w, m_shoulder_y };
        if (clothing == 0) { // tunic to mid-thigh, with a belt
            const float hem = m_crotch_y + 0.2f * m_u;
            shape({ ls, rs, { 64 + m_waist_w, m_waist_y }, { 64 + m_hip_w * 1.05f, hem }, { 64 - m_hip_w * 1.05f, hem }, { 64 - m_waist_w, m_waist_y } }, m_cloth);
            shape({ { 64 - m_waist_w, m_waist_y - 0.06f * m_u }, { 64 + m_waist_w, m_waist_y - 0.06f * m_u },
                      { 64 + m_waist_w * 1.02f, m_waist_y + 0.08f * m_u }, { 64 - m_waist_w * 1.02f, m_waist_y + 0.08f * m_u } },
                leather);
        } else if (clothing == 1) { // robe to the feet, with a rope belt
            shape({ ls, rs, { 64 + m_waist_w, m_waist_y }, { 64 + m_hip_w * 1.25f, m_feet - 0.05f * m_u },
                      { 64 - m_hip_w * 1.25f, m_feet - 0.05f * m_u }, { 64 - m_waist_w, m_waist_y } },
                m_cloth);
            line({ 64 - m_waist_w, m_waist_y }, { 64 + m_waist_w, m_waist_y }, 0.8f);
            line({ 64 + m_waist_w * 0.3f, m_waist_y }, { 64 + m_waist_w * 0.45f, m_waist_y + 0.5f * m_u }, 0.7f);
        } else { // dress: fitted bodice, skirt flaring to the knee
            const float hem = m_knee_y + 0.1f * m_u;
            shape({ { ls.x + 0.15f * m_u, ls.y }, { rs.x - 0.15f * m_u, rs.y }, { 64 + m_waist_w, m_waist_y },
                      { 64 + m_hip_w * 1.45f, hem }, { 64 - m_hip_w * 1.45f, hem }, { 64 - m_waist_w, m_waist_y } },
                m_cloth);
            stroke({ { 64 - m_waist_w, m_waist_y }, { 64 + m_waist_w, m_waist_y } }, 0.6f);
        }
        // Neckline.
        stroke({ { 64 - 0.18f * m_u, m_shoulder_y }, { 64, m_shoulder_y + 0.18f * m_u }, { 64 + 0.18f * m_u, m_shoulder_y } }, 0.7f);
    }

    void drawArmour()
    {
        const int armour = pick(feature::armour);
        if (armour == 0)
            return;
        const float inset = 0.08f * m_u;
        const std::vector<glm::vec2> chest { { 64 - m_shoulder_w + inset, m_shoulder_y + inset }, { 64 + m_shoulder_w - inset, m_shoulder_y + inset },
            { 64 + m_waist_w + inset, m_waist_y }, { 64 + m_hip_w, m_hip_y }, { 64 - m_hip_w, m_hip_y }, { 64 - m_waist_w - inset, m_waist_y } };
        if (armour == 1) { // leather jerkin with stitching
            shape(chest, leather);
            for (float x : { -0.25f, 0.25f })
                stroke({ { 64 + x * m_u, m_shoulder_y + 0.2f * m_u }, { 64 + x * m_u, m_hip_y - 0.1f * m_u } }, 0.4f);
        } else if (armour == 2) { // chain shirt: rings as a field of small marks
            shape(chest, metal);
            for (float y = m_shoulder_y + 0.25f * m_u; y < m_hip_y - 0.05f * m_u; y += 0.16f * m_u) {
                for (float x = -m_waist_w * 0.8f; x <= m_waist_w * 0.8f; x += 0.16f * m_u)
                    dot({ 64 + x, y }, 0.45f, 0.5f);
            }
        } else { // plate: cuirass with a ridge, and pauldrons
            shape(chest, metal);
            line({ 64, m_shoulder_y + 0.2f * m_u }, { 64, m_hip_y - 0.05f * m_u }, 0.6f);
            stroke({ { 64 - m_waist_w, m_waist_y }, { 64, m_waist_y + 0.12f * m_u }, { 64 + m_waist_w, m_waist_y } }, 0.6f);
            for (float sign : { -1.0f, 1.0f })
                oval({ 64 + sign * m_shoulder_w * 0.95f, m_shoulder_y + 0.05f * m_u }, { 0.24f * m_u, 0.16f * m_u }, metal);
        }
    }

    void drawHead()
    {
        // Neck, ears, then the face.
        shape({ { 64 - 0.13f * m_u, m_head.y + m_head_r.y * 0.6f }, { 64 + 0.13f * m_u, m_head.y + m_head_r.y * 0.6f },
                  { 64 + 0.15f * m_u, m_shoulder_y + 0.05f * m_u }, { 64 - 0.15f * m_u, m_shoulder_y + 0.05f * m_u } },
            m_skin);
        if (pick(feature::helmet) == 1)
            oval(m_head + glm::vec2(0, -0.02f * m_u), m_head_r * 1.28f, m_cloth); // hood, behind the face
        for (float sign : { -1.0f, 1.0f })
            oval({ m_head.x + sign * m_head_r.x * 0.98f, m_head.y + 0.03f * m_u }, { 0.08f * m_u, 0.12f * m_u }, m_skin, 0.8f);
        shape(headOutline(), m_skin);
        drawFace();
        drawBeard();
        drawHairFront();
        drawHelmet();
    }

    void drawFace()
    {
        const float eyeY = m_head.y + 0.02f * m_u, eyeX = 0.17f * m_u;
        for (float sign : { -1.0f, 1.0f }) {
            const glm::vec2 eye { m_head.x + sign * eyeX, eyeY };
            switch (pick(feature::eyes)) {
            case 0:
                dot(eye, 1.1f);
                break;
            case 1: // almond, with whites so it reads on any skin
                shape({ eye + glm::vec2(-0.08f * m_u, 0), eye + glm::vec2(0, -0.04f * m_u), eye + glm::vec2(0.08f * m_u, 0), eye + glm::vec2(0, 0.03f * m_u) }, eye_white, 0.7f);
                dot(eye, 0.8f);
                break;
            default:
                oval(eye, { 0.07f * m_u, 0.06f * m_u }, eye_white, 0.7f);
                dot(eye, 0.9f);
                break;
            }
            const float browY = eyeY - 0.11f * m_u;
            switch (pick(feature::brows)) {
            case 0:
                line({ eye.x - 0.07f * m_u, browY }, { eye.x + 0.07f * m_u, browY }, 0.55f);
                break;
            case 1:
                line({ eye.x - 0.08f * m_u, browY + 0.01f * m_u }, { eye.x + 0.08f * m_u, browY - 0.01f * m_u }, 1.0f);
                line({ eye.x - 0.08f * m_u, browY - 0.01f * m_u }, { eye.x + 0.08f * m_u, browY - 0.02f * m_u }, 1.0f);
                break;
            default:
                stroke({ { eye.x - 0.08f * m_u, browY + 0.02f * m_u }, { eye.x, browY - 0.03f * m_u }, { eye.x + 0.08f * m_u, browY + 0.02f * m_u } }, 0.6f);
                break;
            }
        }
        const glm::vec2 nose { m_head.x, m_head.y + 0.14f * m_u };
        switch (pick(feature::nose)) {
        case 0:
            stroke({ nose + glm::vec2(-0.03f * m_u, 0), nose + glm::vec2(0, 0.025f * m_u), nose + glm::vec2(0.03f * m_u, 0) }, 0.6f);
            break;
        case 1:
            stroke({ nose + glm::vec2(0, -0.12f * m_u), nose + glm::vec2(0.02f * m_u, 0.02f * m_u), nose + glm::vec2(-0.03f * m_u, 0.03f * m_u) }, 0.6f);
            break;
        default:
            stroke({ nose + glm::vec2(-0.07f * m_u, -0.01f * m_u), nose + glm::vec2(-0.04f * m_u, 0.03f * m_u), nose + glm::vec2(0.04f * m_u, 0.03f * m_u), nose + glm::vec2(0.07f * m_u, -0.01f * m_u) }, 0.6f);
            break;
        }
        const glm::vec2 mouth { m_head.x, m_head.y + 0.29f * m_u };
        const float width = 0.11f * m_u;
        const float curve = std::array { 0.04f, 0.0f, -0.04f }[static_cast<size_t>(pick(feature::mouth))] * m_u;
        stroke({ mouth + glm::vec2(-width, -curve * 0.5f), mouth + glm::vec2(0, curve * 0.5f), mouth + glm::vec2(width, -curve * 0.5f) }, 0.7f);
    }

    void drawBeard()
    {
        const glm::vec2 c = m_head, r = m_head_r;
        switch (pick(feature::beard)) {
        case 1: // stubble
            for (int speck = 0; speck < 14; ++speck) {
                const float angle = std::numbers::pi_v<float> * (0.15f + 0.7f * m_pen.unit());
                const float depth = 0.75f + 0.2f * m_pen.unit();
                dot(c + glm::vec2(std::cos(angle) * r.x * depth, std::sin(angle) * r.y * depth), 0.4f, 0.6f);
            }
            break;
        case 2: // short, following the jaw
            shape({ { c.x - r.x * 0.95f, c.y + 0.05f * m_u }, { c.x - r.x * 0.45f, c.y + 0.24f * m_u }, { c.x + r.x * 0.45f, c.y + 0.24f * m_u },
                      { c.x + r.x * 0.95f, c.y + 0.05f * m_u }, { c.x + r.x * 0.6f, c.y + r.y * 1.08f }, { c.x - r.x * 0.6f, c.y + r.y * 1.08f } },
                m_hair);
            break;
        case 3: // long, over the chest
            shape({ { c.x - r.x * 0.95f, c.y + 0.05f * m_u }, { c.x - r.x * 0.45f, c.y + 0.24f * m_u }, { c.x + r.x * 0.45f, c.y + 0.24f * m_u },
                      { c.x + r.x * 0.95f, c.y + 0.05f * m_u }, { c.x + r.x * 0.5f, c.y + r.y * 1.9f }, { c.x, c.y + r.y * 2.15f },
                      { c.x - r.x * 0.5f, c.y + r.y * 1.9f } },
                m_hair);
            break;
        case 4: // goatee
            shape({ { c.x - 0.1f * m_u, c.y + 0.36f * m_u }, { c.x + 0.1f * m_u, c.y + 0.36f * m_u }, { c.x + 0.05f * m_u, c.y + r.y * 1.12f },
                      { c.x - 0.05f * m_u, c.y + r.y * 1.12f } },
                m_hair);
            break;
        default:
            break;
        }
        if (pick(feature::beard) >= 2) // the mouth shows through the beard
            stroke({ { c.x - 0.09f * m_u, c.y + 0.29f * m_u }, { c.x + 0.09f * m_u, c.y + 0.29f * m_u } }, 0.7f);
    }

    void drawHairFront()
    {
        const int style = pick(feature::hair);
        if (style == 0 || pick(feature::helmet) >= 2)
            return; // bald, or covered by a cap or helm
        const glm::vec2 c = m_head, r = m_head_r;
        if (style == 4) { // spiky
            std::vector<glm::vec2> spikes { { c.x - r.x * 1.02f, c.y - r.y * 0.15f } };
            for (int spike = 0; spike <= 6; ++spike) {
                const float angle = std::numbers::pi_v<float> * (1.05f + 0.9f * static_cast<float>(spike) / 6.0f);
                const float length = spike % 2 ? 1.0f : 1.35f;
                spikes.push_back(c + glm::vec2(std::cos(angle) * r.x * length, std::sin(angle) * r.y * length));
            }
            spikes.push_back({ c.x + r.x * 1.02f, c.y - r.y * 0.15f });
            shape(spikes, m_hair);
            return;
        }
        // A cap of hair over the top of the head with a fringe line.
        std::vector<glm::vec2> cap;
        for (int step = 0; step <= 12; ++step) {
            const float angle = std::numbers::pi_v<float> * (1.0f + static_cast<float>(step) / 12.0f);
            cap.push_back(c + glm::vec2(std::cos(angle) * r.x * 1.06f, std::sin(angle) * r.y * 1.08f));
        }
        cap.push_back({ c.x + r.x * 0.7f, c.y - r.y * 0.45f });
        cap.push_back({ c.x, c.y - r.y * 0.6f });
        cap.push_back({ c.x - r.x * 0.7f, c.y - r.y * 0.45f });
        shape(cap, m_hair);
        if (style == 5) // bun
            oval({ c.x, c.y - r.y * 1.15f }, glm::vec2(0.2f * m_u), m_hair);
    }

    void drawHelmet()
    {
        const glm::vec2 c = m_head, r = m_head_r;
        std::vector<glm::vec2> dome;
        for (int step = 0; step <= 12; ++step) {
            const float angle = std::numbers::pi_v<float> * (1.0f + static_cast<float>(step) / 12.0f);
            dome.push_back(c + glm::vec2(std::cos(angle) * r.x * 1.12f, std::sin(angle) * r.y * 1.12f));
        }
        switch (pick(feature::helmet)) {
        case 1: // hood: a band framing the face
            stroke({ { c.x - r.x * 1.05f, c.y + r.y * 0.6f }, { c.x - r.x * 1.1f, c.y - r.y * 0.6f }, { c.x, c.y - r.y * 1.15f },
                       { c.x + r.x * 1.1f, c.y - r.y * 0.6f }, { c.x + r.x * 1.05f, c.y + r.y * 0.6f } },
                0.7f);
            break;
        case 2: // leather cap
            dome.push_back({ c.x + r.x * 1.12f, c.y - r.y * 0.25f });
            dome.push_back({ c.x - r.x * 1.12f, c.y - r.y * 0.25f });
            shape(dome, leather);
            break;
        case 3: // metal helm with a nasal guard
            dome.push_back({ c.x + r.x * 1.12f, c.y - r.y * 0.1f });
            dome.push_back({ c.x - r.x * 1.12f, c.y - r.y * 0.1f });
            shape(dome, metal);
            shape({ { c.x - 0.04f * m_u, c.y - r.y * 0.12f }, { c.x + 0.04f * m_u, c.y - r.y * 0.12f },
                      { c.x + 0.03f * m_u, c.y + 0.12f * m_u }, { c.x - 0.03f * m_u, c.y + 0.12f * m_u } },
                metal, 0.8f);
            break;
        default:
            break;
        }
    }

    // The weapon is held in the character's right hand, on the viewer's left.
    void drawWeapon()
    {
        const glm::vec2 hand { 64 - (m_hand_x - 0.08f * m_u), m_hand_y + 0.06f * m_u };
        const float u = m_u;
        switch (pick(feature::weapon)) {
        case 1: // sword, point up
            shape({ { hand.x - 0.05f * u, hand.y - 0.15f * u }, { hand.x + 0.05f * u, hand.y - 0.15f * u },
                      { hand.x + 0.05f * u, hand.y - 1.35f * u }, { hand.x, hand.y - 1.5f * u }, { hand.x - 0.05f * u, hand.y - 1.35f * u } },
                metal);
            shape({ { hand.x - 0.2f * u, hand.y - 0.2f * u }, { hand.x + 0.2f * u, hand.y - 0.2f * u },
                      { hand.x + 0.2f * u, hand.y - 0.12f * u }, { hand.x - 0.2f * u, hand.y - 0.12f * u } },
                wood);
            break;
        case 2: // axe
            shape({ { hand.x - 0.03f * u, hand.y + 0.2f * u }, { hand.x + 0.03f * u, hand.y + 0.2f * u },
                      { hand.x + 0.03f * u, hand.y - 1.05f * u }, { hand.x - 0.03f * u, hand.y - 1.05f * u } },
                wood);
            shape({ { hand.x - 0.03f * u, hand.y - 0.95f * u }, { hand.x - 0.4f * u, hand.y - 1.15f * u },
                      { hand.x - 0.45f * u, hand.y - 0.7f * u }, { hand.x - 0.03f * u, hand.y - 0.8f * u } },
                metal);
            break;
        case 3: // spear, from the feet to above the head
        case 4: { // staff with a knob
            const float top = std::max(4.0f, m_top + 0.1f * u);
            shape({ { hand.x - 0.03f * u, m_feet - 0.05f * u }, { hand.x + 0.03f * u, m_feet - 0.05f * u },
                      { hand.x + 0.03f * u, top + 0.3f * u }, { hand.x - 0.03f * u, top + 0.3f * u } },
                wood);
            if (pick(feature::weapon) == 3)
                shape({ { hand.x - 0.08f * u, top + 0.32f * u }, { hand.x + 0.08f * u, top + 0.32f * u }, { hand.x, top } }, metal);
            else
                oval({ hand.x, top + 0.2f * u }, glm::vec2(0.12f * u), wood);
            break;
        }
        case 5: { // bow, held upright, bulging outwards
            std::vector<glm::vec2> arc;
            for (int step = 0; step <= 10; ++step) {
                const float t = static_cast<float>(step) / 10.0f;
                arc.push_back({ hand.x - 0.35f * u * std::sin(std::numbers::pi_v<float> * t), hand.y - 0.9f * u + 1.8f * u * t });
            }
            stroke(arc, 1.2f);
            line(arc.front(), arc.back(), 0.45f);
            break;
        }
        case 6: // dagger
            shape({ { hand.x - 0.04f * u, hand.y - 0.12f * u }, { hand.x + 0.04f * u, hand.y - 0.12f * u },
                      { hand.x, hand.y - 0.6f * u } },
                metal);
            line({ hand.x - 0.12f * u, hand.y - 0.12f * u }, { hand.x + 0.12f * u, hand.y - 0.12f * u }, 0.9f);
            break;
        default:
            break;
        }
    }

    // The shield is on the character's left arm, on the viewer's right.
    void drawShield()
    {
        const glm::vec2 hand { 64 + (m_hand_x - 0.08f * m_u), m_hand_y - 0.2f * m_u };
        switch (pick(feature::shield)) {
        case 1: // round, wooden with a boss
            oval(hand, glm::vec2(0.42f * m_u), wood);
            oval(hand, glm::vec2(0.1f * m_u), metal);
            break;
        case 2: // kite, painted in the cloth colour with a metal rim
            shape({ { hand.x - 0.38f * m_u, hand.y - 0.45f * m_u }, { hand.x + 0.38f * m_u, hand.y - 0.45f * m_u },
                      { hand.x + 0.32f * m_u, hand.y + 0.25f * m_u }, { hand.x, hand.y + 0.85f * m_u }, { hand.x - 0.32f * m_u, hand.y + 0.25f * m_u } },
                m_cloth);
            line({ hand.x, hand.y - 0.45f * m_u }, { hand.x, hand.y + 0.85f * m_u }, 0.6f);
            break;
        default:
            break;
        }
    }

    const character_spec& m_spec;
    float m_scale;
    image m_image;
    pen m_pen;

    float m_feet { 0 }, m_top { 0 }, m_u { 0 }, m_build { 0 };
    bool m_female { false };
    float m_shoulder_w { 0 }, m_waist_w { 0 }, m_hip_w { 0 };
    float m_shoulder_y { 0 }, m_waist_y { 0 }, m_hip_y { 0 }, m_crotch_y { 0 }, m_knee_y { 0 };
    float m_hand_x { 0 }, m_hand_y { 0 };
    glm::vec2 m_head { 0 }, m_head_r { 0 };
    glm::vec4 m_skin { 1 }, m_hair { 1 }, m_cloth { 1 };
};

}

const char* featureName(feature part)
{
    return features[static_cast<size_t>(part)].name;
}

std::span<const char* const> featureOptions(feature part)
{
    return features[static_cast<size_t>(part)].options;
}

character_spec& character_spec::set(feature part, int option)
{
    const int count = static_cast<int>(featureOptions(part).size());
    choice[static_cast<size_t>(part)] = static_cast<uint8_t>(((option % count) + count) % count);
    return *this;
}

character_spec character_spec::random(uint32_t seed)
{
    std::mt19937 rng(seed);
    character_spec spec;
    spec.seed = seed;
    for (size_t part = 0; part < feature_count; ++part)
        spec.set(static_cast<feature>(part), static_cast<int>(rng() % featureOptions(static_cast<feature>(part)).size()));
    if (spec[feature::sex] == 1)
        spec.set(feature::beard, 0);
    // Spears, staves and bows need both hands.
    if (spec[feature::weapon] == 3 || spec[feature::weapon] == 4 || spec[feature::weapon] == 5)
        spec.set(feature::shield, 0);
    return spec;
}

image drawCharacter(const character_spec& spec, int size)
{
    return artist(spec, size).draw();
}
