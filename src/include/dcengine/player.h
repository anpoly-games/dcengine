#pragma once

void register_player(eecs::Registry& reg);
// Apply a player action. Use -1, 0, or 1 for each axis and quarter-turn.
void move_player(eecs::Registry& reg, float forward, float right, float turnRight);
eecs::EntityId create_player(eecs::Registry& reg, float x = 0.f, float z = 0.f, float rot = 0.f);

