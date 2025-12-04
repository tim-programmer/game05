#include "application.h"
#include "spell_particles.h"
#include "spell_path.h"

std::unique_ptr<tr::particles::particle_system> CreateSpellParticleSystem(
    float scale,
    const rl::ability* ability,
    const rl::map_location& target,
    const rl::map_location& caster
)
{
    (void) ability;

    // XXX we will pull from the data files eventually for the particle system config.
    std::unique_ptr<tr::particles::particle_system> ps = std::make_unique<tr::particles::particle_system>(core::application::get().getGraphics(), 1000);

    // Basic setup for a spell particle system.
    auto emitter = std::make_unique<tr::particles::emitter>(ps.get());
    emitter->setEmitterShape(tr::particles::emitter::emitter_shape::sphere)
        .setEmissionRate(100.0f) // particles per second
        .setEmitterSpread(5.0f)
        .setEmitterRadius(0.5f)
        .setEmitterPosition(glm::vec3(0.0f, 0.0f, 0.0f))
        .setEmitterDimensions(glm::vec3(1.0f, 1.0f, 1.0f))
        .setEmitterLifeTime(0.0f);
    
    emitter->setParticleInitialSpeed(1.0f)
        .setParticleInitialSpeed(1.0f)
        .setParticleSize(glm::vec2(0.05f, 0.05f))
        .setParticleLifeTime(0.75f)
        .setParticleDirection(glm::vec3(1.0f, 0.0f, 0.0f))
        .setParticleNormal(glm::vec3(0.0f, 1.0f, 0.0f))
        .setParticleRadius(1.0f)
        .setParticlePathType(tr::particles::particle_path_type::PARTICLE_PATH_PATH);

    //ps->setLifeTime(1.0f);
//    scale = 1.0f;
    ps->setLifeTime(0.0f); // infinite lifetime for debugging
    ps->addEmitter(std::move(emitter));
    ps->addColorStop(glm::vec4(1.0f, 0.0f, 0.0f, 1.0f), 0.0f); // #ff0000
    ps->addColorStop(glm::vec4(1.0f, 0.5f, 0.0f, 1.0f), 0.5f); // #ff8000
    ps->addColorStop(glm::vec4(1.0f, 1.0f, 0.0f, 0.7f), 1.0f); // #ffff00
    ps->addColorStop(glm::vec4(1.0f, 1.0f, 0.0f, 0.0f), 1.0f);
    // Setup particle path for the spell.
    // XXXX
    const float tx = static_cast<float>(target.x - caster.x) * scale;
    const float ty = static_cast<float>(target.y - caster.y) * scale;
    auto spellPath = GenerateSpellPathSmooth(
        //glm::vec3(caster.x * scale, caster.y * scale, 0.0f),
        glm::vec3(0.0f, 0.0f, 0.0f),
        2.0f * scale,
        glm::vec3(0.0f, 0.0f, 1.0f),
        0.75f,
        50,
        glm::vec3(tx, ty, 0.0f),
        50
    );
    // auto spellPath = GenerateSpellPathSmooth(
    //     glm::vec3(caster.x * scale, caster.y * scale, 0.0f),
    //     2.0f * scale,
    //     glm::vec3(0.0f, 0.0f, 1.0f),
    //     0.75f,
    //     50,
    //     glm::vec3(target.x * scale, target.y * scale, 0.0f),
    //     50
    // );
    ps->setParticlePath(std::move(spellPath));
    return ps;
}

