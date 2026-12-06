#include <functional>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <argparse/argparse.hpp>

#include "tr/tr_font.h"
#include "tr/resource.h"

#include "application.h"
#include "game_layer.h"
#include "ui_layer.h"
#include "debug_layer.h"
#include "character.h"
#include "monster.h"
#include "lines.h"
#include "stb_image_write.h"

// `count` figures drawn by `draw(index)`, `columns` per row, alpha-blended onto paper.
static image lineupOnPaper(const std::function<image(uint32_t)>& draw, int count, int columns, int size)
{
    const int rows = (count + columns - 1) / columns;
    image out(size * columns, size * rows, { 245, 242, 235, 255 });
    for (int index = 0; index < count; ++index) {
        const auto figure = draw(static_cast<uint32_t>(index));
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const auto over = figure.getPixel(x, y);
                const int ox = (index % columns) * size + x, oy = (index / columns) * size + y;
                // Blend the colour only: the paper stays opaque.
                const glm::vec3 mixed = glm::round(glm::mix(glm::vec3(out.getPixel(ox, oy)), glm::vec3(over), over.a / 255.0f));
                out.setPixel(ox, oy, glm::u8vec4(glm::u8vec3(mixed), 255));
            }
        }
    }
    return out;
}

int main(int argc, char* argv[])
{
    auto console = spdlog::stdout_color_mt("console");
    spdlog::set_default_logger(console);

    int sdf_padding{ 3 };
    int sdf_edge{ 128 };
    float sdf_scale{ 64.f };
    int verbosity{ 0 };
    int width{ 1440 };
    int height{ 960 };
    bool windowed{ false };
    bool debug_tools{ false };
    bool help_shown{ false };
    std::string resource_path{ "resources" };

    argparse::ArgumentParser args(argv[0], "1.0", argparse::default_arguments::none);
    args.add_argument("--help")
        .action([&](const std::string&) {
            std::cout << args << std::endl;
            help_shown = true;
        })
        .default_value(false)
        .implicit_value(true)
        .nargs(0)
        .help("shows help message");
    args.add_argument("-V", "--verbose").action([&](const auto&) { ++verbosity; }).append().default_value(false).implicit_value(true).nargs(0);
    args.add_argument("-w", "--width").default_value(1440).nargs(1).scan<'d', int>().store_into(width);
    args.add_argument("-h", "--height").default_value(960).nargs(1).scan<'d', int>().store_into(height);
    args.add_argument("--windowed").default_value(false).nargs(0).implicit_value(true).store_into(windowed);
    args.add_argument("--debug-tools").default_value(false).nargs(0).implicit_value(true).store_into(debug_tools)
        .help("Enable the ~ console and ImGui editors in a release build (always on in debug builds).");
    args.add_argument("-r", "--resources", "--resource-path").default_value("resources").nargs(1).store_into(resource_path);
    args.add_argument("--font-scale").default_value(sdf_scale).scan<'g', float>().nargs(1).help("The font scale to apply. Kind of font height.");
    args.add_argument("--padding").default_value(sdf_padding).scan<'d', int>().nargs(1).help("The padding around the glyph.").store_into(sdf_padding);
    args.add_argument("--edge").default_value(sdf_edge).scan<'d', int>().nargs(1).help("The edge value.").store_into(sdf_edge);
    
    argparse::ArgumentParser sdf_command("sdf");
    sdf_command.add_description("Generate a signed distance field from a given image.");
    sdf_command.add_argument("input").help("The input font file.").nargs(1).required();
    sdf_command.add_argument("output").help("The output SDF image file.").nargs(1).required();
    args.add_subparser(sdf_command);

    argparse::ArgumentParser lines_command("lines");
    lines_command.add_description("Generate a sheet of scribbled wall tiles.");
    lines_command.add_argument("-t", "--thickness").help("Line thickness in pixels.").nargs(1).scan<'g', float>().default_value(2.5f);
    lines_command.add_argument("-a", "--amplitude").help("Largest sideways wobble of a line, in pixels.").nargs(1).scan<'g', float>().default_value(1.5f);
    lines_command.add_argument("-s", "--seed").help("Seed; the same seed gives the same sheet.").nargs(1).scan<'d', int>().default_value(1);
    lines_command.add_argument("--size").help("Tile size in pixels.").nargs(1).scan<'d', int>().default_value(64);
    lines_command.add_argument("--preview").help("Also write a small dungeon drawn with the tiles to this file.").nargs(1);
    lines_command.add_argument("output").help("The output image file.").nargs(1).required();
    args.add_subparser(lines_command);

    argparse::ArgumentParser character_command("character");
    character_command.add_description("Generate an ink-drawn character from a seed.");
    character_command.add_argument("-s", "--seed").help("Seed; the same seed gives the same character.").nargs(1).scan<'d', int>().default_value(1);
    character_command.add_argument("--size").help("Image size in pixels.").nargs(1).scan<'d', int>().default_value(128);
    character_command.add_argument("--lineup").help("Draw 16 characters (seed onwards) on paper instead of one.").default_value(false).implicit_value(true).nargs(0);
    character_command.add_argument("output").help("The output image file.").nargs(1).required();
    args.add_subparser(character_command);

    argparse::ArgumentParser monster_command("monster");
    monster_command.add_description("Generate an ink-drawn monster from a seed: even seeds give humanoids, odd seeds creatures.");
    monster_command.add_argument("-s", "--seed").help("Seed; the same seed gives the same monster.").nargs(1).scan<'d', int>().default_value(1);
    monster_command.add_argument("--size").help("Image size in pixels.").nargs(1).scan<'d', int>().default_value(128);
    monster_command.add_argument("--lineup").help("Draw 16 monsters (seed onwards) on paper instead of one.").default_value(false).implicit_value(true).nargs(0);
    monster_command.add_argument("--catalogue").help("Draw every species and every creature once, on paper.").default_value(false).implicit_value(true).nargs(0);
    monster_command.add_argument("output").help("The output image file.").nargs(1).required();
    args.add_subparser(monster_command);

    try {
        args.parse_args(argc, argv);
    } catch (const std::exception& err) {
        if (help_shown)
            return 0;
        std::cout << args;
        spdlog::critical("Parsing command line arguments failed: {}", err.what());
        return 1;
    }

    if (help_shown)
        return 0;

    sdf_scale = args.get<float>("--font-scale");

    if (verbosity > 1)
        spdlog::set_level(spdlog::level::debug);
    else if (verbosity > 0)
        spdlog::set_level(spdlog::level::info);
    else
        spdlog::set_level(spdlog::level::warn);

    // Check if we are running the sdf command.
    if (args.is_subcommand_used("sdf")) {
        const auto& input_file = sdf_command.get<std::string>("input");
        const auto& output_file = sdf_command.get<std::string>("output");

        spdlog::info("Generating SDF from {} to {}", input_file, output_file);
        spdlog::info("  pixel scale: {}", sdf_scale);
        spdlog::info("  padding: {}", sdf_padding);
        spdlog::info("  edge: {}", sdf_edge);

        try {
            tr::font::generate_sdf_image(input_file, output_file, sdf_padding, sdf_edge, sdf_scale);
        } catch (const std::exception& e) {
            spdlog::critical("SDF generation failed: {}", e.what());
            return 1;
        }
        return 0;
    }

    if (args.is_subcommand_used("lines")) {
        const auto& output_file = lines_command.get<std::string>("output");
        const int size = lines_command.get<int>("--size");
        const float thickness = lines_command.get<float>("--thickness");
        const float amplitude = lines_command.get<float>("--amplitude");
        if (size < 8 || size > 1024 || thickness < 0.5f || thickness > 16.0f || amplitude < 0.0f || amplitude > 8.0f) {
            spdlog::critical("Use --size 8-1024, --thickness 0.5-16 and --amplitude 0-8 (got {}, {}, {}).", size, thickness, amplitude);
            return 1;
        }
        spdlog::info("Drawing tiles to {}", output_file);

        image img;
        lines generator;
        generator.setThickness(thickness)
            .setAmplitude(amplitude)
            .setSeed(static_cast<uint32_t>(lines_command.get<int>("--seed")))
            .setBorder(size / 8, size / 8);
        if (!generator.fitsTile(size, size)) {
            spdlog::critical("{}px tiles are too small for --thickness {} and --amplitude {}; use a larger --size or thinner lines.", size, thickness, amplitude);
            return 1;
        }
        generator.genTiles(img, size, size);

        const auto writePng = [](const std::string& file, const image& pixels) {
            if (stbi_write_png(file.c_str(), pixels.getWidth(), pixels.getHeight(), 4, pixels.getData().data(), pixels.getWidth() * 4))
                return true;
            spdlog::critical("Couldn't write {}", file);
            return false;
        };
        if (!writePng(output_file, img))
            return 1;
        if (lines_command.is_used("--preview")
            && !writePng(lines_command.get<std::string>("--preview"), generator.assembleMap(img, size, size, lines::previewLayout())))
            return 1;
        return 0;
    }
    
    if (args.is_subcommand_used("character")) {
        const auto& output_file = character_command.get<std::string>("output");
        const int size = character_command.get<int>("--size");
        const auto seed = static_cast<uint32_t>(character_command.get<int>("--seed"));
        if (size < 32 || size > 1024) {
            spdlog::critical("--size must be between 32 and 1024 pixels, not {}.", size);
            return 1;
        }
        const auto draw = [size, seed](uint32_t index) { return drawCharacter(character_spec::random(seed + index), size); };
        const image out = character_command.get<bool>("--lineup") ? lineupOnPaper(draw, 16, 8, size) : draw(0);
        if (!stbi_write_png(output_file.c_str(), out.getWidth(), out.getHeight(), 4, out.getData().data(), out.getWidth() * 4)) {
            spdlog::critical("Couldn't write {}", output_file);
            return 1;
        }
        return 0;
    }

    if (args.is_subcommand_used("monster")) {
        const auto& output_file = monster_command.get<std::string>("output");
        const int size = monster_command.get<int>("--size");
        const auto seed = static_cast<uint32_t>(monster_command.get<int>("--seed"));
        if (size < 32 || size > 1024) {
            spdlog::critical("--size must be between 32 and 1024 pixels, not {}.", size);
            return 1;
        }
        const auto draw = [size, seed](uint32_t index) { return drawMonster(monster_spec::random(seed + index), size); };
        // The catalogue: one row of humanoid species, one row of creatures, each from the seed.
        const auto catalogue = [size, seed](uint32_t index) {
            constexpr uint32_t species = 9;
            if (index < species) {
                auto body = character_spec::randomMonster(seed);
                return drawCharacter(body.set(feature::species, static_cast<int>(index) + 1).set(feature::helmet, 0).suitSpecies(), size);
            }
            auto beast = creature_spec::random(seed);
            beast.kind = static_cast<creature>(index - species);
            return drawCreature(beast.set(trait::size, 2), size);
        };
        const image out = monster_command.get<bool>("--catalogue") ? lineupOnPaper(catalogue, 18, 9, size)
            : monster_command.get<bool>("--lineup")                ? lineupOnPaper(draw, 16, 8, size)
                                                                    : draw(0);
        if (!stbi_write_png(output_file.c_str(), out.getWidth(), out.getHeight(), 4, out.getData().data(), out.getWidth() * 4)) {
            spdlog::critical("Couldn't write {}", output_file);
            return 1;
        }
        return 0;
    }

    tr::resource::set_resource_path(resource_path);
    // fun fact. Using a braced initializer to create game_data wraps it in a json array
    // well not so fun after all.
    auto game_data = tr::resource::load_json("game.cfg");

    auto window_name = game_data["window_name"].get<std::string>();
    core::application_info appinfo;
    appinfo.m_name = window_name;
    appinfo.m_width = width;
    appinfo.m_height = height;
    appinfo.m_fullscreen = !windowed;
    appinfo.m_verbosity = verbosity;

    core::application app{ appinfo };

    app.pushLayer<game_layer>("game_layer", game_data);
    app.pushLayer<ui_layer>("ui_layer", game_data);
    // The ImGui editors and ~ console are developer tools: always on in debug builds, opt-in in release.
#ifndef NDEBUG
    debug_tools = true;
#endif
    if (debug_tools)
        app.pushLayer<debug_layer>("debug_layer", 1024, 128);

#ifdef NDEBUG
    try {
#endif // NDEBUG
        app.run();
#ifdef NDEBUG
    } catch (const std::exception& e) {
        spdlog::critical("Unhandled exception: {}", e.what());
        std::exit(1);
    }
#endif // NDEBUG

    return 0;
}
