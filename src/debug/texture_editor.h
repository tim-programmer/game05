#pragma once

#include <functional>
#include <string>
#include <vector>

#include "imgui.h"
#include "tr/tr_texture.h"
#include "events.h"

namespace debug {

    using file_pair_list = std::vector<std::pair<std::string, std::string>>;
    using on_select_fn = std::function<void(const std::string&, const tr::texture_object_ptr&)>;

    struct cluster { int x; int y; int w; int h; };
    static inline bool operator==(const cluster& lhs, const cluster& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.w == rhs.w && lhs.h == rhs.h;
    }
    static inline int area(const cluster& c) {
        return c.w * c.h;
    }
    static inline bool operator<(const cluster& lhs, const cluster& rhs) {
        //return area(lhs) < area(rhs) || (lhs.x < rhs.x) || (lhs.x == rhs.x && lhs.y < rhs.y);
        return (lhs.x < rhs.x) 
            || (lhs.x == rhs.x && lhs.y < rhs.y) 
            || (lhs.x == rhs.x && lhs.y == rhs.y && lhs.w < rhs.w)
            || (lhs.x == rhs.x && lhs.y == rhs.y && lhs.w == rhs.w && lhs.h < rhs.h)
        ;
    }
    static inline auto operator<=>(const cluster& lhs, const cluster& rhs) {
        if(auto cmp = lhs.x <=> rhs.x; cmp != 0) {
            return cmp;
        }
        if(auto cmp = lhs.y <=> rhs.y; cmp != 0) {
            return cmp;
        }
        if(auto cmp = lhs.w <=> rhs.w; cmp != 0) {
            return cmp;
        }
        return lhs.h <=> rhs.h;
    }

    class texture_editor
    {
    public:
        texture_editor();
        ~texture_editor() = default;
        void init();
        void onRender();
        bool onEvent(const core::event& evt, bool swallowed);
        constexpr bool shown() const { return m_shown; }
        void setShown(bool en = true) { m_shown = en; }
        const std::string& getSelectedTexturePath();
        void setOnSelect(on_select_fn fn) { m_select_fn = fn; }
    private:
        void SelectImage();
        void SaveLoadDialog();
        void clusterSelector(int selected_texture);
        void animationSelector(int selected_texture);
        void saveToFile(const std::string& filename);
        void loadFromFile(const std::string& filename);
        
        bool m_shown{ false };
        bool m_was_saving{ false };
        file_pair_list m_filtered_files;
        int m_texture_selected{ -1 };
        tr::texture_object_ptr m_loaded_texture;
        bool m_use_regex{ false };
        bool m_match_path{ false };
        std::string m_filter_text;
        std::string m_selected_file;
        on_select_fn m_select_fn;

        std::array<int, 2> m_margins{ 0, 0 };
        std::array<int, 2> m_seperation{ 0, 0 };
        std::array<int, 2> m_region_size{ 0, 0 };
        // Stores the top-left texture-space coordinates (pixels) of the
        // currently selected region when a valid region size is set.
        // std::array<int, 2> m_selected_region_origin{ -1, -1 };
        // std::array<int, 2> m_region_coord{ -1, -1 };
        std::string m_region_name;
        // std::vector<Cluster> m_clusters; // in tile coordinates
        bool m_is_dragging{ false };
        std::pair<int,int> m_drag_start_tile{ -1, -1 };
        std::optional<cluster> m_active_drag_cluster;
        // std::pair<int, int> m_region_coord_pr;
        std::map<cluster, std::string> m_region_names;

        /// Set based on which tab (cluster/animations) is currently active
        bool m_cluster_editor_active{ true };

        // animation related variables.
        using cluster_list = std::vector<cluster>;
        struct animation_info
        {
            std::string name;
            bool looped{ false };
            float frame_duration{ 0.2f };
        };
        /// Name of the currently highlight animation.
        std::string m_animation_name;
        /// All of the currently defined animations, stored by name and
        /// a list of clusters.
        std::map<cluster_list, animation_info> m_animations;
        /// Active list of frames being edited (for current animation)
        cluster_list m_active_animation_frames;
        /// Speed to play animations, in frames per second.
        float m_playback_speed{ 5.0 };
        /// Whether the animation plays over and over in a loop.
        bool m_looped_animation{ false };
        std::array<int, 2> m_animation_origin{ 0, 0 };

        /// Set based on which tab (cluster/animations) is currently active
        bool m_animation_editor_active{ false };

        tr::texture_atlas_ptr m_icons;

        float m_texture_scale{ 0.0f };
        float m_dx{ 0.0f };
        float m_dy{ 0.0f };

        std::array<float, 4> m_texture_bkgnd_color{ 0 };
        std::array<float, 4> m_texture_active_color{ 0 };

        // Texture scaling helpers
        struct TextureScaleResult {
            ImVec2 desired_size;
            bool vertical_crop;
            float full_zoom_height;
        };
        struct UVWindow {
            ImVec2 uv0;
            ImVec2 uv1;
            float uv_width;
            float uv_height;
        };
        TextureScaleResult computeDesiredSize(const ImVec2& avail, float tex_w, float tex_h, float display_scale) const;
        UVWindow computeUVWindow(bool vertical_crop, float full_zoom_height, const ImVec2& desired_size) const;
        void updatePanOffsets(float uv_width, float uv_height);

        // Animation preview state
        float m_preview_accum{ 0.0f };
        int m_preview_index{ 0 };
        bool m_preview_playing{ true };
        bool m_preview_use_active{ true }; // true: preview active frames; false: preview a named animation
        std::string m_preview_selected_name; // when !m_preview_use_active, which named animation to preview
    };

} // namespace debug 