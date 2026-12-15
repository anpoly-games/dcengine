#include <dcengine/gui_render.h>
#include <dcengine/gui_render_assets.h>
#include "gui_text.h"

#include <dcengine/math.h>

#include <algorithm>
#include <cmath>
#include <optional>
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

constexpr auto border_component = COMPID(eecs::EntityId, gui_border);
constexpr auto border_color_component = COMPID(vec4f, gui_border_color);
constexpr auto border_thickness_component = COMPID(float, gui_border_thickness);
constexpr auto image_component = COMPID(eecs::EntityId, gui_image);

bool asset_reference_type_is_valid(const eecs::Registry& reg, eecs::ComponentId<eecs::EntityId> component)
{
    const auto holder = reg.holders.find(component.hash);
    return holder == reg.holders.end() || holder->second.typeHash == typeid(eecs::EntityId).hash_code();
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
                Rectangle ancestor_clip, const Visit& visit)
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

    if (has_area(content_clip))
    {
        entity.query_comp([&](const std::vector<eecs::EntityId>& children)
        {
            for (const auto child : children)
            {
                const auto offset = eecs::get_comp_or(reg, child, COMPID(vec2f, gui_local_position), {});
                visit_tree(reg, child, view, origin + offset, content_clip, visit);
            }
        }, COMPID(const std::vector<eecs::EntityId>, gui_children));
    }
}

bool is_candidate(std::span<const eecs::EntityId> candidates, eecs::EntityId id)
{
    return std::find(candidates.begin(), candidates.end(), id) != candidates.end();
}

eecs::EntityId emit_top_click(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                              eecs::EntityId source, std::optional<std::span<const eecs::EntityId>> candidates)
{
    constexpr auto click_event = COMPID(std::string, gui_click_event);
    for (const auto target : hit_all(reg, root, view, point))
    {
        if (candidates && !is_candidate(*candidates, target))
            continue;
        if (!eecs::get_comp_or(reg, target, COMPID(bool, gui_clickable), false))
            continue;
        const auto event = eecs::get_comp_or(reg, target, click_event, std::string{});
        if (event.empty())
            continue;

        eecs::emit_event(reg, fnv1StrHash(event.c_str()), target, source);
        return target;
    }
    return eecs::invalid_eid;
}
}

void draw_tree(eecs::Registry& reg, eecs::EntityId root, RenderAssets& assets, const View& view)
{
    if (!has_area(view.clip) || !eecs::get_comp_or(reg, root, COMPID(bool, gui_layout_valid), false))
        return;

    const bool valid_border_type = asset_reference_type_is_valid(reg, border_component);
    if (!valid_border_type)
        TraceLog(LOG_WARNING, "gui_border must reference a border entity using eid");
    const bool valid_image_type = asset_reference_type_is_valid(reg, image_component);
    if (!valid_image_type)
        TraceLog(LOG_WARNING, "gui_image must reference an image entity using eid");

    const auto origin = eecs::get_comp_or(reg, root, COMPID(vec2f, screen_position), {});
    visit_tree(reg, root, view, origin, view.clip, [&](eecs::EntityWrap& entity, const NodeGeometry& geometry)
    {
        const auto border_id = valid_border_type ? entity.get_or(border_component, eecs::invalid_eid) : eecs::invalid_eid;
        const NineRect* border = nullptr;
        vec4f border_color{};
        float border_thickness = 0.f;
        if (border_id != eecs::invalid_eid)
        {
            auto asset = eecs::wrap_entity(reg, border_id);
            if (asset.has(border_color_component))
            {
                border_color = asset.get_or(border_color_component, {});
                border_thickness = asset.get_or(border_thickness_component, 0.f) * view.scale;
            }
            else
                border = assets.load_border(asset);
        }

        const bool solid_border = border_color.w > 0.f && border_thickness > 0.f;
        const auto background = entity.get_or(COMPID(vec4f, gui_background_color), {});
        if (background.w > 0.f || border || solid_border)
        {
            // The frame and fill occupy the padding as well as the content.
            begin_clip(geometry.ancestor_clip);
            if (background.w > 0.f)
                DrawRectangleRec(geometry.bounds, ColorFromNormalized(toRLVec4(background)));
            if (border)
                draw_9rect(*border, geometry.bounds, view.scale * 2.f, WHITE);
            if (solid_border)
                DrawRectangleLinesEx(geometry.bounds, border_thickness, ColorFromNormalized(toRLVec4(border_color)));
            EndScissorMode();
        }

        if (!has_area(geometry.content_clip))
            return;
        const auto image_id = valid_image_type ? entity.get_or(image_component, eecs::invalid_eid) : eecs::invalid_eid;
        Texture2D image{};
        bool flip_y = false;
        if (image_id != eecs::invalid_eid)
        {
            auto asset = eecs::wrap_entity(reg, image_id);
            constexpr auto render_texture = COMPID(RenderTexture2D, gui_render_texture);
            // The image asset borrows its render texture from the caller.
            flip_y = asset.has(render_texture);
            image = flip_y ? asset.get_or(render_texture, {}).texture : assets.load_image(asset);
        }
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
                const Font* custom_font = style->font != eecs::invalid_eid
                    ? assets.load_font(eecs::wrap_entity(reg, style->font)) : nullptr;
                const Font font = custom_font ? *custom_font : GetFontDefault();
                const float size = style->size * view.scale;
                const auto measured = measure_font_text(font, text.c_str(), size, style->spacing);
                const auto& box = geometry.content;
                const float spare_width = box.width - measured.x;
                float x = box.x;
                if (style->align == Justification::Center)
                    x += spare_width * 0.5f;
                else if (style->align == Justification::End)
                    x += spare_width;
                const float y = box.y + (box.height - measured.y) * 0.5f;
                draw_font_with_shadow(font, text.c_str(), std::round(x), std::round(y), size, style->spacing,
                                      ColorFromNormalized(toRLVec4(style->color)));
            }, text_component);
            EndScissorMode();
        }
    });
}

void draw_roots(eecs::Registry& reg, RenderAssets& assets, const View& view)
{
    constexpr auto draw_order = COMPID(int, gui_draw_order);
    std::vector<std::pair<int, eecs::EntityId>> roots;
    eecs::query_entities(reg, [&](eecs::EntityId root, bool layout_valid)
    {
        if (layout_valid)
            roots.emplace_back(eecs::get_comp_or(reg, root, draw_order, 0), root);
    }, COMPID(const bool, gui_layout_valid));

    std::sort(roots.begin(), roots.end());
    for (const auto& [order, root] : roots)
        draw_tree(reg, root, assets, view);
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
    return emit_top_click(reg, root, view, point, source, std::nullopt);
}

eecs::EntityId click_top(eecs::Registry& reg, eecs::EntityId root, const View& view, Vector2 point,
                         eecs::EntityId source, std::span<const eecs::EntityId> candidates)
{
    return emit_top_click(reg, root, view, point, source, candidates);
}
}
