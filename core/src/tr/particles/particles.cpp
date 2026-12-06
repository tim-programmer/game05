#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include "particles.h"

#include "core_util.h"

namespace {
    static std::mt19937& get_random_engine()
    {
        static std::mt19937 mt{ std::random_device{}() };
        return mt;
    }

    float RandFloat(float min = 0.0f, float max = 1.0f)
    {
        if (min > max)
            std::swap(min, max);
        std::uniform_real_distribution<float> r_uniform{ min, max };
        return r_uniform(get_random_engine());
    }

    glm::vec3 RandSpherical(float radius)
    {
        const float phi = RandFloat(0, 2.0f * glm::pi<float>());
        const float costheta = RandFloat(-1.0f, 1.0f);
        const float u = RandFloat(0.0f, 1.0f);
 
        const float theta = std::acosf(costheta);
        const float r = radius * std::cbrtf(u);
        const float x = r * std::sinf(theta) * std::cosf(phi);
        const float y = r * std::sinf(theta) * std::sinf(phi);
        const float z = r * std::cosf(theta);
        return glm::vec3(x, y, z);
    }
}

namespace tr::particles {
    struct vertex_particle
    {
        glm::vec3 position;
        glm::vec2 texcoord;
    };

    particle_system::particle_system(graphics_api& gfx, size_t max_particles)
        : m_gfx(gfx)
        , m_max_particles(max_particles)
        , m_vtx(gfx.createVertexObject())
        , m_shader(gfx.getShader("particles"))
        , m_shader_view_id(m_shader->getUniformId("viewMatrix"))
        , m_shader_projection_id(m_shader->getUniformId("projectionMatrix"))
        , m_shader_texture_id(m_shader->getUniformId("uTexture"))
        // N.B. the following line is too openGL specific for now.
        // , m_have_ssbo(gfx.haveExtension("GL_ARB_shader_storage_buffer_object"))
    {
        bool texture_invert = true;

        tr::vertex_format_list_t vertex_fmt{
            // attribute 0 is the per-vertex positions.
            tr::vertex_format{ "glm::vec3", 0, 3, tr::data_format::FLOAT32, offsetof(vertex_particle, position) },
            tr::vertex_format{ "glm::vec2", 1, 2, tr::data_format::FLOAT32, offsetof(vertex_particle, texcoord) },
        };
        // these are per-instance variables.
        tr::vertex_format_list_t vertex_inst_fmt{
            // attribute 2 is the instance model
            tr::vertex_format{ "particle_instance:position", 2, 3, tr::data_format::FLOAT32, offsetof(particle_instance, position) },
            // atribute 3 is per instance color
            tr::vertex_format{ "particle_instance:color",    3, 4, tr::data_format::FLOAT32, offsetof(particle_instance, color)    },
            // atribute 4 is per instance size
            tr::vertex_format{ "particle_instance:size",     4, 2, tr::data_format::FLOAT32, offsetof(particle_instance, size)     },
        };
        vertex_inst_fmt[0].m_divisor = 1;
        vertex_inst_fmt[1].m_divisor = 1;
        vertex_inst_fmt[2].m_divisor = 1;

        m_vtx.add<vertex_particle>(vertex_fmt);
        m_vtx.add<particle_instance>(vertex_inst_fmt);
        // not indexed.
        m_vtx.build(false);

        // const float verticies[] = {
        //     -1.0f,  1.0f, 0.0f, texture_invert ? 0.f : 1.0f,
        //     -1.0f, -1.0f, 0.0f, texture_invert ? 1.f : 0.0f,
        //      1.0f,  1.0f, 0.0f, texture_invert ? 0.f : 1.0f,
        //      1.0f, -1.0f, 0.0f, texture_invert ? 1.f : 0.0f,
        // };
        std::vector<vertex_particle> verticies = {
            { glm::vec3(-1.0f,  1.0f, 0.0f), glm::vec2(0.f, texture_invert ? 0.f : 1.0f) },
            { glm::vec3( 1.0f, -1.0f, 0.0f), glm::vec2(1.f, texture_invert ? 1.f : 0.0f) },
            { glm::vec3(-1.0f, -1.0f, 0.0f), glm::vec2(0.f, texture_invert ? 1.f : 0.0f) },

            { glm::vec3(-1.0f,  1.0f, 0.0f), glm::vec2(0.f, texture_invert ? 0.f : 1.0f) },
            { glm::vec3( 1.0f, -1.0f, 0.0f), glm::vec2(1.f, texture_invert ? 1.f : 0.0f) },
            { glm::vec3( 1.0f,  1.0f, 0.0f), glm::vec2(1.f, texture_invert ? 0.f : 1.0f) },
        };
        m_vtx.update<vertex_particle>(0, verticies);
        m_vtx.setPrimitive(tr::primitive::triangles);

        m_shader->apply();
        m_shader->setUniform(m_shader_view_id, m_view_matrix, sizeof(m_view_matrix));
        m_shader->setUniform(m_shader_projection_id, m_projection_matrix, sizeof(m_projection_matrix));

        // Additive blending
        color_target_description ct_desc;
        ct_desc.m_blend_enabled = true;
        ct_desc.m_src_color_blend_factor = blend_factor::src_alpha;
        ct_desc.m_dst_color_blend_factor = blend_factor::one;
        ct_desc.m_color_blend_op = blend_op::add;
        ct_desc.m_src_alpha_blend_factor = blend_factor::src_alpha;
        ct_desc.m_dst_alpha_blend_factor = blend_factor::one;
        ct_desc.m_alpha_blend_op = blend_op::add;
        m_shader->setColorTarget(gfx.createColorTarget(ct_desc));

        m_texture = gfx.createTexture("textures/masks for particles/masks for particles transparent/50.png");
    }

    particle_system::particle_system(graphics_api& gfx, nlohmann::json /*config*/)
        : m_gfx(gfx)
        , m_vtx(gfx.createVertexObject())
    {
        // if(config.contains("texture")) {
        //     m_texture = tr::texture_object::create_from_file(config["texture"].get<std::string>());
        // }
    }

    void particle_system::setProjection(const glm::mat4& proj)
    {
        if (!m_shader)
            return;
        m_shader->apply();
        m_projection_matrix = proj;
        m_shader->setUniform(m_shader_projection_id, m_projection_matrix, sizeof(m_projection_matrix));
    }

    void particle_system::setView(const glm::mat4& view)
    {
        if (!m_shader)
            return;
        m_shader->apply();
        m_view_matrix = view;
        m_shader->setUniform(m_shader_view_id, m_view_matrix, sizeof(m_view_matrix));
    }

    void particle_system::onUpdate(float delta_time)
    {
        // Update particles
        m_instance_data.clear();
        for (auto& p : m_particles) {
            p.age += delta_time;
            if (p.life_time <= 0.0f || p.age >= p.life_time)
                continue;
            p.path_progress = p.age / p.life_time;
            switch (p.path_type) {
            case PARTICLE_PATH_DEFAULT:
                p.position += p.velocity * delta_time;
                break;
            case PARTICLE_PATH_LINE:
                p.position = p.initial_position + getLinePosition(p.path_progress * p.speed);
                break;
            case PARTICLE_PATH_CIRCLE:
                p.position = p.initial_position + getCirclePosition(p.radius, p.path_progress * p.speed, p.normal);
                break;
            case PARTICLE_PATH_SPLINE:
                p.position = p.initial_position + getSplinePosition(p.path_progress * p.speed);
                break;
            case PARTICLE_PATH_BEZIER:
                p.position = p.initial_position + getBezierPosition(p.path_progress * p.speed);
                break;
            case PARTICLE_PATH_SPHERE:
                p.position = p.initial_position + getSpherePosition(p.path_progress * p.speed);
                break;
            case PARTICLE_PATH_MESH:
                p.position = p.initial_position + getMeshPosition(p.path_progress * p.speed);
                break;
            case PARTICLE_PATH_PATH:
                p.position = p.initial_position + getPathPosition(p.path_progress * p.speed);
                break;
            default:
                break;
            }
            // apply color stops over life
            p.color = getColor(p.path_progress);
            if (m_premultiply_alpha) {
                p.color.r *= p.color.a;
                p.color.g *= p.color.a;
                p.color.b *= p.color.a;
            }
            m_instance_data.emplace_back(particle_instance{ p.position, p.color, p.size });
        }

        // Stop running emitter if lifetime exceeded.
        m_age += delta_time;
        if (core::are_equal(m_life_time, 0.0f) || m_age < m_life_time) {
            for (auto& emitter : m_emitters)
                emitter->onUpdate(delta_time);
        }

        // Remove dead particles
        m_particles.erase(
            std::remove_if(
                m_particles.begin(),
                m_particles.end(),
                [](const particle& p) { return p.life_time <= 0.0f || p.age >= p.life_time; }
            ),
            m_particles.end()
        );

        // Update vertex buffer with particle data
        if (!m_instance_data.empty())
            m_vtx.update(1, m_instance_data);
    }

    void particle_system::onRender() const
    {
        if (!m_shader)
            log_throw("No shader set for particle system.");
        if (!m_texture || m_instance_data.empty())
            return;

        const GLboolean prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
        GLboolean prevDepthMask = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &prevDepthMask);
        const GLboolean prevBlend = glIsEnabled(GL_BLEND);
        GLint prevBlendSrcRgb = GL_SRC_ALPHA;
        GLint prevBlendDstRgb = GL_ONE_MINUS_SRC_ALPHA;
        GLint prevBlendSrcAlpha = GL_SRC_ALPHA;
        GLint prevBlendDstAlpha = GL_ONE_MINUS_SRC_ALPHA;
        GLint prevBlendEqRgb = GL_FUNC_ADD;
        GLint prevBlendEqAlpha = GL_FUNC_ADD;
        glGetIntegerv(GL_BLEND_SRC_RGB, &prevBlendSrcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB, &prevBlendDstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &prevBlendSrcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &prevBlendDstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB, &prevBlendEqRgb);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &prevBlendEqAlpha);

        m_gfx.enableDepthTesting(false);

        m_shader->apply();
        m_shader->setUniform(m_shader_texture_id, m_texture);
        m_vtx.bind();
        m_texture->bind();
        m_vtx.draw(m_instance_data.size(), 6);

        if (prevDepthTest)
            glEnable(GL_DEPTH_TEST);
        else
            glDisable(GL_DEPTH_TEST);
        glDepthMask(prevDepthMask);
        if (prevBlend)
            glEnable(GL_BLEND);
        else
            glDisable(GL_BLEND);
        glBlendFuncSeparate(prevBlendSrcRgb, prevBlendDstRgb, prevBlendSrcAlpha, prevBlendDstAlpha);
        glBlendEquationSeparate(prevBlendEqRgb, prevBlendEqAlpha);
    }

    void particle_system::reset()
    {
        m_age = 0.0f;
        m_instance_data.clear();
        m_particles.clear(); 
        for(auto& emitter : m_emitters) {
            emitter->reset();
        }
    }


    /** Get the color of the particle system at a given life ratio. 
     *  @param ratio A value between 0.0 and 1.0 representing the life ratio of the particle.
     *  @return The interpolated color at the given ratio.
     */
    glm::vec4 particle_system::getColor(float ratio) const
    {
        if (m_color_stops.empty()) {
            return glm::vec4(1.0f);
        }

        // If only one color stop, or ratio is exactly at the ends, return those colors
        if(m_color_stops.size() == 1 || ratio <= 0.0f) {
            return m_color_stops.front().color;
        } else if(ratio >= 1.0f) {
            return m_color_stops.back().color;
        }

        // Find the two color stops that correspond to the given ratio
        const color_stop* start{ nullptr };
        const color_stop* end{ nullptr };

        for (auto& stop : m_color_stops) {
            if(stop.time <= ratio) {
                start = &stop;
            }
            if(stop.time >= ratio && end == nullptr) {
                end = &stop;
            }
        }

        // Interpolate between the two color stops
        if (start && (!end || end->time - start->time <= 0.0f))
            return start->color;
        if (!start && end)
            return end->color;
        if (!start || !end)
            return m_color_stops.front().color;
        const float t = (ratio - start->time) / (end->time - start->time);
        return glm::mix(start->color, end->color, t);
    }

    void particle_system::updateColorStop(size_t ndx, const glm::vec4& color, float time)
    {
        if (ndx >= m_color_stops.size())
            return;
        m_color_stops[ndx].color = color;
        m_color_stops[ndx].time = time;
        std::stable_sort(
            m_color_stops.begin(),
            m_color_stops.end(),
            [](const color_stop& a, const color_stop& b) {
                return a.time < b.time;
            }
        );
    }

    void particle_system::addColorStop(const glm::vec4& color, float time) 
    {
        if(time < 0.0f || time > 1.0f) {
            log_throw("Color stop time must be between 0.0 and 1.0, {}", time);
        }
        m_color_stops.emplace_back(color_stop{ color, time });
        std::stable_sort(
            m_color_stops.begin(),
            m_color_stops.end(),
            [](const color_stop& a, const color_stop& b) {
                return a.time < b.time;
            }
        );
    }

    glm::vec3 emitter::calculateParticleInitialPosition()
    {
        switch(m_shape) {
            case emitter_shape::point:
                return m_position;
            case emitter_shape::sphere:
                return m_position + RandSpherical(m_radius);
            case emitter_shape::circle: {
                const float angle = RandFloat(0.0f, 2.0f * glm::pi<float>());
                const float x = m_radius * std::cosf(angle);
                const float y = m_radius * std::sinf(angle);
                // need to orient circle in emitter direction
                const glm::vec3 forward = glm::length(m_particle_direction) > 0.0f
                    ? glm::normalize(m_particle_direction)
                    : glm::vec3(0.0f, 1.0f, 0.0f);
                glm::vec3 crossVec = glm::cross(forward, m_particle_normal);
                if (glm::length(crossVec) < 1e-4f) {
                    const glm::vec3 fallback = std::abs(forward.x) < 0.99f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                    crossVec = glm::cross(forward, fallback);
                }
                const glm::vec3 right = glm::normalize(crossVec);
                const glm::vec3 up = glm::cross(right, forward);
                return m_position + (x * right + y * up);
            }
            case emitter_shape::line: {
                const float t = RandFloat(0.0f, 1.0f);
                return m_position + glm::vec3(t * m_dimensions.x, 0.0f, 0.0f);
            }
            case emitter_shape::box: {
                const float x = RandFloat(-m_dimensions.x / 2.0f, m_dimensions.x / 2.0f);
                const float y = RandFloat(-m_dimensions.y / 2.0f, m_dimensions.y / 2.0f);
                const float z = RandFloat(-m_dimensions.z / 2.0f, m_dimensions.z / 2.0f);
                return m_position + glm::vec3(x, y, z);
            }
            case emitter_shape::mesh:
                // Placeholder: emit from origin for now.
                return m_position;
            default:
                log_throw("Unknown emitter shape.");
        }
        return m_position; // should not reach here
    }

    void emitter::onUpdate(float delta_time)
    {
        m_life += delta_time;
        if(m_life < m_time_to_live || core::are_equal(m_time_to_live, 0.0f)) {
            // static float acc_time{ 0.0f };
            // acc_time += delta_time;

            // accumulate time for fractional particles
            m_accumulated_time += m_rate * delta_time;
            if(m_accumulated_time >= 1.0f) {
                float integral_part;
                m_accumulated_time = std::modf(m_accumulated_time, &integral_part);

                const size_t particles_to_emit = static_cast<size_t>(integral_part);

                if (m_spread_angle < 0.0f)
                    m_spread_angle = 0.0f;

                const glm::vec3 normal = glm::length(m_particle_normal) > 0.0f
                    ? glm::normalize(m_particle_normal)
                    : glm::vec3(0.0f, 1.0f, 0.0f);

                for (size_t i = 0; i < particles_to_emit; ++i) {
                    const glm::vec3 pos = calculateParticleInitialPosition();
                    glm::vec3 dir = m_particle_direction;
                    if (m_spread_angle > 0.0f) {
                        const float spread = m_spread_angle / 100.0f;
                        dir += glm::vec3(
                            RandFloat(-spread, spread),
                            RandFloat(-spread, spread),
                            RandFloat(-spread, spread)
                        );
                    }
                    if (glm::length(dir) > 0.0f)
                        dir = glm::normalize(dir);

                    m_parent->addParticle(particle{
                        .initial_position = pos,
                        .radius = m_particle_radius,
                        .position = pos,
                        .velocity = dir * m_particle_initial_speed,
                        .color = m_parent->getColor(0.0f),
                        .life_time = m_particle_life_time,
                        .path_type = m_particle_path_type,
                        .speed = m_particle_initial_speed,
                        .size = m_particle_size,
                        .normal = normal,
                    });
                }
            }
        }
    }

    void emitter::reset()
    {
        m_life = 0.0f;
        m_accumulated_time = 0.0f;
    }

    void influencer::apply(particle& p, float delta_time)
    {
        (void) p;
        (void) delta_time;
        switch(m_type) {
            case type::none:
                break;
            case type::gravity:
                // Apply gravity
                p.velocity += glm::vec3(0.0f, -9.81f, 0.0f) * delta_time;
                break;
            case type::wind:
                // Apply wind (example: constant wind in +X direction)
                p.velocity += glm::vec3(5.0f, 0.0f, 0.0f) * delta_time;
                break;
            case type::turbulence:
                // Apply turbulence (random small changes)
                p.velocity += glm::vec3(
                    RandFloat() * 2.0f - 1.0f,
                    RandFloat() * 2.0f - 1.0f,
                    RandFloat() * 2.0f - 1.0f
                ) * delta_time;
                break;
            case type::attraction:
                // Placeholder for attraction logic
                break;
            case type::repulsion:
                // Placeholder for repulsion logic
                break;
            case type::flock:
                // Placeholder for flocking behavior
                break;
            case type::scale:
                // Placeholder for scaling behavior
                break;
        }
    }
}