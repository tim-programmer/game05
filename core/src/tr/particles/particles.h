#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "tr_graphics_api.h"

namespace tr::particles {

    // Type of path a particle can follow
    // Explicitly set value so they are the same in the computer shader.
    enum particle_path_type
    {
        /// position incrementally updated based on velocity
        PARTICLE_PATH_DEFAULT   = 0,
        /// Along a line from start to end
        PARTICLE_PATH_LINE      = 1,
        /// Along a circle
        PARTICLE_PATH_CIRCLE    = 2,
        /// Along a spline
        PARTICLE_PATH_SPLINE    = 3,
        /// Along a bezier curve
        PARTICLE_PATH_BEZIER    = 4,
        /// Around a sphere
        PARTICLE_PATH_SPHERE    = 5,
        /// Along a mesh
        PARTICLE_PATH_MESH      = 6,
        // Along a pre-defined path
        PARTICLE_PATH_PATH      = 7,
    };

    struct particle_instance
    {
        glm::vec3 position;
        glm::vec4 color;
        glm::vec2 size;
    };

    struct particle
    {
        /// Initial position
        glm::vec3 initial_position{ 0.0f, 0.0f, 0.0f };
        /// Radius of path for circle/sphere paths
        float radius{ 1.0f };
        /// Position 
        glm::vec3 position{ 0.0f, 0.0f, 0.0f };
        /// Velocity
        glm::vec3 velocity{ 0.0f, 1.0f, 0.0f };
        /// Color
        glm::vec4 color{ 255, 255, 255, 255 };
        /// Age of the particle.
        float age{ 0.0f };
        /// Total life time of the particle. Dead when age >= life_time.
        float life_time{ 1.0f };
        // Path following parameters
        float path_progress{ 0.0f };
        /// Type of path to follow
        int path_type{ 0 }; // 0 = Line, 1 = Circle, 2 = Spline, etc.
        /// Speed of the particle along its path
        float speed{ 1.0f };
        /// Size of the particle
        glm::vec2 size{ 0.1f };
        /// Normal vector of the particle's path
        glm::vec3 normal{ 0.0f, 1.0f, 0.0f };
    };

    struct color_stop
    {
        color_stop() = default;
        color_stop(const glm::vec4& c, float t) : color(c), time(t) { }
        glm::vec4 color;
        float time;
    };

    class particle_system;

    class emitter
    {
    public:
        enum class emitter_shape { point, sphere, circle, line, box, mesh };
        explicit emitter(particle_system* parent) : m_parent(parent) { }
        ~emitter() = default;
        emitter& setEmitterShape(emitter_shape s) { m_shape = s; return *this; }
        emitter& setEmissionRate(float r) { m_rate = r; return *this; }
        emitter& setEmitterSpread(float a) { m_spread_angle = a; return *this; }
        emitter& setEmitterRadius(float r) { m_radius = r; return *this; }
        emitter& setEmitterPosition(const glm::vec3& pos) { m_position = pos; return *this; }
        emitter& setEmitterDimensions(const glm::vec3& dim) { m_dimensions = dim; return *this; }
        emitter& setEmitterLifeTime(float t) { m_time_to_live = t; return *this;}

        emitter_shape& emitterShape() { return m_shape; }
        float& emissionRate() { return m_rate; }
        float& emitterSpread() { return m_spread_angle; }
        float& emitterRadius() { return m_radius; }
        glm::vec3& emitterPosition() { return m_position; }
        glm::vec3& emitterDimensions() { return m_dimensions; }

        emitter& setParticlePathType(particle_path_type type) { m_particle_path_type = type; return *this; }
        emitter& setParticleLifeTime(float t) { m_particle_life_time = t; return *this; }
        emitter& setParticleInitialSpeed(float s) { m_particle_initial_speed = s; return *this; }
        emitter& setParticleSize(const glm::vec2& s) { m_particle_size = s; return *this; }
        emitter& setParticleDirection(const glm::vec3& dir) { m_particle_direction = dir; return *this; }
        emitter& setParticleNormal(const glm::vec3& norm) { m_particle_normal = norm; return *this; }
        emitter& setParticleRadius(float r) { m_particle_radius = r; return *this; }

        glm::vec3& particleDirection() { return m_particle_direction; }
        particle_path_type& particlePathType() { return m_particle_path_type; }
        float& particleLifeTime() { return m_particle_life_time; }
        auto& particleSize() { return m_particle_size; }
        float& particleInitialSpeed() { return m_particle_initial_speed; }
        glm::vec3& particleNormal() { return m_particle_normal; }
        float& particleRadius() { return m_particle_radius; }

        void onUpdate(float delta_time);
        void reset();
    private:
        /// Calculate initial position of emitted particle based on emitter shape.
        glm::vec3 calculateParticleInitialPosition();
        /// Disable default constructor
        emitter() = delete;
        /// Shape of the emitter, i.e. what volume does the emitter emit from.
        emitter_shape m_shape{ emitter_shape::point };
        /// Emission rate in particles per second.
        float m_rate{ 10.0f }; // particles per second
        /// Spread angle for initial velocity direction
        float m_spread_angle{ 0.0f }; // in degrees
        /// Radius (for sphere and circle emitters)
        float m_radius{ 1.0f };
        /// Time to live for the emitter itself. 0 = infinite.
        float m_time_to_live{ 0.0f };
        /// Time currently lived for the emitter itself.
        float m_life{ 0.0f };
        /// @brief Accumulated time since last emission. Used to handle fractional particles per frame.
        float m_accumulated_time{ 0.0f };
        /// @brief Position of the emitter.
        glm::vec3 m_position{ 0.0f, 0.0f, 0.0f };
        /// @brief Dimensions of the emitter (for box shape).
        glm::vec3 m_dimensions{ 1.0f, 1.0f, 1.0f };

        /// Particle related parameters begin here.
        /// Type of path particles emitted from this emitter will follow.  Default is a linear path based on velocity.
        particle_path_type m_particle_path_type{ PARTICLE_PATH_DEFAULT };
        /// Initial speed of emitted particles.
        float m_particle_initial_speed{ 1.0f };
        /// Initial size of emitted particles.
        glm::vec2 m_particle_size{ 0.1f, 0.1f };
        /// @brief Lifetime of particles emitted from this emitter.
        float m_particle_life_time{ 1.0f };
        /// @brief Direction vector for the emitter. Particles are emitted along this direction.
        glm::vec3 m_particle_direction{ 0.0f, 1.0f, 0.0f };
        /// @brief Orientation of the particle.
        glm::vec3 m_particle_normal{ 0.0f, 1.0f, 0.0f };
        /// @brief Radius of the circule/sphere path for emitted particles.
        float m_particle_radius{ 1.0f };

        /// Parent particle system. Must not be null as we create particles into it.
        particle_system* m_parent{ nullptr };
    };

    using emitter_ptr = std::unique_ptr<emitter>;

    class influencer
    {
    public:
        enum class type { none, gravity, wind, turbulence, attraction, repulsion, flock, scale };
        explicit influencer(type t) : m_type(t) { }
        influencer() = default;
        ~influencer() = default;
        void apply(particle& p, float delta_time);
    private:
        type m_type{ type::none };
    };

    class particle_system
    {
    public:
        particle_system(graphics_api& gfx, size_t max_particles = 1000);
        particle_system(graphics_api& gfx, nlohmann::json config);
        ~particle_system() = default;

        /// Update and run the particle system for a frame.
        void onUpdate(float delta_time);
        void onRender() const;

        /// Helper to run update before the main application update loop.
        void preRun(float delta) { onUpdate(delta); }
        void reset();
        bool isStopped() const { return m_life_time > 0 && m_age >= m_life_time; }
        bool isFinished() const { return isStopped(); }

        void setMaxParticles(size_t max_particles) { m_max_particles = max_particles; }
        void clearColorStops() { m_color_stops.clear(); }
        auto getColorStops() const { return m_color_stops; }
        void updateColorStop(size_t ndx, const glm::vec4& color, float time) {
            if(ndx < m_color_stops.size()) {
                m_color_stops[ndx].color = color;
                m_color_stops[ndx].time = time;
            }
        }
        void addColorStop(const glm::vec4& color, float time);
        void setLifeTime(float life_time) { m_life_time = life_time; }
        constexpr float getLifeTime() const { return m_life_time; }
        constexpr size_t getParticleCount() const { return m_particles.size(); }
        void setProjection(const glm::mat4& proj) noexcept;
        void setView(const glm::mat4& view) noexcept;

        glm::vec4 getColor(float ratio) const;

        void addEmitter(emitter_ptr&& emitter) { m_emitters.emplace_back(std::move(emitter)); }
        void addParticle(const particle& p) { if(m_particles.size() < m_max_particles) { m_particles.emplace_back(p); } }

        const std::vector<emitter_ptr>& getEmitters() const { return m_emitters; }
        const std::vector<influencer>& getInfluencers() const { return m_influencers; }

        std::vector<emitter_ptr>& getEmitters() { return m_emitters; }
        std::vector<influencer>& getInfluencers() { return m_influencers; }

        void setParticlePath(std::vector<glm::vec3>&& path) { m_particle_path = std::move(path); }
        void setParticlePath(const std::vector<glm::vec3>& path) { m_particle_path = path; }
        auto& particlePath() { return m_particle_path; }

        float& lifeTime() { return m_life_time; }
        size_t& maxParticles() { return m_max_particles; }

        void enablePremultipliedAlpha(bool en = true) { m_premultiply_alpha = en; }

        // XXX each emitter should have it's own texture?
        void setTexture(tr::texture_object_ptr tex) { m_texture = tex; }
    private:
        glm::vec3 getLinePosition(float t) {
            return glm::mix(m_line_start, m_line_end, t);
        }

        glm::vec3 getCirclePosition(float radius, float t, const glm::vec3& n) {
            const float angle = t * M_PI * 2.0f; // Full circle

            const glm::vec3 normal = glm::normalize(n);

            // Pick a helper vector (not parallel to normal)
            const glm::vec3 helper = std::abs(normal.x) < 0.99f ? glm::vec3(1,0,0) : glm::vec3(0,1,0);

            // First tangent
            const glm::vec3 u = glm::normalize(glm::cross(normal, helper));
            // Second tangent, orthogonal to both
            const glm::vec3 v = glm::normalize(glm::cross(normal, u));
            return radius * (std::cos(angle) * u + std::sin(angle) * v);
        }

        glm::vec3 getSplinePosition(float t) {
            // Simple Catmull-Rom interpolation
            float t2 = t * t;
            float t3 = t2 * t;
            return 0.5f * (
                (2.0f * m_spline_points[1]) +
                (-m_spline_points[0] + m_spline_points[2]) * t +
                (2.0f * m_spline_points[0] - 5.0f * m_spline_points[1] + 4.0f * m_spline_points[2] - m_spline_points[3]) * t2 +
                (-m_spline_points[0] + 3.0f * m_spline_points[1] - 3.0f * m_spline_points[2] + m_spline_points[3]) * t3
            );
        }

        glm::vec3 getBezierPosition(float t) {
            float u = 1.0f - t;
            return u * u * u * m_spline_points[0] +
                   3 * u * u * t * m_spline_points[1] +
                   3 * u * t * t * m_spline_points[2] +
                   t * t * t * m_spline_points[3];
        }

        glm::vec3 getSpherePosition(float t) {
            // XXX if we have a direction vector should we use that to make the radius vary?
            float theta = t * M_PI; // polar angle
            float phi = t * 2.0f * M_PI; // azimuthal angle
            float x = m_circle_center.x + m_circle_radius * std::sin(theta) * std::cos(phi);
            float y = m_circle_center.y + m_circle_radius * std::sin(theta) * std::sin(phi);
            float z = m_circle_center.z + m_circle_radius * std::cos(theta);
            return glm::vec3(x, y, z);
        }

        glm::vec3 getMeshPosition(float t) {
            (void) t;
            // Placeholder: return origin for now
            return glm::vec3(0.0f);
        }

        glm::vec3 getPathPosition(float t) {
            if(m_particle_path.empty()) {
                return glm::vec3(0.0f);
            }
            size_t segment_count = m_particle_path.size() - 1;
            float scaled_t = t * segment_count;
            size_t index = static_cast<size_t>(scaled_t);
            if(index >= segment_count) {
                return m_particle_path.back();
            }
            float local_t = scaled_t - index;
            return glm::mix(m_particle_path[index], m_particle_path[index + 1], local_t);
        }

        graphics_api& m_gfx;

        size_t m_max_particles{ 100 };
        std::vector<emitter_ptr> m_emitters;
        std::vector<particle> m_particles;
        std::vector<influencer> m_influencers;

        // Age of the particle system.
        float m_age{ 0.0f };
        // Life time of the particle system.
        float m_life_time{ 5.0f };
        std::vector<color_stop> m_color_stops;

        // Line path
        glm::vec3 m_line_start{ -0.5f, 0.0f, 0.0f };
        glm::vec3 m_line_end{ 0.5f, 0.0f, 0.0f };

        // Circle path
        glm::vec3 m_circle_center{ 0.0f, 0.0f, 0.0f };
        float m_circle_radius{ 1.0f };

        // Spline path (example: 4 control points)
        glm::vec3 m_spline_points[4]{
            glm::vec3(-1.0f, 0.0f, 0.0f),
            glm::vec3(-0.5f, 1.0f, 0.0f),
            glm::vec3(0.5f, -1.0f, 0.0f),
            glm::vec3(1.0f, 0.0f, 0.0f)
        };

        std::vector<glm::vec3> m_particle_path;

        // Rendering data.
        glm::mat4 m_view_matrix{ 1.0f };
        glm::mat4 m_projection_matrix{ 1.0f };
        glm::vec2 m_particle_size{ 0.05f, 0.05f };
        texture_object_ptr m_texture;

        // XXX should make a shared pool of vertex objects, so that we re-use them rather than re-creating.
        vertex_object m_vtx;

        shader_ptr m_shader;
        std::any m_shader_view_id;
        std::any m_shader_projection_id;
        std::any m_shader_texture_id;

        // XXX don't like this duplication of particle data. But the vertex object needs tightly packed data.
        // We can optimize later. and SSBO would be better, but not offered everywhere.
        std::vector<particle_instance> m_instance_data;

        //bool m_have_ssbo{ false };

        static vertex_object_pool s_vertex_object_pool;

        /// Whether to pre-multiple the color value by alpha.
        bool m_premultiply_alpha{ false };
    };

}