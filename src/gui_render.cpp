#include <dcengine/gui_render.h>
#include "gui_text.h"

#include <dcengine/math.h>
#include <dcengine/tags.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace gui
{
namespace
{
bool has_area(Rectangle rect)
{
    return rect.width > 0.f && rect.height > 0.f;
}

void begin_clip(Rectangle clip)
{
    // Scissors use integer pixel edges. Round to the first covered pixel center
    // so adjacent fractional layout boxes share an edge.
    const auto pixel_edge = [](float edge) { return static_cast<int>(std::ceil(edge - 0.5f)); };
    const int left = pixel_edge(clip.x);
    const int top = pixel_edge(clip.y);
    BeginScissorMode(left, top, pixel_edge(clip.x + clip.width) - left, pixel_edge(clip.y + clip.height) - top);
}

// Return the GUI entity's full box, including padding, in window pixels.
Rectangle bounds(eecs::EntityWrap& entity, const View& view, vec2f origin)
{
    // Scale its resolved layout origin and size, then add the view offset to its origin.
    return {view.offset.x + origin.x * view.scale, view.offset.y + origin.y * view.scale,
            entity.get_or(COMPID(float, gui_computed_width), 0.f) * view.scale,
            entity.get_or(COMPID(float, gui_computed_height), 0.f) * view.scale};
}

struct NodeGeometry
{
    Rectangle bounds;
    Rectangle content;
    Rectangle ancestor_clip;
    Rectangle content_clip;
};

template<typename Visit>
void visit_tree(eecs::Registry& reg, eecs::EntityId id, const View& view, vec2f origin,
                Rectangle ancestor_clip, const Visit& visit, bool overlay = false)
{
    auto entity = eecs::wrap_entity(reg, id);
    if (!entity.get_or(COMPID(bool, gui_visible), true))
        return;

    const Rectangle box = bounds(entity, view, origin);
    if (!std::isfinite(box.x) || !std::isfinite(box.y))
        return;
    const auto padding = entity.get_or(COMPID(vec4f, gui_padding), {});
    const Rectangle content{
        box.x + padding.x * view.scale, box.y + padding.z * view.scale,
        box.width - (padding.x + padding.y) * view.scale,
        box.height - (padding.z + padding.w) * view.scale
    };
    const Rectangle content_clip = GetCollisionRec(ancestor_clip, content);
    visit(entity, NodeGeometry{box, content, ancestor_clip, content_clip});
    if (overlay || !has_area(content_clip)) return;

    const auto child_origin = [&](eecs::EntityId child)
    {
        return origin + eecs::get_comp_or(reg, child, COMPID(vec2f, gui_local_position), {});
    };
    entity.query_comp([&](const std::vector<eecs::EntityId>& gui_children)
    {
        for (auto child : gui_children)
            visit_tree(reg, child, view, child_origin(child), content_clip, visit);
    }, COMPS(gui_children));
    entity.query_comp([&](const std::vector<eecs::EntityId>& gui_overlay_children)
    {
        for (auto child : gui_overlay_children)
            visit_tree(reg, child, view, child_origin(child), content_clip, visit, true);
    }, COMPS(gui_overlay_children));
}

bool is_candidate(std::span<const eecs::EntityId> candidates, eecs::EntityId id)
{
    return std::find(candidates.begin(), candidates.end(), id) != candidates.end();
}

std::vector<std::pair<int, eecs::EntityId>> visible_roots(eecs::Registry& reg)
{
    std::vector<std::pair<int, eecs::EntityId>> roots;
    eecs::query_entities(reg, [&](eecs::EntityId root, bool gui_layout_valid)
    {
        if (gui_layout_valid && eecs::get_comp_or(reg, root, COMPID(bool, gui_visible), true))
            roots.emplace_back(eecs::get_comp_or(reg, root, COMPID(int, gui_draw_order), 0), root);
    }, COMPID(const bool, gui_layout_valid));
    std::sort(roots.begin(), roots.end());
    return roots;
}

template<typename Visit>
eecs::EntityId route_input(eecs::Registry& reg, const Visit& visit)
{
    const auto roots = visible_roots(reg);
    for (const auto& [order, root] : std::views::reverse(roots))
    {
        const auto target = visit(root);
        if (target != eecs::invalid_eid || eecs::get_comp_or(reg, root, COMPID(bool, gui_modal), false))
            return target;
    }
    return eecs::invalid_eid;
}

constexpr auto hover_enter = COMPID(std::string, gui_hover_enter_event);
constexpr auto hover = COMPID(std::string, gui_hover_event);
constexpr auto hover_exit = COMPID(std::string, gui_hover_exit_event);

void emit_hover_event(eecs::Registry& reg, eecs::EntityId target, eecs::ComponentId<std::string> event_name)
{
    const auto event = eecs::get_comp_or(reg, target, event_name, {});
    if (!event.empty())
        eecs::emit_event(reg, fnv1StrHash(event.c_str()), target, eecs::invalid_eid);
}

eecs::EntityId emit_top_event(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                              eecs::EntityId source, std::optional<std::span<const eecs::EntityId>> candidates,
                              eecs::ComponentId<bool> enabled, eecs::ComponentId<std::string> event_name)
{
    for (const auto target : hit_all(reg, root, view, point))
    {
        if (candidates && !is_candidate(*candidates, target))
            continue;
        if (!eecs::get_comp_or(reg, target, enabled, false))
            continue;
        const auto event = eecs::get_comp_or(reg, target, event_name, std::string{});
        if (event.empty())
            continue;

        eecs::emit_event(reg, fnv1StrHash(event.c_str()), target, source);
        return target;
    }
    return eecs::invalid_eid;
}
}

void draw_tree(eecs::Registry& reg, eecs::EntityId root, const View& view)
{
    if (!has_area(view.clip) || !eecs::get_comp_or(reg, root, COMPID(bool, gui_layout_valid), false))
        return;

    const auto origin = eecs::get_comp_or(reg, root, COMPID(vec2f, screen_position), {});
    visit_tree(reg, root, view, origin, view.clip, [&](eecs::EntityWrap& entity, const NodeGeometry& geometry)
    {
        const auto border_id = entity.get_or(COMPID(eecs::EntityId, gui_border), eecs::invalid_eid);
        const auto background = entity.get_or(COMPID(vec4f, gui_background_color), {});

        // The frame and fill occupy the padding as well as the content.
        begin_clip(geometry.ancestor_clip);
        if (background.w > 0.f)
            DrawRectangleRec(geometry.bounds, ColorFromNormalized(toRLVec4(background)));
        if (border_id != eecs::invalid_eid)
        {
            auto border = eecs::wrap_entity(reg, border_id);
            const auto color = border.get_or(COMPID(vec4f, gui_border_color), {});
            const float thickness = border.get_or(COMPID(float, gui_border_thickness), 0.f) * view.scale;
            if (color.w > 0.f && thickness > 0.f)
                DrawRectangleLinesEx(geometry.bounds, thickness, ColorFromNormalized(toRLVec4(color)));
            else
            {
                const auto texture = border.get_or(COMPID(Texture2D, texture_diff), {});
                const int slice_size = border.get_or(COMPID(int, gui_border_slice_size), 0);
                draw_9rect(texture, slice_size, geometry.bounds, view.scale, WHITE);
            }
        }
        EndScissorMode();

        if (!has_area(geometry.content_clip))
            return;
        constexpr auto render_texture = COMPID(RenderTexture2D, gui_render_texture);
        const bool flip_y = entity.has(render_texture);
        const Texture2D image = flip_y ? entity.get_or(render_texture, {}).texture
                                       : entity.get_or(COMPID(Texture2D, texture_diff), {});
        constexpr auto text_component = COMPID(std::string, gui_text);
        if (IsTextureValid(image) || entity.has(text_component))
        {
            begin_clip(geometry.content_clip);
            if (IsTextureValid(image))
            {
                const auto& box = geometry.content;
                const float width = image.width * view.scale;
                const float height = image.height * view.scale;
                const Rectangle source = torect(0, 0, image.width, flip_y ? -image.height : image.height);
                const Rectangle destination{box.x + (box.width - width) * 0.5f, box.y + (box.height - height) * 0.5f,
                                            width, height};
                DrawTexturePro(image, source, destination, {}, 0.f, WHITE);
            }

            entity.query_comp([&](const std::string& text)
            {
                const auto style = read_text_style(entity);
                if (!style)
                    return;
                const float size = style->size * view.scale;
                const auto measured = measure_font_text(style->font, text.c_str(), size, style->spacing);
                const auto& box = geometry.content;
                const float spare_width = box.width - measured.x;
                float x = box.x;
                if (style->align == Justification::Center)
                    x += spare_width * 0.5f;
                else if (style->align == Justification::End)
                    x += spare_width;
                const float y = box.y + (box.height - measured.y) * 0.5f;
                draw_font_with_shadow(style->font, text.c_str(), std::round(x), std::round(y), size, style->spacing,
                                      ColorFromNormalized(toRLVec4(style->color)));
            }, text_component);
            EndScissorMode();
        }
    });
}

void draw_roots(eecs::Registry& reg, const View& view)
{
    for (const auto& [order, root] : visible_roots(reg))
        draw_tree(reg, root, view);
}

eecs::EntityId top_modal(eecs::Registry& reg)
{
    const auto roots = visible_roots(reg);
    for (const auto& [order, root] : std::views::reverse(roots))
        if (eecs::get_comp_or(reg, root, COMPID(bool, gui_modal), false))
            return root;
    return eecs::invalid_eid;
}

eecs::EntityId click_roots(eecs::Registry& reg, const View& view, Vector2 point)
{
    return route_input(reg, [&](eecs::EntityId root)
    {
        return click_top(reg, root, view, point, eecs::invalid_eid);
    });
}

eecs::EntityId hover_roots(eecs::Registry& reg, const View& view, Vector2 point)
{
    const auto current = route_input(reg, [&](eecs::EntityId root)
    {
        for (const auto target : hit_all(reg, root, view, point))
        {
            if (!eecs::get_comp_or(reg, target, COMPID(bool, gui_hoverable), false))
                continue;
            for (const auto event : {hover, hover_enter, hover_exit})
                if (!eecs::get_comp_or(reg, target, event, {}).empty())
                    return target;
        }
        return eecs::invalid_eid;
    });

    // Keeping the tag on the target clears hover state when the entity is deleted.
    constexpr auto hovered = COMPID(Tag, gui_hovered);
    auto previous = eecs::invalid_eid;
    eecs::query_entities(reg, [&](eecs::EntityId target, Tag gui_hovered)
    {
        previous = target;
    }, hovered);

    if (previous != current)
    {
        if (previous != eecs::invalid_eid)
        {
            eecs::del_component(reg, previous, hovered);
            emit_hover_event(reg, previous, hover_exit);
        }
        if (current != eecs::invalid_eid)
        {
            eecs::set_component(reg, current, hovered, {});
            emit_hover_event(reg, current, hover_enter);
        }
    }
    if (current != eecs::invalid_eid)
        emit_hover_event(reg, current, hover);
    return current;
}

eecs::EntityId hit_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point)
{
    const auto hits = hit_all(reg, root, view, point);
    return hits.empty() ? eecs::invalid_eid : hits.front();
}

eecs::EntityId hit_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                       std::span<const eecs::EntityId> candidates)
{
    for (const auto id : hit_all(reg, root, view, point))
        if (is_candidate(candidates, id))
            return id;
    return eecs::invalid_eid;
}

std::vector<eecs::EntityId> hit_all(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point)
{
    if (!has_area(view.clip) || !CheckCollisionPointRec(point, view.clip) ||
        !eecs::get_comp_or(reg, root, COMPID(bool, gui_layout_valid), false))
        return {};

    std::vector<eecs::EntityId> hits;
    const auto origin = eecs::get_comp_or(reg, root, COMPID(vec2f, screen_position), {});
    visit_tree(reg, root, view, origin, view.clip, [&](eecs::EntityWrap& entity, const NodeGeometry& geometry)
    {
        const Rectangle visible_box = GetCollisionRec(geometry.ancestor_clip, geometry.bounds);
        if (has_area(visible_box) && CheckCollisionPointRec(point, visible_box))
            hits.push_back(entity.eid);
    });
    // The tree walks back to front in drawing order.
    std::reverse(hits.begin(), hits.end());
    return hits;
}

eecs::EntityId click_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source)
{
    return emit_top_event(reg, root, view, point, source, std::nullopt,
                          COMPID(bool, gui_clickable), COMPID(std::string, gui_click_event));
}

eecs::EntityId click_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source, std::span<const eecs::EntityId> candidates)
{
    return emit_top_event(reg, root, view, point, source, candidates,
                          COMPID(bool, gui_clickable), COMPID(std::string, gui_click_event));
}

eecs::EntityId hover_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source)
{
    return emit_top_event(reg, root, view, point, source, std::nullopt,
                          COMPID(bool, gui_hoverable), hover);
}

eecs::EntityId hover_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source, std::span<const eecs::EntityId> candidates)
{
    return emit_top_event(reg, root, view, point, source, candidates,
                          COMPID(bool, gui_hoverable), hover);
}
}
