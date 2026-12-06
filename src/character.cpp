#include "character.h"

#include <algorithm>
#include <random>
#include <utility>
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
constexpr const char* hairs[] = { "Bald", "Short", "Long", "Ponytail", "Spiky", "Bun", "Curls", "Side braid" };
constexpr const char* hair_colours[] = { "Black", "Brown", "Auburn", "Blond", "Grey", "White" };
constexpr const char* beards[] = { "None", "Stubble", "Short", "Long", "Goatee" };
constexpr const char* clothes[] = { "Tunic", "Robe", "Dress", "Split coat", "Loincloth" };
// Random humans only wear the first four; a loincloth is for monsters.
constexpr int human_clothing = 4;
constexpr const char* cloth_colours[] = { "Red", "Blue", "Green", "Ochre", "Purple", "Grey", "Teal" };
constexpr const char* armours[] = { "None", "Leather", "Chain", "Plate" };
constexpr const char* helmets[] = { "None", "Hood", "Cap", "Helm", "Brimmed hat" };
constexpr const char* weapons[] = { "None", "Sword", "Axe", "Spear", "Staff", "Bow", "Dagger" };
constexpr const char* shields[] = { "None", "Round", "Kite" };
constexpr const char* stances[] = { "At ease", "Braced", "Mid-step" };
constexpr const char* accessories[] = { "None", "Scarf", "Satchel" };
constexpr const char* species_names[] = { "Human", "Goblin", "Orc", "Troll", "Skeleton", "Zombie", "Lizardfolk", "Kobold", "Minotaur", "Demon" };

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
    { "Stance", stances },
    { "Accessory", accessories },
    { "Species", species_names },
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
    { 0.79f, 0.63f, 0.31f, 1 }, { 0.48f, 0.34f, 0.57f, 1 }, { 0.57f, 0.57f, 0.54f, 1 }, { 0.24f, 0.53f, 0.54f, 1 },
};
const glm::vec4 leather { 0.56f, 0.39f, 0.23f, 1 };
const glm::vec4 metal { 0.73f, 0.75f, 0.78f, 1 };
const glm::vec4 wood { 0.63f, 0.46f, 0.28f, 1 };
const glm::vec4 boots { 0.32f, 0.24f, 0.17f, 1 };
const glm::vec4 eye_white { 0.97f, 0.96f, 0.93f, 1 };
const glm::vec4 ink_colour { 0.12f, 0.11f, 0.10f, 0.95f };

const glm::vec4 brass { 0.86f, 0.66f, 0.34f, 1 };
const glm::vec4 linen { 0.92f, 0.85f, 0.70f, 1 };

glm::vec4 shade(glm::vec4 colour)
{
    return glm::mix(colour, glm::vec4(0.15f, 0.13f, 0.18f, 1), 0.30f);
}

const glm::vec4 bone { 0.91f, 0.87f, 0.76f, 1 };
const glm::vec4 socket { 0.20f, 0.16f, 0.15f, 1 };

enum class ears : uint8_t { round, pointed, long_pointed, bull, none };
enum class horns : uint8_t { none, bull, demon, small };

// What makes each species look like itself. The skin feature picks one of its six tones.
struct species_look {
    std::array<glm::vec4, 6> skins;
    float height { 1 }; // times the height option
    float head { 1 }; // head size
    float bulk { 0 }; // added to shoulders, waist and hips
    ears ear { ears::round };
    horns horn { horns::none };
    bool tusks { false }, snout { false }, crest { false }, tail { false }, wings { false }, skull { false }, stitches { false };
};

const species_look looks[] = {
    { { skin_tones[0], skin_tones[1], skin_tones[2], skin_tones[3], skin_tones[4], skin_tones[5] } },
    // Goblin: small, big-headed, long ears.
    { { glm::vec4 { 0.62f, 0.74f, 0.42f, 1 }, { 0.55f, 0.68f, 0.36f, 1 }, { 0.48f, 0.62f, 0.33f, 1 }, { 0.60f, 0.66f, 0.38f, 1 }, { 0.42f, 0.52f, 0.30f, 1 }, { 0.33f, 0.42f, 0.25f, 1 } },
        0.8f, 1.18f, -1, ears::long_pointed },
    // Orc: broad, tusked.
    { { glm::vec4 { 0.56f, 0.64f, 0.48f, 1 }, { 0.50f, 0.58f, 0.44f, 1 }, { 0.45f, 0.54f, 0.40f, 1 }, { 0.52f, 0.56f, 0.46f, 1 }, { 0.38f, 0.46f, 0.34f, 1 }, { 0.30f, 0.36f, 0.28f, 1 } },
        1, 1, 3, ears::pointed, horns::none, true },
    // Troll: tall, hulking, tusked.
    { { glm::vec4 { 0.55f, 0.62f, 0.66f, 1 }, { 0.48f, 0.57f, 0.60f, 1 }, { 0.50f, 0.58f, 0.48f, 1 }, { 0.42f, 0.50f, 0.52f, 1 }, { 0.36f, 0.44f, 0.40f, 1 }, { 0.30f, 0.36f, 0.38f, 1 } },
        1.08f, 0.95f, 5, ears::pointed, horns::none, true },
    // Skeleton: bone, a skull face.
    { { bone, glm::vec4 { 0.86f, 0.83f, 0.74f, 1 }, { 0.82f, 0.78f, 0.66f, 1 }, { 0.78f, 0.76f, 0.70f, 1 }, { 0.72f, 0.70f, 0.64f, 1 }, { 0.66f, 0.64f, 0.60f, 1 } },
        1, 1, -2, ears::none, horns::none, false, false, false, false, false, true },
    // Zombie: pallid and stitched.
    { { glm::vec4 { 0.72f, 0.76f, 0.66f, 1 }, { 0.66f, 0.72f, 0.62f, 1 }, { 0.64f, 0.66f, 0.60f, 1 }, { 0.58f, 0.64f, 0.56f, 1 }, { 0.52f, 0.58f, 0.52f, 1 }, { 0.44f, 0.48f, 0.44f, 1 } },
        1, 1, -1, ears::round, horns::none, false, false, false, false, false, false, true },
    // Lizardfolk: scaled snout, crest and tail.
    { { glm::vec4 { 0.46f, 0.64f, 0.42f, 1 }, { 0.40f, 0.58f, 0.48f, 1 }, { 0.34f, 0.56f, 0.52f, 1 }, { 0.52f, 0.62f, 0.34f, 1 }, { 0.32f, 0.46f, 0.36f, 1 }, { 0.26f, 0.38f, 0.34f, 1 } },
        1, 1, 0, ears::none, horns::none, false, true, true, true },
    // Kobold: small, snouted, little horns and a tail.
    { { glm::vec4 { 0.78f, 0.46f, 0.30f, 1 }, { 0.72f, 0.40f, 0.26f, 1 }, { 0.66f, 0.50f, 0.30f, 1 }, { 0.62f, 0.36f, 0.26f, 1 }, { 0.54f, 0.32f, 0.24f, 1 }, { 0.44f, 0.28f, 0.22f, 1 } },
        0.78f, 1.15f, -1, ears::none, horns::small, false, true, false, true },
    // Minotaur: bulky and bull-headed (the horns cap its height to stay in the frame).
    { { glm::vec4 { 0.56f, 0.40f, 0.28f, 1 }, { 0.48f, 0.34f, 0.24f, 1 }, { 0.40f, 0.30f, 0.22f, 1 }, { 0.62f, 0.50f, 0.36f, 1 }, { 0.30f, 0.24f, 0.20f, 1 }, { 0.22f, 0.20f, 0.18f, 1 } },
        1.08f, 1.05f, 5, ears::bull, horns::bull, false, true },
    // Demon: horns, wings and a spaded tail.
    { { glm::vec4 { 0.74f, 0.32f, 0.28f, 1 }, { 0.66f, 0.26f, 0.26f, 1 }, { 0.56f, 0.24f, 0.36f, 1 }, { 0.48f, 0.26f, 0.44f, 1 }, { 0.42f, 0.20f, 0.22f, 1 }, { 0.30f, 0.16f, 0.20f, 1 } },
        1, 1, 1, ears::pointed, horns::demon, false, false, false, true, true },
};
static_assert(std::size(looks) == std::size(species_names));

// Local drawing coordinates let a boot, hat or prop follow its anchor, including when mirrored.
struct drawing {
    image& pixels;
    pen& nib;
    glm::vec2 origin;
    glm::vec2 scale;

    glm::vec2 at(glm::vec2 point) const { return origin + point * scale; }
    drawing placed(glm::vec2 point, glm::vec2 stretch = { 1, 1 }) const { return { pixels, nib, at(point), scale * stretch }; }

    std::vector<glm::vec2> path(std::vector<glm::vec2> points) const
    {
        for (auto& point : points)
            point = at(point);
        return points;
    }

    void shape(const std::vector<glm::vec2>& points, glm::vec4 colour, float outline = 1) const
    {
        pixels.compositeInk(ink_colour);
        const auto contour = path(points);
        pixels.fillPolygon(contour, colour);
        if (outline > 0)
            nib.polyline(pixels, contour, true, outline);
    }

    void oval(glm::vec2 centre, glm::vec2 radius, glm::vec4 colour, float outline = 1) const
    {
        shape(ellipsePoints(centre, radius), colour, outline);
    }

    void stroke(const std::vector<glm::vec2>& points, float strength = 1) const { nib.polyline(pixels, path(points), false, strength); }
    void dot(glm::vec2 point, float radius, float strength = 1) const { nib.dot(pixels, at(point), radius * scale.y, strength); }
};

// Coordinates are in hundredths of the figure's height, with the crown at y=0 and soles at y=100.
struct pose {
    glm::vec2 nearWrist; // Offset from the shoulder on the weapon side (viewer's left).
    glm::vec2 farWrist;
    glm::vec2 nearFoot;
    glm::vec2 farFoot;
    float headShift;
};

constexpr pose poses[] = {
    { { -4, 26 }, { 2, 30 }, { -8, 100 }, { 8, 99 }, -0.5f },
    { { -10, 18 }, { 7, 22 }, { -15, 100 }, { 12, 100 }, -1.5f },
    { { -8, 15 }, { 1, 32 }, { -6, 92 }, { 12, 100 }, 2 },
};
static_assert(std::size(poses) == std::size(stances));

class artist {
public:
    explicit artist(const character_spec& spec)
        : m_spec(spec)
        , m_pose(poses[pick(feature::stance)])
        , m_look(looks[pick(feature::species)])
        , m_skin(m_look.skins[pick(feature::skin)])
        , m_hair(hair_tones[pick(feature::hair_colour)])
        , m_cloth(cloth_tones[pick(feature::cloth_colour)])
    {
        const float build = std::array { -2.5f, 0.0f, 3.5f }[pick(feature::build)] + m_look.bulk;
        m_shoulder = (pick(feature::sex) ? 14.0f : 16.0f) + build;
        m_waist = (pick(feature::sex) ? 9.0f : 11.0f) + build;
        m_hip = (pick(feature::sex) ? 14.0f : 12.0f) + build;
    }

    image draw(int size) const
    {
        const float scale = size / 128.0f;
        // Horns rise well above the crown, so horned figures stop shorter to stay in the frame.
        const float tallest = m_look.horn == horns::none ? 108.0f : 100.0f;
        const float height = std::min(tallest, std::array { 91.0f, 100.0f, 108.0f }[pick(feature::height)] * m_look.height);
        image pixels(size, size, glm::u8vec4(0));
        pen nib;
        nib.seed(m_spec.seed);
        nib.thickness = 1.55f * scale;
        nib.amplitude = 0.75f * scale;
        nib.frequency = 0.10f / scale;
        nib.pressure = 0.35f;
        const drawing body { pixels, nib, glm::vec2(64, 121 - height) * scale, glm::vec2(height * scale / 100) };
        const float faceWidth = std::array { 0.94f, 1.08f, 1.02f }[pick(feature::face)];
        const drawing head = body.placed({ m_pose.headShift, 0 }, glm::vec2(faceWidth, 1) * m_look.head);
        if (m_look.wings)
            drawWings(body);
        if (m_look.tail)
            drawTail(body);
        drawHairBack(head);
        drawLeg(body, 1, m_pose.farFoot);
        drawLeg(body, -1, m_pose.nearFoot);
        const glm::vec2 nearHand = glm::vec2(-m_shoulder, 33) + m_pose.nearWrist;
        const glm::vec2 farHand = glm::vec2(m_shoulder, 33) + m_pose.farWrist;
        drawArm(body, -1, nearHand);
        drawArm(body, 1, farHand);
        head.shape({ { -4, 24 }, { 4, 24 }, { 4, 34 }, { 0, 36 }, { -4, 34 } }, shade(m_skin), 0.75f);
        drawClothing(body);
        drawArmour(body);
        drawAccessory(body);
        drawHead(head);
        drawWeapon(body.placed(nearHand), nearHand.y);
        if (pick(feature::weapon))
            body.oval(nearHand + glm::vec2(0, 0.5f), { 2.5f, 2.2f }, m_skin, 0.8f);
        else
            drawEmptyHand(body.placed(nearHand, { -1, 1 }));
        if (pick(feature::shield))
            drawShield(body.placed(farHand + glm::vec2(0, -3)));
        else
            drawEmptyHand(body.placed(farHand));
        pixels.compositeInk(ink_colour);
        return pixels;
    }

private:
    int pick(feature part) const { return m_spec[part]; }

    void drawEmptyHand(const drawing& hand) const
    {
        hand.shape({ { -1.6f, -1 }, { 1.8f, -1 }, { 2.8f, 2 }, { 2, 5.5f }, { 0, 6 },
                       { -1.6f, 4.5f }, { -2.7f, 2.5f }, { -2.4f, 1 } }, m_skin, 0.8f);
    }

    void drawLeg(const drawing& body, float side, glm::vec2 foot) const
    {
        const auto leg = body.placed({ 0, 0 }, { side, 1 });
        const float ankle = foot.x * side;
        const float knee = (ankle + m_hip) * 0.5f;
        const int clothing = pick(feature::clothing);
        const auto trousers = clothing == 2 || clothing == 4 ? m_skin : shade(m_cloth); // bare under a dress or loincloth
        leg.shape({ { 1, 61 }, { m_hip, 60 }, { knee + 2, 77 }, { ankle + 2.5f, foot.y - 8 },
                      { ankle - 3, foot.y - 8 }, { knee - 5, 80 } }, side > 0 ? shade(trousers) : trousers);
        const auto boot = leg.placed({ ankle, foot.y });
        const float toe = pick(feature::stance) == 2 && side < 0 ? 2.5f : 0;
        boot.shape({ { -3.5f, -12 }, { 3.7f, -13 }, { 3, -5 }, { 7, -3 + toe }, { 7.5f, -1 + toe }, { 5.5f, toe }, { -4, 0 } }, boots);
        boot.stroke({ { -2.8f, -9 }, { 2.6f, -10 } }, 0.6f);
    }

    void drawArm(const drawing& body, float side, glm::vec2 hand) const
    {
        const auto arm = body.placed({ side * m_shoulder, 33 }, { side, 1 });
        const glm::vec2 wrist { hand.x * side - m_shoulder, hand.y - 33 };
        const glm::vec2 elbow { std::max(5.0f, wrist.x + 1.5f), wrist.y * 0.54f };
        arm.shape({ { -3, 2 }, { 1, 0 }, elbow + glm::vec2(2, 0), wrist + glm::vec2(2, 0),
                      wrist + glm::vec2(1, 3), wrist + glm::vec2(-2, 2), elbow - glm::vec2(2.5f, 0), { -4, 7 } }, m_skin);
        const int clothing = pick(feature::clothing);
        if (clothing == 2 || clothing == 4)
            return; // sleeveless
        const glm::vec2 cuff = clothing == 0 ? elbow : glm::mix(elbow, wrist, 0.76f);
        arm.shape({ { -4, 1 }, { 0, -0.5f }, { 3, 2 }, elbow + glm::vec2(2.5f, -1), cuff + glm::vec2(2.8f, 0),
                      cuff + glm::vec2(-2.8f, 1.5f), { -4, 8 } }, side > 0 ? shade(m_cloth) : m_cloth);
        arm.stroke({ cuff + glm::vec2(-2, -1), cuff + glm::vec2(2, -2) }, 0.5f);
    }

    void drawClothing(const drawing& d) const
    {
        const int style = pick(feature::clothing);
        if (style == 4) {
            drawLoincloth(d);
            return;
        }
        const float hem = std::array { 71.0f, 95.0f, 81.0f, 86.0f }[style];
        const float width = m_hip + std::array { 2.0f, 5.0f, 7.0f, 4.0f }[style];
        const float shoulder = m_shoulder - (style == 2 ? 3 : 0);
        std::vector<glm::vec2> bodice { { -5, 30 }, { 4, 30 }, { shoulder, 33 }, { shoulder - 2, 39 },
            { m_waist, 53 }, { width, hem - 2 }, { width - 5, hem } };
        if (style == 3)
            bodice.insert(bodice.end(), { { 6, hem }, { 1, 58 }, { -6, hem + 1 } });
        else
            bodice.push_back({ 2, hem + 1 });
        bodice.insert(bodice.end(), { { -width, hem - 1 }, { -m_waist, 53 }, { -shoulder, 37 }, { -shoulder, 33 } });
        d.shape(bodice, m_cloth);
        // A broad wash on the unlit side leaves room for the ink folds.
        d.shape({ { shoulder - 2, 37 }, { m_waist, 53 }, { width - 0.8f, hem - 2.5f }, { width - 5, hem - 1 },
                    { width - 8, hem - 1 }, { m_waist - 4, 55 } }, shade(m_cloth), 0);
        if (style == 1) { // Crossed robe with a draped sash.
            d.shape({ { -6, 30 }, { -2, 31 }, { m_waist - 3, 52 }, { m_waist - 6, 54 } }, linen, 0.55f);
            d.stroke({ { m_waist - 5, 57 }, { 3, 72 }, { -2, hem - 3 } }, 0.45f);
        } else if (style == 3) { // The coat tails part over the trousers.
            d.shape({ { -5, 31 }, { 3, 32 }, { 5, 49 }, { 2, 55 }, { -4, 49 } }, linen, 0.65f);
            d.stroke({ { -8, 32 }, { -11, 39 }, { -6, 40 }, { -7, 43 }, { 0, 51 } }, 0.7f);
        } else if (style == 2) {
            d.shape({ { -7, 31 }, { 6, 31 }, { 4, 36 }, { 0, 39 }, { -4, 36 } }, linen, 0.65f);
            d.stroke({ { -4, 59 }, { -7, 68 }, { -width + 4, hem - 4 } }, 0.45f);
        } else {
            d.shape({ { -7, 31 }, { 5, 31 }, { 2, 36 }, { -2, 38 } }, linen, 0.7f);
            d.stroke({ { -width + 2, hem - 4 }, { -3, hem - 2 }, { 0, hem - 4 } }, 0.55f);
        }
        d.shape({ { -m_waist, 52 }, { m_waist, 50 }, { m_waist, 54 }, { -m_waist, 56 } }, style == 1 ? brass : boots, 0.75f);
        d.oval({ -2, 53.1f }, { 2, 1.7f }, brass, 0.65f);
        for (int i = 0; i < 3; ++i)
            d.stroke({ { width - 8 + i * 2, hem - 3.5f }, { width - 6.5f + i * 2, hem - 6.5f - i } }, 0.38f);
    }

    void drawAccessory(const drawing& d) const
    {
        switch (pick(feature::accessory)) {
        case 1: {
            const glm::vec4 scarf = pick(feature::cloth_colour) == 3 ? shade(cloth_tones[1]) : brass;
            d.shape({ { 5, 32 }, { 11, 32 }, { 17, 36 }, { 24, 35 }, { 21, 38 }, { 24, 40 },
                        { 16, 39 }, { 11, 35 }, { 8, 35 }, { 12, 42 }, { 8, 40 } }, scarf);
            d.shape({ { -7, 30 }, { 1, 32 }, { 7, 30 }, { 10, 33 }, { 4, 36 }, { -2, 39 }, { -7, 34 } }, scarf);
            d.stroke({ { -5, 33 }, { -1, 35 }, { 5, 33 } }, 0.5f);
            break;
        }
        case 2: {
            d.shape({ { m_shoulder - 4, 32 }, { m_shoulder - 1, 33 }, { -m_hip + 3, 62 }, { -m_hip, 60 } }, boots, 0.8f);
            const auto bag = d.placed({ -m_hip, 61 });
            bag.shape({ { -5, -4 }, { 4, -5 }, { 6, 3 }, { 5, 6 }, { -3, 7 }, { -5, 5 } }, leather);
            bag.shape({ { -6, -4 }, { 4, -6 }, { 5, -2 }, { 2, 1 }, { -3, 2 } }, shade(leather), 0.8f);
            bag.oval({ 0, 0 }, { 1, 1.3f }, brass, 0.4f);
            break;
        }
        }
    }

    void drawArmour(const drawing& d) const
    {
        const int armour = pick(feature::armour);
        if (!armour)
            return;
        const float w = m_waist + 1;
        const float s = m_shoulder - 2;
        const std::vector<glm::vec2> chest { { -s, 34 }, { -7, 31 }, { -4, 35 }, { 2, 36 }, { 7, 31 },
            { s, 34 }, { s - 2, 42 }, { w, 48 }, { w, 52 }, { 2, 55 }, { -w, 52 }, { -w, 46 }, { -s + 1, 41 } };
        const auto material = std::array { leather, shade(metal), metal }[armour - 1];
        d.shape(chest, material);
        d.shape({ { s - 1, 36 }, { s - 2.5f, 42 }, { w - 0.5f, 48 }, { w - 0.5f, 51.5f }, { 2, 54 },
                    { 4, 49 }, { w - 3, 44 } }, shade(material), 0);
        if (armour == 1) {
            d.shape({ { -s + 1, 34 }, { -s + 4, 32.5f }, { w, 49 }, { w, 52 } }, boots, 0.65f);
            d.oval({ -2, 41.5f }, { 1.8f, 1.6f }, brass, 0.55f);
        } else if (armour == 2) {
            for (int row = 0; row < 3; ++row) {
                for (int col = -1; col <= 1; ++col) {
                    const auto ring = d.placed({ col * 5.0f + (row % 2 ? 2 : 0), 39.0f + row * 4 });
                    ring.stroke({ { -1.6f, 0 }, { 0, 1.5f }, { 1.6f, 0 } }, 0.55f);
                }
            }
        } else {
            d.shape({ { -s + 2, 35 }, { -8, 34 }, { -5, 38 }, { -w + 2, 41 } }, glm::mix(metal, eye_white, 0.5f), 0);
            d.stroke({ { 1, 38 }, { 2, 45 }, { 0, 50 }, { -w + 2, 48 } }, 0.65f);
            d.stroke({ { 2, 45 }, { w - 2, 42 } }, 0.45f);
            for (float side : { -1.0f, 1.0f }) {
                const auto shoulder = d.placed({ side * s, 34 }, { side, 1 });
                shoulder.shape({ { -4, 1 }, { -1, -2 }, { 3, -1 }, { 6, 3 }, { 6, 5 }, { 1, 6 }, { -4, 4 } }, metal);
            }
        }
    }

    void drawHairBack(const drawing& d) const
    {
        const int hat = pick(feature::helmet);
        if (hat == 1) {
            d.shape({ { -15, 25 }, { -16, 12 }, { -13, 3 }, { -6, -3 }, { 7, -5 }, { 14, 3 }, { 17, 13 },
                        { 14, 23 }, { 19, 31 }, { 6, 35 }, { -4, 32 }, { -14, 34 } }, shade(m_cloth));
            return;
        }
        if (hat == 3)
            return;
        switch (pick(feature::hair)) {
        case 2: // Long locks break around the shoulders.
            d.shape({ { -13, 8 }, { 11, 5 }, { 15, 14 }, { 14, 24 }, { 17, 33 }, { 13, 32 }, { 12, 37 },
                        { 5, 31 }, { -6, 30 }, { -14, 36 }, { -13, 31 }, { -17, 32 }, { -14, 23 } }, shade(m_hair));
            break;
        case 3:
            d.shape({ { 8, 8 }, { 14, 5 }, { 18, 7 }, { 19, 17 }, { 23, 22 }, { 18, 23 }, { 14, 19 }, { 12, 12 } }, m_hair);
            break;
        case 7:
            d.shape({ { 9, 13 }, { 14, 12 }, { 16, 18 }, { 14, 21 }, { 17, 23 }, { 18, 27 }, { 16, 30 },
                        { 19, 36 }, { 15, 35 }, { 12, 31 }, { 13, 28 }, { 10, 25 }, { 11, 21 }, { 9, 18 } }, m_hair);
            d.stroke({ { 13, 21 }, { 15.5f, 23 } }, 0.7f);
            d.stroke({ { 13, 28 }, { 16, 26 } }, 0.7f);
            break;
        }
    }

    void drawHead(const drawing& d) const
    {
        const int face = pick(feature::face);
        const float jaw = std::array { 8.3f, 10.8f, 12.0f }[face];
        const float chin = std::array { 29.0f, 27.0f, 28.0f }[face];
        drawEars(d);
        d.shape({ { -13, 10 }, { -11, 4 }, { -6, 0.5f }, { 3, 0 }, { 10, 3 }, { 13, 8 }, { 13, 16 },
                    { jaw, 23 }, { 4, chin - 1 }, { -1, chin }, { -5.5f, chin - 1.5f }, { -jaw, 23 }, { -12.5f, 18 } }, m_skin);
        d.shape({ { 12.5f, 12 }, { 12.5f, 16 }, { jaw - 0.4f, 22.6f }, { 4, chin - 1.5f }, { -1, chin - 0.5f },
                    { 4, chin - 4 }, { 8.5f, 21 }, { 10, 17 } }, shade(m_skin), 0);
        const auto cheek = glm::mix(m_skin, cloth_tones[0], 0.28f);
        d.shape({ { -10.4f, 17.5f }, { -6.5f, 17.4f }, { -7.5f, 19 }, { -10, 19.5f } }, cheek, 0);
        d.shape({ { 4, 18 }, { 9, 17 }, { 8, 19.2f }, { 5, 19.5f } }, cheek, 0);
        if (m_look.skull)
            drawSkull(d);
        else
            drawFace(d);
        if (m_look.snout)
            drawSnout(d);
        if (m_look.tusks)
            drawTusks(d);
        if (m_look.stitches)
            drawStitches(d);
        drawBeard(d, jaw, chin);
        if (!pick(feature::helmet))
            drawHair(d);
        else
            drawHat(d);
        if (m_look.crest)
            drawCrest(d);
        drawHorns(d);
    }

    void drawEars(const drawing& d) const
    {
        if (m_look.ear == ears::round) {
            // The human ears, slightly different on each side.
            d.oval({ -12, 16 }, { 2.9f, 3.7f }, m_skin, 0.8f);
            d.oval({ 12, 16.5f }, { 2.8f, 3.5f }, m_skin, 0.8f);
            return;
        }
        for (float side : { -1.0f, 1.0f }) {
            const auto ear = d.placed({ side * 12, 16 }, { side, 1 });
            switch (m_look.ear) {
            case ears::round:
                break;
            case ears::pointed:
                ear.shape({ { -1, -3 }, { 6, -7 }, { 3, 1 }, { 0, 3 } }, m_skin, 0.8f);
                break;
            case ears::long_pointed:
                ear.shape({ { -1, -3 }, { 11, -9 }, { 8, -4 }, { 3, 2 }, { 0, 3 } }, m_skin, 0.8f);
                ear.stroke({ { 1, -1 }, { 7, -5 } }, 0.45f);
                break;
            case ears::bull:
                ear.shape({ { 0, -4 }, { 7, -5 }, { 9, -3 }, { 6, 0 }, { 0, 0 } }, m_skin, 0.8f);
                break;
            case ears::none:
                break;
            }
        }
    }

    // Empty sockets, a nose hole and a row of teeth.
    void drawSkull(const drawing& d) const
    {
        for (float side : { -1.0f, 1.0f })
            d.oval({ -0.7f + side * 5.4f, 14.8f }, { 2.6f, 2.9f }, socket, 0.6f);
        d.shape({ { -2.2f, 20.2f }, { 0.6f, 20.2f }, { -0.8f, 17.6f } }, socket, 0.5f);
        d.shape({ { -5, 22 }, { 4, 22 }, { 3.6f, 25.5f }, { -4.6f, 25.5f } }, glm::mix(bone, eye_white, 0.5f), 0.6f);
        for (float x = -3.2f; x < 3.5f; x += 1.8f)
            d.stroke({ { x, 22.2f }, { x, 25.3f } }, 0.4f);
    }

    void drawSnout(const drawing& d) const
    {
        const bool bull = m_look.horn == horns::bull;
        const auto muzzle = glm::mix(m_skin, eye_white, 0.22f);
        if (bull)
            d.shape({ { -8, 17 }, { 7, 17 }, { 8, 23 }, { 5, 27 }, { -6, 27 }, { -9, 23 } }, muzzle, 0.8f);
        else
            d.shape({ { -7, 16.5f }, { 6, 16.5f }, { 7, 21 }, { 4, 25.5f }, { -1, 27 }, { -6, 25 }, { -8, 21 } }, muzzle, 0.8f);
        d.dot({ -2.7f, 19.5f }, 0.8f);
        d.dot({ 1.7f, 19.5f }, 0.8f);
        d.stroke({ { -5, 23.6f }, { -0.5f, 24.4f }, { 4, 23.6f } }, 0.6f);
        if (bull)
            d.oval({ -0.5f, 25.4f }, { 2.2f, 1.6f }, brass, 0.5f);
    }

    void drawTusks(const drawing& d) const
    {
        for (float side : { -1.0f, 1.0f }) {
            const auto tusk = d.placed({ -0.7f + side * 3.4f, 23 }, { side, 1 });
            tusk.shape({ { -0.9f, 0.4f }, { 0.4f, -4.2f }, { 1.1f, 0.2f } }, bone, 0.55f);
        }
    }

    void drawStitches(const drawing& d) const
    {
        d.stroke({ { 6, 9 }, { 8, 14 }, { 7, 20 } }, 0.5f);
        for (float y : { 10.5f, 13.5f, 16.5f, 19.0f })
            d.stroke({ { 5.8f, y }, { 8.6f, y + 0.6f } }, 0.4f);
    }

    void drawCrest(const drawing& d) const
    {
        for (int spike = 0; spike < 4; ++spike) {
            const float x = -6 + spike * 4.0f;
            d.shape({ { x - 2.2f, 1.5f - (spike == 1 || spike == 2 ? 1.2f : 0) }, { x + 0.5f, -5.5f + (spike % 3 ? 0 : 2) }, { x + 2.2f, 1.2f } }, shade(m_skin), 0.6f);
        }
    }

    void drawHorns(const drawing& d) const
    {
        for (float side : { -1.0f, 1.0f }) {
            const auto horn = d.placed({ 0, 0 }, { side, 1 });
            switch (m_look.horn) {
            case horns::bull:
                horn.shape({ { 10, 7 }, { 13, 4 }, { 19, 2 }, { 24, -4 }, { 23, -9 }, { 26, -4 }, { 23, 4 }, { 16, 9 }, { 12, 10 } }, bone, 0.8f);
                break;
            case horns::demon:
                horn.shape({ { 4, 3 }, { 7, 0 }, { 10, -5 }, { 9, -11 }, { 12, -6 }, { 11, 0 }, { 7, 4 } }, socket, 0.8f);
                break;
            case horns::small:
                horn.shape({ { 4, 2 }, { 6, -3 }, { 8, -5 }, { 8, 0 }, { 7, 3 } }, bone, 0.6f);
                break;
            case horns::none:
                return;
            }
        }
    }

    // Bat wings spread behind the shoulders.
    void drawWings(const drawing& body) const
    {
        for (float side : { -1.0f, 1.0f }) {
            const auto wing = body.placed({ side * m_shoulder * 0.6f, 36 }, { side, 1 });
            const glm::vec4 membrane = shade(m_skin);
            wing.shape({ { 0, -2 }, { 12, -16 }, { 26, -24 }, { 24, -14 }, { 27, 2 }, { 20, -2 }, { 18, 10 },
                           { 12, 4 }, { 8, 16 }, { 2, 8 } }, membrane);
            wing.stroke({ { 0, -2 }, { 26, -24 } }, 0.7f);
            wing.stroke({ { 12, -16 }, { 20, -2 } }, 0.45f);
            wing.stroke({ { 12, -16 }, { 12, 4 } }, 0.45f);
        }
    }

    // A tail curling out to the viewer's right from behind the hips.
    void drawTail(const drawing& body) const
    {
        const auto tail = body.placed({ m_hip - 3, 58 });
        const bool spade = m_look.wings;
        tail.shape({ { -2, -2 }, { 3, -1 }, { 10, 8 }, { 15, 22 }, { 17, 30 }, { 14, 31 }, { 11, 23 }, { 5, 11 }, { -1, 4 } }, spade ? socket : m_skin);
        if (spade)
            tail.shape({ { 13, 29 }, { 19, 27 }, { 18, 34 }, { 15, 37 }, { 12, 33 } }, socket, 0.7f);
    }

    // A bare chest with a cloth wrapped at the hips: ribs on a skeleton, muscle on the brutes.
    void drawLoincloth(const drawing& d) const
    {
        d.shape({ { -m_shoulder, 33 }, { -5, 30 }, { 5, 30 }, { m_shoulder, 33 }, { m_shoulder - 2, 40 }, { m_waist, 53 },
                    { m_hip, 60 }, { -m_hip, 60 }, { -m_waist, 53 }, { -m_shoulder + 1, 40 } }, m_skin);
        d.shape({ { m_shoulder - 2, 40 }, { m_waist, 53 }, { m_hip, 60 }, { m_hip - 4, 60 }, { m_waist - 3, 52 } }, shade(m_skin), 0);
        if (m_look.skull) {
            d.stroke({ { 0, 33 }, { 0, 52 } }, 0.6f);
            for (int rib = 0; rib < 4; ++rib) {
                const float y = 36 + rib * 4.0f, w = m_waist + 3 - rib;
                d.stroke({ { -w, y + 2 }, { -2, y }, { 2, y }, { w, y + 2 } }, 0.55f);
            }
        } else {
            d.stroke({ { -m_shoulder + 4, 39 }, { -2, 41 }, { 0, 38 } }, 0.5f);
            d.stroke({ { 0, 38 }, { 2, 41 }, { m_shoulder - 4, 39 } }, 0.5f);
            d.stroke({ { 0, 44 }, { 0, 52 } }, 0.4f);
        }
        d.shape({ { -m_hip, 57 }, { m_hip, 57 }, { m_hip, 61 }, { -m_hip, 61 } }, boots, 0.7f);
        d.shape({ { -5, 61 }, { 5, 61 }, { 4, 73 }, { 0, 75 }, { -4, 72 } }, m_cloth, 0.8f);
    }

    void drawFace(const drawing& d) const
    {
        for (float side : { -1.0f, 1.0f }) {
            const auto eye = d.placed({ -0.7f + side * 5.4f, 14.8f - side * 0.2f }, { side, 1 });
            switch (pick(feature::eyes)) {
            case 0:
                eye.dot({ 0, 0 }, 1.12f);
                break;
            case 1:
                eye.shape({ { -2, 0.3f }, { -0.5f, -1.1f }, { 1, -1.1f }, { 2.3f, -0.2f }, { 0.5f, 0.9f } }, eye_white, 0.55f);
                eye.dot({ -0.25f, 0 }, 0.85f);
                break;
            case 2:
                eye.oval({ 0, 0 }, { 1.8f, 1.85f }, eye_white, 0.55f);
                eye.dot({ -0.2f, 0.2f }, 0.95f);
                break;
            }
            switch (pick(feature::brows)) {
            case 0:
                eye.stroke({ { -1.6f, -3.1f }, { 1.9f, -3.7f } }, 0.65f);
                break;
            case 1:
                eye.shape({ { -2, -2.7f }, { -2, -4.2f }, { 1, -4.8f }, { 2.7f, -4 } }, shade(m_hair), 0.55f);
                break;
            case 2:
                eye.stroke({ { -1.7f, -3.4f }, { 0.4f, -4.8f }, { 2.4f, -4.1f } }, 0.7f);
                break;
            }
        }
        switch (pick(feature::nose)) {
        case 0:
            d.stroke({ { -2.7f, 18.4f }, { -1.7f, 19.3f }, { -0.2f, 19 } }, 0.55f);
            break;
        case 1:
            d.stroke({ { -1, 15.2f }, { -2.9f, 19.4f }, { -0.5f, 20 } }, 0.68f);
            break;
        case 2:
            d.stroke({ { -3.8f, 18.6f }, { -2.8f, 19.8f }, { -0.5f, 20 }, { 1, 19 } }, 0.62f);
            break;
        }
        const float corners = std::array { -1.2f, 0.0f, 1.2f }[pick(feature::mouth)];
        d.stroke({ { -4, 22.7f + corners }, { -1.5f, 23 }, { 0, 22.9f }, { 2.5f, 22.4f + corners } }, 0.8f);
    }

    void drawBeard(const drawing& d, float jaw, float chin) const
    {
        switch (pick(feature::beard)) {
        case 1:
            for (float side : { -1.0f, 1.0f }) {
                const auto cheek = d.placed({ 0, 0 }, { side, 1 });
                for (int i = 0; i < 5; ++i) {
                    const float x = 3 + i * 1.4f;
                    cheek.dot({ x, chin - x * 0.65f - 1.8f - d.nib.unit() * 1.8f }, 0.5f, 0.65f);
                }
            }
            break;
        case 2:
        case 3: {
            const bool longBeard = pick(feature::beard) == 3;
            const float tip = longBeard ? 41 : chin + 2;
            d.shape({ { -12, 17 }, { -7, 22 }, { -5, 24 }, { 1, 25 }, { 5, 23 }, { 12, 17 }, { jaw, 26 },
                        { 6, tip - 4 }, { 5, tip - 1 }, { 2, tip - 2 }, { -1, tip }, { -7, tip - 3 }, { -jaw, 25 } }, m_hair);
            d.stroke({ { 6, 27 }, { 3, tip - 3 } }, 0.5f);
            break;
        }
        case 4:
            d.shape({ { -4, 25 }, { -1, 25.5f }, { 2.7f, 24.8f }, { 2, chin }, { -1, chin + 3 }, { -3.5f, chin } }, m_hair, 0.8f);
            break;
        }
    }

    void drawHair(const drawing& d) const
    {
        const int hair = pick(feature::hair);
        if (!hair)
            return;
        if (hair == 5) {
            d.oval({ 7, 0 }, { 6.3f, 6 }, m_hair);
            d.stroke({ { 5, -3 }, { 9, -2 }, { 10, 0 } }, 0.5f);
        }
        std::vector<glm::vec2> cap;
        if (hair == 4) {
            cap = { { -13, 16 }, { -15, 8 }, { -13, 8 }, { -14, 2 }, { -9, 4 }, { -6, -3 }, { -3, 0 },
                { 2, -6 }, { 3, -2 }, { 11, -4 }, { 10, 0 }, { 16, 1 }, { 13, 5 }, { 15, 9 }, { 12, 15 } };
        } else if (hair == 6) {
            cap = { { -13, 18 }, { -16, 16 }, { -15, 12 }, { -17, 9 }, { -16, 5 }, { -13, 4 }, { -13, 1 }, { -9, -2 },
                { -5, -1 }, { -2, -4 }, { 3, -4 }, { 6, -2 }, { 10, -3 }, { 14, 0 }, { 14, 3 }, { 17, 5 },
                { 17, 9 }, { 15, 11 }, { 16, 15 }, { 12, 18 } };
        } else {
            cap = { { -12.8f, 17 }, { -14, 10 }, { -13, 5 }, { -10, 0.8f }, { -4, -2 }, { 4, -2.5f },
                { 10, 0 }, { 13.5f, 4.5f }, { 14, 10 }, { 12.2f, 16 } };
        }
        if (hair == 3 || hair == 5 || hair == 7)
            cap.insert(cap.end(), { { 9, 8 }, { 4, 4 }, { -1, 7 }, { -8, 9 }, { -11, 12 } });
        else
            cap.insert(cap.end(), { { 8, 8 }, { 5, 6 }, { 0, 10 }, { 0, 7 }, { -7, 11 }, { -6, 8 }, { -11, 12 } });
        d.shape(cap, m_hair);
        d.shape({ { -10, 5 }, { -6, 1 }, { 0, -0.2f }, { -3, 1.9f } }, glm::mix(m_hair, linen, 0.35f), 0);
    }

    void drawHat(const drawing& d) const
    {
        switch (pick(feature::helmet)) {
        case 1:
            d.shape({ { -15, 17 }, { -15, 7 }, { -10, -1 }, { 1, -4 }, { 8, -4 }, { 15, 5 }, { 16, 17 },
                        { 12, 21 }, { 11, 12 }, { 6, 6 }, { -2, 4 }, { -10, 9 } }, m_cloth);
            d.stroke({ { 5, -1 }, { 10, 3 }, { 12, 7 } }, 0.5f);
            break;
        case 2:
            d.shape({ { -14, 11 }, { -14, 6 }, { -10, 1 }, { -1, -2 }, { 8, -1.5f }, { 13, 2 },
                        { 15, 8 }, { 12, 10 }, { 5, 7 }, { -4, 7 } }, leather);
            d.shape({ { -16, 10 }, { -6, 6 }, { 6, 5.5f }, { 11, 8 }, { -3, 9 }, { -13, 12 } }, boots, 0.8f);
            break;
        case 3:
            d.shape({ { -14, 11 }, { -13, 4 }, { -9, 0 }, { -1, -4 }, { 7, -2 }, { 12, 2 }, { 14, 8 },
                        { 13, 19 }, { 9, 21 }, { 9, 12 }, { 2, 10 }, { 0, 16 }, { -2, 15 }, { -2, 10 }, { -10, 11 } }, metal);
            d.stroke({ { -11, 7 }, { -2, 5.5f }, { 7, 7 }, { 12, 10 } }, 0.65f);
            d.stroke({ { -1, -2 }, { -2, 3 } }, 0.45f);
            break;
        case 4:
            d.shape({ { -11, 7 }, { -8, -4 }, { -4, -6 }, { 2, -4 }, { 7, -5 }, { 11, 7 } }, m_cloth);
            d.shape({ { -20, 10 }, { -16, 7 }, { -6, 5 }, { 8, 4 }, { 16, 2 }, { 18, 3 }, { 14, 8 }, { 4, 10 }, { -11, 11 } }, shade(m_cloth));
            break;
        }
    }

    void drawWeapon(const drawing& d, float handY) const
    {
        switch (pick(feature::weapon)) {
        case 1:
        case 6: {
            const float length = pick(feature::weapon) == 1 ? 39 : 16;
            d.shape({ { -2.5f, -5 }, { -0.6f - length * 0.24f, -length + 5 }, { -length * 0.26f, -length },
                        { 3.2f - length * 0.24f, -length + 4 }, { 1.2f, -5 } }, metal);
            d.stroke({ { -1, -6 }, { 1.2f, 4 } });
            d.shape({ { -6, -4.5f }, { 3.9f, -7 }, { 4.5f, -5.5f }, { -5, -3 } }, brass, 0.8f);
            break;
        }
        case 2:
            d.shape({ { 0, 5 }, { -6, -26 }, { -3.7f, -27 }, { 2, 4 } }, wood);
            d.shape({ { -5, -23 }, { -12, -27 }, { -15, -26 }, { -15, -21 }, { -12, -16 },
                        { -9, -18.5f }, { -4, -19 }, { -2, -20 }, { -2, -23 } }, metal);
            break;
        case 3:
        case 4: {
            const float tip = 3 - handY;
            const float heel = 98 - handY;
            d.shape({ { 2, heel }, { 0.3f, heel }, { -3, tip + 5 }, { -0.8f, tip + 4 } }, wood);
            if (pick(feature::weapon) == 3)
                d.shape({ { -4.4f, tip + 5 }, { -3.5f, tip - 6 }, { 0.8f, tip + 2 }, { -1.5f, tip + 7 } }, metal);
            else {
                d.shape({ { -3, tip + 7 }, { -5.5f, tip + 1 }, { -4, tip - 3 }, { -1, tip - 4 },
                            { 1, tip - 2 }, { -2, tip - 1 }, { -1, tip + 2 }, { 2, tip }, { 1, tip + 4 } }, wood);
                d.dot({ -1, tip + 5 }, 1, 0.6f);
            }
            break;
        }
        case 5:
            d.shape({ { 6, -24 }, { 1, -17 }, { -2.4f, -7 }, { -1.3f, 4 }, { 3, 15 }, { 8, 21 },
                        { 4.5f, 12 }, { 1, 3 }, { 0, -7 }, { 2.8f, -16 } }, wood, 0.9f);
            d.stroke({ { 6, -24 }, { 8, 21 } }, 0.55f);
            break;
        }
    }

    void drawShield(const drawing& d) const
    {
        switch (pick(feature::shield)) {
        case 1:
            d.oval({ 0, 0 }, { 11.5f, 12.5f }, shade(metal));
            d.oval({ 0, 0 }, { 9.6f, 10.5f }, wood, 0.7f);
            d.stroke({ { -4, -8 }, { -5, 7.5f } }, 0.5f);
            d.stroke({ { 5, -7.7f }, { 4, 8 } }, 0.5f);
            d.oval({ 0, 0 }, { 3.3f, 3.6f }, brass);
            break;
        case 2:
            d.shape({ { -10, -11 }, { -2, -13 }, { 10, -11 }, { 9, 0 }, { 6, 8 }, { 1, 16 }, { -5, 10 }, { -9, 2 } }, m_cloth);
            d.shape({ { -8, -8 }, { -2, -10 }, { 8, -8 }, { 7, -4 }, { -2, -6 }, { -8, -4 } }, linen, 0.55f);
            d.stroke({ { -1, -4 }, { 0, 11 } }, 0.5f);
            break;
        }
    }

    const character_spec& m_spec;
    const pose& m_pose;
    const species_look& m_look;
    glm::vec4 m_skin, m_hair, m_cloth;
    float m_shoulder, m_waist, m_hip;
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
    for (size_t part = 0; part < feature_count; ++part) {
        const auto which = static_cast<feature>(part);
        if (which == feature::species)
            continue; // always human
        const auto count = which == feature::clothing ? human_clothing : featureOptions(which).size();
        spec.set(which, static_cast<int>(rng() % count));
    }
    // Leave room in a lineup for travellers whose hair and clothing are both visible.
    if (rng() % 3 == 0)
        spec.set(feature::helmet, 0).set(feature::armour, 0);
    if (spec[feature::sex] == 1)
        spec.set(feature::beard, 0);
    // Spears, staves and bows need both hands.
    if (spec[feature::weapon] == 3 || spec[feature::weapon] == 4 || spec[feature::weapon] == 5)
        spec.set(feature::shield, 0);
    return spec;
}

character_spec character_spec::randomMonster(uint32_t seed)
{
    std::mt19937 rng(seed);
    character_spec spec;
    spec.seed = seed;
    for (size_t part = 0; part < feature_count; ++part)
        spec.set(static_cast<feature>(part), static_cast<int>(rng() % featureOptions(static_cast<feature>(part)).size()));
    spec.set(feature::species, 1 + static_cast<int>(rng() % (std::size(species_names) - 1)));
    if (rng() % 4)
        spec.set(feature::helmet, 0); // a monster's head is its best feature
    if (looks[spec[feature::species]].bulk >= 5 && rng() % 2)
        spec.set(feature::clothing, 4); // brutes go bare-chested
    if (spec[feature::weapon] == 3 || spec[feature::weapon] == 4 || spec[feature::weapon] == 5)
        spec.set(feature::shield, 0);
    return spec.suitSpecies();
}

character_spec& character_spec::suitSpecies()
{
    const auto& look = looks[(*this)[feature::species]];
    if (look.skull || look.snout || look.crest || (*this)[feature::sex] == 1)
        set(feature::beard, 0);
    if (look.skull || look.crest || look.horn == horns::small)
        set(feature::hair, 0);
    if (look.horn != horns::none || look.crest)
        set(feature::helmet, 0); // horns and crests stay visible
    if ((*this)[feature::clothing] == 4)
        set(feature::armour, 0); // a loincloth means a bare chest
    return *this;
}

image drawCharacter(const character_spec& spec, int size)
{
    return artist(spec).draw(size);
}
