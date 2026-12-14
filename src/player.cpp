#include <raylib.h>
#include <eecs.h>
#include <random>

#include "dcengine/player.h"
#include "dcengine/tags.h"
#include "dcengine/ui.h"
#include "dcengine/level.h"
#include "dcengine/game.h"
#include "dcengine/audio.h"

namespace
{
Sound step_sound()
{
    static Sound sound = LoadSound("res/audio/sfx/step_single_01.ogg");
    return sound;
}

void apply_player_movement(eecs::Registry& reg, eecs::EntityId eid,
                           vec3f& position, vec3f& direction,
                           float forward, float right, float turnRight, float up)
{
    // Strafing uses the facing from before the turn for this action.
    const vec3f rightDirection{-direction.z, direction.y, direction.x};
    if (turnRight != 0.f)
        direction = rightDirection * turnRight;

    if (up != 0.f)
        position.y += up;
    if (forward != 0.f)
        right = 0.f;
    if (forward == 0.f && right == 0.f)
        return;

    if (!eecs::has_comp(reg, eid, COMPID(Tag, ignoresCollision)))
    {
        const vec3f movement = direction * forward + right * rightDirection;
        const vec2i gridMovement(movement.x, movement.z);
        if (gridMovement.mag2() != 0)
        {
            if (check_collision_dir(reg, position, gridMovement) ||
                !check_floor(reg, position + movement) || check_occupancy(reg, position + movement))
                return;

            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_real_distribution<> dis(0.85, 1.15);
            const Sound sound = step_sound();
            SetSoundPitch(sound, dis(gen));
            PlaySound(sound);
            const vec2i gridPosition = pos_to_grid(position);
            position = vec3f(gridPosition.x, floorf(position.y + 0.5f), gridPosition.y);
        }
    }

    position += direction * forward;
    position += right * rightDirection;
    eecs::emit_event(reg, FNV1(player_moved), eecs::invalid_eid, eid);
}
}

void register_player(eecs::Registry& reg)
{
    step_sound();
    eecs::reg_system(reg, [&reg](eecs::EntityId eid, vec3f& position, vec3f& direction, Tag)
    {
        if (is_ui_blocks_input(reg))
            return;
        const float turnRight = (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_KP_7) ? -1.f : 0.f) +
                                (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_KP_9) ? 1.f  : 0.f);

        const float forward = (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_KP_8) ? 1.f : 0.f) +
                              (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_KP_5) || IsKeyPressed(KEY_KP_2) ? -1.f  : 0.f);
        const float right = (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_KP_4) ? -1.f : 0.f) +
                            (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_KP_6) ? 1.f  : 0.f);
        float up = 0.f;
        if (eecs::has_comp(reg, eid, COMPID(Tag, allowVerticalMove)))
            up = (IsKeyPressed(KEY_R) ? 1.f : 0.f) + (IsKeyPressed(KEY_F) ? -1.f : 0.f);

        apply_player_movement(reg, eid, position, direction, forward, right, turnRight, up);
    }, COMPID(vec3f, position), COMPID(vec3f, direction), COMPID(const Tag, player));
}

void move_player(eecs::Registry& reg, float forward, float right, float turnRight)
{
    if (is_ui_blocks_input(reg))
        return;

    eecs::query_entities(reg, [&](eecs::EntityId eid, vec3f& position, vec3f& direction, Tag)
    {
        apply_player_movement(reg, eid, position, direction, forward, right, turnRight, 0.f);
    }, COMPID(vec3f, position), COMPID(vec3f, direction), COMPID(const Tag, player));
}

