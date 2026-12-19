#pragma once

#include <eecs.h>
#include <raylib.h>

#include <span>
#include <vector>

namespace gui
{
// Maps GUI layout coordinates to a region of the window for drawing and hit testing.
struct View
{
    // Screen-space rectangle that limits drawing and hit testing.
    Rectangle clip;
    // Screen-pixel translation applied after scaling layout coordinates.
    Vector2 offset{};
    // Screen pixels per layout unit.
    float scale = 1.f;
};

// Draw visible GUI entities in a valid layout at the root's screen_position.
// The root defaults to (0, 0) without a screen_position.
void draw_tree(eecs::Registry& reg, eecs::EntityId root, const View& view);

// Draw valid layout roots in ascending gui_draw_order (default 0), then by entity ID.
void draw_roots(eecs::Registry& reg, const View& view);

// Return the frontmost visible, valid gui_modal root, or eecs::invalid_eid.
eecs::EntityId top_modal(eecs::Registry& reg);

// Route input in reverse draw order, stopping after the first modal root even on a miss.
// Events use eecs::invalid_eid as source. Return the target or eecs::invalid_eid on a miss.
eecs::EntityId click_roots(eecs::Registry& reg, const View& view, Vector2 point);

// Call once per frame. Emit exit and enter on target changes, then hover on the current target.
eecs::EntityId hover_roots(eecs::Registry& reg, const View& view, Vector2 point);

// Find the topmost visible GUI entity under a point in window pixels.
// The candidate overload searches only the supplied IDs. Return eecs::invalid_eid on a miss.
eecs::EntityId hit_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point);
eecs::EntityId hit_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                       std::span<const eecs::EntityId> candidates);

// Return all visible GUI entities under the point, front to back.
std::vector<eecs::EntityId> hit_all(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point);

// Find the topmost visible, clickable GUI entity with a nonempty gui_click_event.
// Emit its event with the supplied source and return its ID, or eecs::invalid_eid.
// The candidate overload searches only the supplied IDs.
eecs::EntityId click_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source);
eecs::EntityId click_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source, std::span<const eecs::EntityId> candidates);

eecs::EntityId hover_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source);
eecs::EntityId hover_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source, std::span<const eecs::EntityId> candidates);
}
