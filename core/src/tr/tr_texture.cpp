#include <map>
#include <string>

#include <glad/gl.h>
#include <spdlog/spdlog.h>

#include "lunasvg.h"

#include "stb_image.h"
#include "stb_rect_pack.h"

#include "core_util.h"
#include "tr_graphics_api.h"
#include "tr_texture.h"
#include "resource.h"

namespace tr
{

    // I'm in two minds of whether we should cache textures against filename.
    // Since we might(??) want to create a texture with different parameters but using the
    // same file.
    // using texture_map = std::map<std::string, texture_object>;

    // texture_map& texture_list()
    // {
    //     static texture_map tm;
    //     return tm;
    // }

    /**
     * @brief Construct a texture object from raw image data.
     *
     * @param impl The implementation of the texture object.
     * @param data The raw image data.
     * @param width The width of the texture.
     * @param height The height of the texture.
     * @param channels The number of channels in the texture.
     * @param dfmt The data format of the texture.
     *
     * If the texture fails to load, the program will exit with an error message.
     */
    texture_object::texture_object(impl_ptr impl, const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
        : m_pimpl(std::move(impl))
    {
        m_width  = width;
        m_height = height;
        const bool load_result = m_pimpl->load(data.data(), width, height, channels, dfmt);
        if(!load_result) {
            log_throw("Failed to create texture from memory.");
        }
    }

    /**
     * @brief Construct a texture object from raw image data.
     *
     * @param impl The implementation of the texture object.
     * @param data The raw image data.
     * @param width The width of the texture.
     * @param height The height of the texture.
     * @param channels The number of channels in the texture.
     * @param dfmt The data format of the texture.
     *
     * If the texture fails to load, the program will exit with an error message.
     */
    texture_object::texture_object(impl_ptr impl, size_t width, size_t height, size_t channels, tr::data_format dfmt)
        : m_pimpl(std::move(impl))
        , m_width(width)
        , m_height(height)
    {
        const bool result = m_pimpl->create(m_width, m_height, channels, dfmt);
        if(!result) {
            log_throw("Failed to create empty texture.");
        }
    }

    texture_object::texture_object(impl_ptr impl, std::string_view filename, bool inverted, bool use_rp)
        : m_pimpl(std::move(impl))
        , m_inverted(inverted)
    {
        bool load_result{ loadFromFile(filename, inverted, use_rp) };
        if(!load_result) {
            log_throw("Failed to load texture '{}'", filename);
        }
    }

    texture_object::texture_object(impl_ptr impl, const nlohmann::json& cfg)
        : m_pimpl(std::move(impl))
    {
        if(cfg.is_string()) {
            bool load_result{ loadFromFile(cfg.get<std::string>(), true) };
            if(!load_result) {
                log_throw("Failed to load texture from file '{}'", cfg.get<std::string>());
            }
        } else if(cfg.is_object()) {
            if(!cfg.contains("file") || !cfg["file"].is_string()) {
                log_throw("Texture 'file' field is not a string.");
            }
            const std::string filename = cfg["file"].get<std::string>();
            m_name = filename;
            // load file data
            auto data = resource::load_binary(filename);

            if (cfg.contains("invert") && cfg["invert"].is_boolean())
                m_inverted = cfg["invert"].get<bool>();
            else if (cfg.contains("inverted") && cfg["inverted"].is_boolean())
                m_inverted = cfg["inverted"].get<bool>();

            stbi_set_flip_vertically_on_load(m_inverted);

            int width = 0, height = 0, channel_cnt = 0;
            std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> img_data(
                stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &channel_cnt, 0),
                &stbi_image_free);
            if (!img_data)
                log_throw("Error processing image data for '{}'.", filename);

            m_width = static_cast<size_t>(width);
            m_height = static_cast<size_t>(height);

            m_pimpl->create(cfg, m_width, m_height, static_cast<size_t>(channel_cnt), img_data.get());
        } else {
            log_throw("Invalid texture configuration format. i.e. not string or object.");
        }
    }

    texture_object::texture_object(impl_ptr impl, const toml::value& cfg)
        : m_pimpl(std::move(impl))
    {
        if(cfg.is_string()) {
            bool load_result{ loadFromFile(cfg.as_string(), true) };
            if(!load_result) {
                log_throw("Failed to load texture from file '{}'", cfg.as_string());
            }
        } else if(cfg.is_table()) {
            if(!cfg.contains("file") || !cfg.at("file").is_string()) {
                log_throw("Texture 'file' field is not a string.");
            }
            const std::string filename = cfg.at("file").as_string();
            m_name = filename;
            // load file data
            auto data = resource::load_binary(filename);

            if (cfg.contains("invert") && cfg.at("invert").is_boolean())
                m_inverted = cfg.at("invert").as_boolean();
            else if (cfg.contains("inverted") && cfg.at("inverted").is_boolean())
                m_inverted = cfg.at("inverted").as_boolean();

            stbi_set_flip_vertically_on_load(m_inverted);

            int width = 0, height = 0, channel_cnt = 0;
            std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> img_data(
                stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &channel_cnt, 0),
                &stbi_image_free);
            if (!img_data)
                log_throw("Error processing image data for '{}'.", filename);

            m_width = static_cast<size_t>(width);
            m_height = static_cast<size_t>(height);

            m_pimpl->create(cfg, m_width, m_height, static_cast<size_t>(channel_cnt), img_data.get());
        } else {
            log_throw("Invalid texture configuration format. i.e. not string or object.");
        }
    }

    texture_object::~texture_object()
    {
    }

    void texture_object::bind(int bindoffset)
    {
        if(m_pimpl == nullptr) {
            log_throw("implementation was null in texture object.");
        }
        m_pimpl->bind(bindoffset);
    }

    bool texture_object::loadSvgFromMemory(const std::string& data, const std::string& stylesheet)
    {
        std::unique_ptr<lunasvg::Document> document = lunasvg::Document::loadFromData(data);
        if(!document) {
            log_throw("Failed to load SVG data");
        }
        if(!stylesheet.empty()) {
            document->applyStyleSheet(stylesheet);
        }
        // Render the SVG to a raster image
        lunasvg::Bitmap bitmap = document->renderToBitmap(m_width, m_height);

        // Load the bitmap data into the texture
        m_pimpl->update(m_width, m_height, bitmap.data());
        return true;
    }

    bool texture_object::loadSvgFromFile(std::string_view filename, std::string_view stylesheet_file)
    {
        m_name = filename;
        const auto data = resource::load(filename);

        // Load and parse the SVG file
        std::unique_ptr<lunasvg::Document> document = lunasvg::Document::loadFromData(data);
        if(!document) {
            log_throw("Failed to load SVG file: {}", filename);
        }

        if(!stylesheet_file.empty()) {
            auto ss_data = resource::load(stylesheet_file);
            document->applyStyleSheet(ss_data);
        }

        // Render the SVG to a raster image
        lunasvg::Bitmap bitmap = document->renderToBitmap(m_width, m_height);

        // Load the bitmap data into the texture
        // XXX fix data format
        m_pimpl->update(m_width, m_height, bitmap.data());
        return true;
    }

    bool texture_object::loadFromFile(std::string_view filename, bool inverted, bool use_rp)
    {
        m_name = filename;
        m_inverted = inverted;
        if(m_pimpl == nullptr) {
            log_throw("implementation was null in texture object.");
        }

        // load file data
        auto data = resource::load_binary(filename, use_rp);

        if(m_inverted) {
            stbi_set_flip_vertically_on_load(true);
        } else {
            stbi_set_flip_vertically_on_load(false);
        }

        int width, height, channel_cnt;
        // load and generate the texture
        stbi_uc* img_data = stbi_load_from_memory(data.data(), data.size(), &width, &height, &channel_cnt, 0);

        if(!img_data) {
            log_throw("Error processing image data.");
        }

        m_width  = static_cast<size_t>(width);
        m_height = static_cast<size_t>(height);
        bool load_result = m_pimpl->load(img_data, width, height, channel_cnt, data_format::UINT8);// XXX fixme the data format is incorrect.
        stbi_image_free(img_data);

        // Return success if texture loaded
        return load_result;
    }

    void texture_object::update(const void* img_data)
    {
        m_pimpl->update(m_width, m_height, img_data);
    }

    void texture_object::update(int width, int height, const std::vector<uint8_t>& img_data)
    {
        m_width = width;
        m_height = height;
        m_pimpl->update(m_width, m_height, img_data.data());
    }

    void texture_object::update(int width, int height, const void* img_data)
    {
        m_width = width;
        m_height = height;
        m_pimpl->update(m_width, m_height, img_data);
    }

    void texture_object::destroy()
    {
        if(m_pimpl == nullptr) {
            log_throw("implementation was null in texture object.");
        }
        
        m_pimpl->destroy();
        m_width = 0;
        m_height = 0;
    }

    std::any texture_object::bindpoint() const
    {
        return m_pimpl->bindpoint();
    }

    texture_atlas::texture_atlas(std::string_view name)
        : m_name(name)
    {
    }

    texture_atlas& texture_atlas::generateAtlas(graphics_api& gfx, size_t max_width, size_t max_height, tr::data_format format)
    {
        if(m_entries.empty()) {
            log_throw("No entries in texture atlas '{}'", m_name);
        }

        // Rough estimate of the packing size needed.
        size_t total_area{ 0 };
        for(const auto& entry : m_entries) {
            total_area += entry.width * entry.height;
        }
        size_t surface_n = 16;
        while((surface_n * surface_n) < total_area) {
            surface_n *= 2;
        }
        if(surface_n > max_width || surface_n > max_height) {
            log_throw("Texture atlas '{}' is too large ({}x{}) for the maximum size ({}x{})", m_name, surface_n, surface_n, max_width, max_height);
        }

        std::vector<stbrp_rect> rects;
        for(size_t n = 0; auto& entry : m_entries) {
            if(entry.width > max_width || entry.height > max_height) {
                log_throw("Texture '{}' is too large for the atlas '{}'", entry.name, m_name);
            }
            rects.emplace_back(stbrp_rect {
                .id = static_cast<stbrp_coord>(n),
                .w = static_cast<stbrp_coord>(entry.width),
                .h = static_cast<stbrp_coord>(entry.height),
                .x = 0,
                .y = 0,
                .was_packed = 0
            });

            ++n;
        }

        stbrp_context pack_context;
        memset(&pack_context, 0, sizeof(pack_context));
        const int num_nodes = surface_n; // this is what the docs recommend
        std::vector<stbrp_node> nodes(num_nodes);
        stbrp_init_target(&pack_context, surface_n, surface_n, nodes.data(), num_nodes);
        stbrp_setup_heuristic(&pack_context, STBRP_HEURISTIC_Skyline_BL_sortHeight);
        stbrp_pack_rects(&pack_context, rects.data(), rects.size());
        for(auto& r : rects) {
            if(!r.was_packed) {
                log_throw("Failed packing at {}x{}", surface_n, surface_n);
            }
        }
        spdlog::debug("Packed {} textures into {}x{} atlas '{}'", rects.size(), surface_n, surface_n, m_name);

        // Create the underlying texture object for the atlas.
        m_texture = gfx.createEmptyTexture(surface_n, surface_n, format);

        // Update sub-regions of the texture object.
        for(auto& r : rects) {
            const auto& entry = m_entries[r.id];
            spdlog::debug("Placing texture '{}' at {},{} ({}x{}) in atlas '{}'", entry.name, r.x, r.y, r.w, r.h, m_name);
            m_texture->update(r.x, r.y, r.w, r.h, entry.pixel_data);

            m_uvs[entry.name] = texture_coords{ 
                glm::ivec2{ static_cast<int>(r.w), static_cast<int>(r.h) },
                static_cast<float>(r.x) / static_cast<float>(surface_n), 
                static_cast<float>(r.y) / static_cast<float>(surface_n),
                static_cast<float>(r.x + r.w) / static_cast<float>(surface_n), 
                static_cast<float>(r.y + r.h) / static_cast<float>(surface_n)
            };
        }
        m_entries.clear();
        return *this;
    }

    texture_atlas& texture_atlas::addSvgFromFile(std::string_view name, std::string_view filename, size_t width, size_t height, std::string_view stylesheet)
    {
        const auto data = resource::load(filename);

        // Load and parse the SVG file
        std::unique_ptr<lunasvg::Document> document = lunasvg::Document::loadFromData(data);
        if(!document) {
            log_throw("Failed to load SVG file: {}", filename);
        }

        if(!stylesheet.empty()) {
            auto ss_data = resource::load(stylesheet);
            document->applyStyleSheet(ss_data);
        }

        // Render the SVG to a raster image
        lunasvg::Bitmap bitmap = document->renderToBitmap(width, height);

        m_entries.emplace_back(atlas_data{ std::string(name), width, height, width * 4, std::vector<uint8_t>(bitmap.data(), bitmap.data() + (width * height * 4)) });
        return *this;
    }

    texture_atlas& texture_atlas::addSvgFromString(std::string_view name, const std::string& data, size_t width, size_t height, const std::string& stylesheet)
    {
        std::unique_ptr<lunasvg::Document> document = lunasvg::Document::loadFromData(data);
        if(!document) {
            log_throw("Failed to load SVG data");
        }
        if(!stylesheet.empty()) {
            document->applyStyleSheet(stylesheet);
        }
        // Render the SVG to a raster image
        lunasvg::Bitmap bitmap = document->renderToBitmap(width, height);

        m_entries.emplace_back(atlas_data{ std::string(name), width, height, width * 4, std::vector<uint8_t>(bitmap.data(), bitmap.data() + (width * height * 4)) });
        return *this;
    }

    const texture_coords& texture_atlas::getUVs(std::string_view name) const
    {
        auto it = m_uvs.find(std::string(name));
        if(it == m_uvs.end()) {
            log_throw("Texture atlas '{}' has no entry for '{}'", m_name, name);
        }
        return it->second;
    }
}
