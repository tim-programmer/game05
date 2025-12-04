#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <gtest/gtest.h>
#include <argparse/argparse.hpp>

#include "tr/tr_font.h"
#include "tr/resource.h"

#include "application.h"
#include "game_layer.h"
#include "ui_layer.h"
#include "debug_layer.h"
#include "lines.h"

int main(int argc, char* argv[])
{
    auto console = spdlog::stdout_color_mt("console");
    spdlog::set_default_logger(console);

    int sdf_padding{ 3 };
    int sdf_edge{ 128 };
    float sdf_scale{ 64.f };
    int verbosity{ 0 };
    int width{ 1024 };
    int height{ 768 };
    bool windowed{ true };
    std::string resource_path{ "resources" };

    argparse::ArgumentParser args(argv[0], "1.0", argparse::default_arguments::none);
    args.add_argument("--help")
        .action([&](const std::string& s) { std::cout << s << args << std::endl; })
        .default_value(false)
        .implicit_value(true)
        .nargs(0)
        .help("shows help message");
    args.add_argument("-V", "--verbose").action([&](const auto&) { ++verbosity; }).append().default_value(false).implicit_value(true).nargs(0);
    args.add_argument("-w", "--width").default_value(1440).nargs(1).scan<'d', int>().store_into(width);
    args.add_argument("-h", "--height").default_value(960).nargs(1).scan<'d', int>().store_into(height);
    args.add_argument("--windowed").default_value(false).nargs(0).implicit_value(true).store_into(windowed);
    args.add_argument("-r", "--resources", "--resource-path").default_value("resources").nargs(1).store_into(resource_path);
    args.add_argument("--font-scale").default_value(sdf_scale).scan<'g', float>().nargs(1).help("The font scale to apply. Kind of font height.");
    args.add_argument("--padding").default_value(sdf_padding).scan<'d', int>().nargs(1).help("The padding around the glyph.").store_into(sdf_padding);
    args.add_argument("--edge").default_value(sdf_edge).scan<'d', int>().nargs(1).help("The edge value.").store_into(sdf_edge);
    
    argparse::ArgumentParser sdf_command("sdf");
    sdf_command.add_description("Generate a signed distance field from a given image.");
    sdf_command.add_argument("input").help("The input font file.").nargs(1).required();
    sdf_command.add_argument("output").help("The output SDF image file.").nargs(1).required();
    args.add_subparser(sdf_command);

    argparse::ArgumentParser test_command("test");
    args.add_subparser(test_command);

    argparse::ArgumentParser lines_command("lines");
    lines_command.add_description("Draw scribbled lines on an image.");
    lines_command.add_argument("-t", "--thickness").help("The thickness lines.").nargs(1).scan<'d', int>().default_value(1);
    lines_command.add_argument("-p", "--perturbation-chance").help("The chance of perturbation for line drawing.").nargs(1).scan<'g', float>().default_value(0.2f);
    lines_command.add_argument("-a", "--amplitude").help("The amplitude of perturbation for line drawing.").nargs(1).scan<'d', int>().default_value(2);
    lines_command.add_argument("output").help("The output image file.").nargs(1).required();
    args.add_subparser(lines_command);

    try {
        args.parse_args(argc, argv);
    } catch (const std::exception& err) {
        // Print help for arguments.
        std::cout << args;
        log_throw("Parsing command line arguments failed. {}", err.what());
    }

    sdf_scale = args.get<float>("--font-scale");

    if(verbosity > 1) {
        spdlog::set_level(spdlog::level::debug);
    } else if(verbosity > 0) {
        spdlog::set_level(spdlog::level::info);
    } else {
        spdlog::set_level(spdlog::level::warn);
    }

    // Check if we are running the sdf command.
    if(args.is_subcommand_used("sdf")) {
        const auto& input_file = sdf_command.get<std::string>("input");
        const auto& output_file = sdf_command.get<std::string>("output");

        spdlog::info("Generating SDF from {} to {}", input_file, output_file);
        spdlog::info("  pixel scale: {}", sdf_scale);
        spdlog::info("  padding: {}", sdf_padding);
        spdlog::info("  edge: {}", sdf_edge);

        try {
            tr::font::generate_sdf_image(input_file, output_file, sdf_padding, sdf_edge, sdf_scale);
        } catch(const std::runtime_error& e) {
            log_throw("SDF generation failed: {}", e.what());
        }
        std::exit(0);
    }

    if(args.is_subcommand_used("lines")) {
        const auto& output_file = lines_command.get<std::string>("output");
        const int thickness = lines_command.get<int>("--thickness");
        const float perturbation_chance = lines_command.get<float>("--perturbation-chance");
        const int amplitude = lines_command.get<int>("--amplitude");
        spdlog::info("Drawing lines to {}", output_file);

        image img;
        lines line;
        line.setThickness(thickness)
            .setPerturbationChance(perturbation_chance)
            .setAmplitude(amplitude);
        // line.drawLine(img, 100, 50, 650, 550);
        // line.drawLine(img, 100, 50, 100, 550);
        
        // line.plotLineWidth(img, 50, 50, 750, 550, thickness);
        // line.plotLineWidth(img, 50, 50, 50, 550, thickness);

        // line.setColor(0xff0000ffu);
        // line.drawQuadBezier(img, 100, 150, 250, 50, 400, 150);
        line.genTiles(img, 32, 32);

        img.write(output_file.c_str());
        std::exit(0);
    }
    
    if(args.is_subcommand_used("test")) {
        spdlog::info("Running tests.");
        ::testing::InitGoogleTest(&argc, argv);
        return RUN_ALL_TESTS();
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
    app.pushLayer<ui_layer>("ui_layer");
    app.pushLayer<debug_layer>("debug_layer", 1024, 128);

#ifdef NDEBUG
    try {
#endif // NDEBUG
        app.run();
#ifdef NDEBUG
    } catch(std::exception& e) {
        std::exit(1);
    }
#endif // NDEBUG

    return 0;
}

TEST(main_test, sanity_check)
{
    EXPECT_EQ(true, true);
}
