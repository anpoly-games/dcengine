#pragma once

#include <dcengine/gui_layout.h>

#include <dcengine/ui.h>

#include <cmath>
#include <limits>
#include <optional>

namespace gui
{
// Controls how GUI text is drawn inside its content box. Size is in layout
// units, spacing is in window pixels, and alignment is horizontal.
struct TextStyle
{
    float size;
    int spacing;
    vec4f color;
    Justification align;
    Font font;
};

inline std::optional<TextStyle> read_text_style(eecs::EntityWrap& entity)
{
    const auto style_id = entity.get_or(COMPID(eecs::EntityId, gui_text_style), eecs::invalid_eid);
    auto style = eecs::wrap_entity(entity.reg, style_id);
    constexpr auto font_component = COMPID(Font, font_loaded);
    if (!style.has(font_component))
        return std::nullopt;

    const float size = style.get_or(COMPID(float, size), 16.0f);
    const double spacing = style.get_or(COMPID(float, spacing), 3.0f);
    if (!std::isfinite(size) || !std::isfinite(spacing) ||
        spacing < std::numeric_limits<int>::min() || spacing > std::numeric_limits<int>::max())
        return std::nullopt;
    const auto color = style.get_or(COMPID(vec4f, color), {1.f, 1.f, 1.f, 1.f});
    const auto align = style.get_or(COMPID(Justification, align), Justification::Center);
    const auto font = style.get_or(font_component, {});
    return TextStyle{size, static_cast<int>(spacing), color, align, font};
}
}
