#include <dcengine/gui_layout.h>
#include <dcengine/math.h>
#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <unordered_set>

namespace gui
{
namespace
{
using eecs::EntityId;
enum class Axis { X, Y };

// Padding or margins on one axis. Leading and trailing are left and right on X,
// or top and bottom on Y. An Auto margin starts at zero and can absorb spare space.
struct Sides
{
    float leading;
    float trailing;
    bool leading_auto = false;
    bool trailing_auto = false;
    float total() const { return leading + trailing; }
    int auto_count() const { return int(leading_auto) + int(trailing_auto); }
};

class Layout
{
public:
    Layout(eecs::Registry& registry, std::string& messages) : registry(registry), messages(messages) {}

    int run(EntityId root)
    {
        messages.clear();

        if (!entity_exists(root))
            return error(root, layout_label, "Layout root does not exist");

        // Mark the layout as invalid until the entire layout process completes successfully
        eecs::EntityWrap root_entity = eecs::wrap_entity(registry, root);
        root_entity.set(COMPID(bool, gui_layout_valid), false);
        std::vector<EntityId> nodes{root};
        if (validate_tree(nodes)) return 1;

        // Reset computed sizes before measuring this pass.
        for (EntityId node : nodes)
        {
            eecs::set_component(registry, node, COMPID(float, gui_computed_width), -1.0f);
            eecs::set_component(registry, node, COMPID(float, gui_computed_height), -1.0f);
        }

        // Measure the root's outer width and height
        int status = 0;
        for (Axis axis : {Axis::X, Axis::Y})
            if (measure(root, eecs::invalid_eid, axis)) status = 1;
        if (status != 0) return 1;

        // Placement applies Grow and resolves Percent sizes against each parent's final content size.
        if (size_and_place_descendants(root) != 0) return 1;
        root_entity.set(COMPID(bool, gui_layout_valid), true);
        return 0;
    }

private:
    static constexpr std::string_view layout_label = "layout";

    eecs::Registry& registry;
    std::string& messages;

    bool entity_exists(EntityId id) const
    {
        const auto& free_ids = registry.freeEidsList;
        return id < registry.lastValidEid &&
               std::find(free_ids.begin(), free_ids.end(), id) == free_ids.end();
    }
    static eecs::ComponentId<Sizing> sizing_component(Axis axis)
    {
        return axis == Axis::X ? COMPID(Sizing, gui_width) : COMPID(Sizing, gui_height);
    }

    static eecs::ComponentId<float> computed_component(Axis axis)
    {
        return axis == Axis::X ? COMPID(float, gui_computed_width) : COMPID(float, gui_computed_height);
    }

    static float alignment_offset(Justification value, float space_left)
    {
        // Negative space still affects alignment when children overflow.
        if (value == Justification::Center) return space_left / 2.0f;
        if (value == Justification::End) return space_left;
        return 0.0f;
    }

    int error(EntityId node, std::string_view label, std::string_view reason)
    {
        if (!messages.empty()) messages += '\n';
        messages += label;
        messages += ", entity " + std::to_string(node) + ": ";
        messages += reason;
        return 1;
    }

    int axis_error(EntityId node, Axis axis, std::string_view reason)
    {
        return error(node, axis == Axis::X ? "Horizontal layout" : "Vertical layout", reason);
    }

    std::vector<EntityId> children_of(EntityId parent) const
    {
        return eecs::get_comp_or(registry, parent, COMPID(std::vector<EntityId>, gui_children), {});
    }

    int validate_node(EntityId node, bool has_children)
    {
        eecs::EntityWrap entity = eecs::wrap_entity(registry, node);
        const bool has_text = entity.has(COMPID(std::string, gui_text));
        const bool has_image = entity.has(COMPID(Texture2D, texture_diff)) ||
                               entity.has(COMPID(RenderTexture2D, gui_render_texture));
        const bool has_direction = entity.has(COMPID(LayoutDirection, gui_direction));
        if (has_text && has_image)
            return error(node, layout_label, "gui_text and image content cannot be combined on one node");
        if (has_children && has_text)
            return error(node, layout_label, "gui_text cannot be combined with children");
        if (has_children && has_image)
            return error(node, layout_label, "Image content cannot be combined with children");
        if (has_children && !has_direction)
            return error(node, layout_label, "gui_direction is required when there are children");
        const Margins margin = entity.get_or(COMPID(Margins, gui_margin), {});
        for (const Margin side : {margin.left, margin.right, margin.top, margin.bottom})
        {
            if (side.mode == Margin::Mode::Length && (!std::isfinite(side.value) || side.value < 0))
                return error(node, layout_label, "Numeric margin lengths must be finite and nonnegative");
        }
        const float grow = grow_of(node);
        if (!std::isfinite(grow) || grow < 0)
            return error(node, layout_label, "Grow must be finite and nonnegative");
        const float gap = gap_of(node);
        if (!std::isfinite(gap) || gap < 0)
            return error(node, layout_label, "Gap must be finite and nonnegative");
        return 0;
    }

    int validate_tree(std::vector<EntityId>& nodes)
    {
        std::unordered_set<EntityId> seen{nodes.front()};
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const EntityId node = nodes[i];
            const auto children = children_of(node);
            if (validate_node(node, !children.empty()) != 0) return 1;
            for (EntityId child : children)
            {
                if (!entity_exists(child))
                    return error(node, layout_label, "Child " + std::to_string(child) + " does not exist or has been deleted");
                // A repeated ID means a cycle or multiple references to the same child.
                if (!seen.insert(child).second)
                    return error(node, layout_label, "Child " + std::to_string(child) + " is repeated or forms a hierarchy cycle");
                nodes.push_back(child);
            }
        }
        return 0;
    }

    Axis main_axis(EntityId parent) const
    {
        // Nonempty containers must have a gui_direction.
        return eecs::get_comp_or(registry, parent, COMPID(LayoutDirection, gui_direction), LayoutDirection::Row)
            == LayoutDirection::Row ? Axis::X : Axis::Y;
    }

    Sides sides(EntityId node, eecs::ComponentId<vec4f> component, Axis axis) const
    {
        const vec4f value = eecs::get_comp_or(registry, node, component, {});
        return axis == Axis::X ? Sides{value.x, value.y} : Sides{value.z, value.w};
    }

    float size_of(EntityId node, Axis axis) const
    {
        return eecs::get_comp_or(registry, node, computed_component(axis), -1.0f);
    }

    float content_size_of(EntityId node, Axis axis) const
    {
        const Sides padding = sides(node, COMPID(vec4f, gui_padding), axis);
        return size_of(node, axis) - padding.total();
    }

    Sides margins_of(EntityId node, Axis axis) const
    {
        const Margins value = eecs::get_comp_or(registry, node, COMPID(Margins, gui_margin), {});
        const Margin leading = axis == Axis::X ? value.left : value.top;
        const Margin trailing = axis == Axis::X ? value.right : value.bottom;
        const bool leading_auto = leading.mode == Margin::Mode::Auto;
        const bool trailing_auto = trailing.mode == Margin::Mode::Auto;
        return {leading_auto ? 0.0f : leading.value, trailing_auto ? 0.0f : trailing.value,
                leading_auto, trailing_auto};
    }

    float grow_of(EntityId node) const
    {
        return eecs::get_comp_or(registry, node, COMPID(float, gui_grow), 0.0f);
    }

    float gap_of(EntityId parent) const
    {
        return eecs::get_comp_or(registry, parent, COMPID(float, gui_gap), 0.0f);
    }

    // Resolve and store the node's outer width or height on the given axis.
    int measure(EntityId node, EntityId parent, Axis axis)
    {
        const auto size_component_id = sizing_component(axis);
        if (!eecs::has_comp(registry, node, size_component_id)) return axis_error(node, axis, "Missing sizing mode");
        const Sizing size_rule = eecs::get_comp_or(registry, node, size_component_id, Sizing{});
        
        // Fixed and Fit can reuse a size already computed this pass.
        // Recompute Percent because Grow may have changed the parent's content size.
        if (size_of(node, axis) >= 0 && size_rule.mode != SizingMode::Percent) return 0;
        
        float size = 0.0f;
        switch (size_rule.mode)
        {
        case SizingMode::Fixed:
            // The fixed length sets the outer size, including the node's padding.
            size = size_rule.value;
            break;
        case SizingMode::Percent:
        {
            // The outer size is a percentage of the parent's content size.
            // The child's padding fits inside that outer size.
            const float percent = size_rule.value;
            if (!std::isfinite(percent) || percent < 0 || percent > 100)
                return axis_error(node, axis, "Percent sizing must be between 0 and 100");
            if (parent == eecs::invalid_eid) return axis_error(node, axis, "Percent sizing requires a parent");
            const float parent_size = size_of(parent, axis);
            
            // A Fit parent needs this child's size first, and this Percent child
            // needs the parent's size first. An unresolved parent means a cycle.
            if (parent_size < 0)
                return axis_error(node, axis, "Percent sizing forms a cycle with Fit parent " + std::to_string(parent));
            // Placement checks the parent's content size before measuring its children.
            const float parent_content_size = content_size_of(parent, axis);
            size = parent_content_size * (percent / 100.0f);
            break;
        }
        case SizingMode::Fit:
        {
            // Add the node's padding to the space its children need, including margins and any gaps.
            const auto children = children_of(node);
            if (children.empty()) return axis_error(node, axis, "Fit sizing requires children");
            if (measure_children_on_axis(node, axis, children) != 0) return 1;
            const float child_space_needed = space_needed_by_children(node, axis, children);
            size = child_space_needed + sides(node, COMPID(vec4f, gui_padding), axis).total();
            break;
        }
        }
        if (!std::isfinite(size) || size < 0) return axis_error(node, axis, "Invalid computed size");
        eecs::set_component(registry, node, computed_component(axis), size);
        return 0;
    }

    int measure_children_on_axis(EntityId parent, Axis axis, const std::vector<EntityId>& children)
    {
        for (EntityId child : children)
            if (measure(child, parent, axis) != 0) return 1;
        return 0;
    }

    float space_needed_by_children(EntityId parent, Axis axis, const std::vector<EntityId>& children) const
    {
        if (axis == main_axis(parent))
        {
            // Children are stacked on this axis, so add their sizes, margins, and gaps.
            float total_space = 0.0f;
            if (children.size() > 1)
                total_space = gap_of(parent) * static_cast<float>(children.size() - 1);
            for (EntityId child : children)
                total_space += size_of(child, axis) + margins_of(child, axis).total();
            return total_space;
        }

        // On the other axis, the largest child plus its margins determines the space needed.
        float largest_child_space = 0.0f;
        for (EntityId child : children)
        {
            const float child_space = size_of(child, axis) + margins_of(child, axis).total();
            largest_child_space = std::max(largest_child_space, child_space);
        }
        return largest_child_space;
    }

    int size_and_place_children_on_axis(EntityId parent, Axis axis)
    {
        const float content_start = sides(parent, COMPID(vec4f, gui_padding), axis).leading;
        if (!std::isfinite(content_start)) return axis_error(parent, axis, "Leading padding must be finite");

        const float parent_content_size = content_size_of(parent, axis);
        if (!std::isfinite(parent_content_size) || parent_content_size < 0)
            return axis_error(parent, axis, "Invalid content size");

        // TODO - THIS IS A GIANT HACK. Overlays are leaves outside the normal layout pass.
        // Measure them against the finished parent and align independently on both axes.
        const auto overlays = eecs::get_comp_or(registry, parent, COMPID(std::vector<EntityId>, gui_overlay_children), {});
        for (EntityId overlay : overlays)
            eecs::set_component(registry, overlay, computed_component(axis), -1.0f);
        if (measure_children_on_axis(parent, axis, overlays) != 0) return 1;
        if (align_children_on_axis(axis, overlays, content_start, parent_content_size) != 0) return 1;

        const auto children = children_of(parent);
        if (children.empty()) return 0;
        if (measure_children_on_axis(parent, axis, children) != 0) return 1;

        if (axis == main_axis(parent))
        {
            const float child_space_needed = space_needed_by_children(parent, axis, children);
            if (!std::isfinite(child_space_needed))
                return axis_error(parent, axis, "Total child size including margins and gaps must be finite");
            const float space_left = parent_content_size - child_space_needed;
            return stack_children_on_axis(parent, axis, children, content_start, space_left);
        }
        return align_children_on_axis(axis, children, content_start, parent_content_size);
    }

    int stack_children_on_axis(EntityId parent, Axis axis, const std::vector<EntityId>& children,
                               float content_start, float space_left)
    {
        float total_grow = 0.0f;
        float grow_rounding_error = 0.0f;
        std::size_t auto_count = 0;
        for (EntityId child : children)
        {
            // Kahan summation corrects for rounding in the previous addition,
            // keeping the Grow total accurate near the 100% limit.
            const float share = grow_of(child) - grow_rounding_error;
            const float sum = total_grow + share;
            grow_rounding_error = (sum - total_grow) - share;
            total_grow = sum;
            auto_count += margins_of(child, axis).auto_count();
        }

        // Allow a tiny rounding error when Grow percentages add up to 100%.
        constexpr float tolerance = 100.0f * std::numeric_limits<float>::epsilon();
        if (!std::isfinite(total_grow) || total_grow > 100.0f + tolerance)
            return axis_error(parent, axis, "Sibling Grow total exceeds 100 percent");

        // Grow consumes free space first. Auto margins then split the remainder,
        // so justification only gets space that neither mechanism claims.
        const float free_space = std::max(0.0f, space_left);
        // Use the actual total if it rounded above 100%, so Grow uses at most the free space.
        const float denominator = std::max(100.0f, total_grow);
        for (EntityId child : children)
        {
            const float size = size_of(child, axis) + free_space * (grow_of(child) / denominator);
            if (!std::isfinite(size)) return axis_error(child, axis, "Invalid grown size");
            eecs::set_component(registry, child, computed_component(axis), size);
        }
        const float grow_fraction = total_grow / denominator;
        space_left -= free_space * grow_fraction;

        // Split any space left after Grow evenly among the Auto margin sides.
        float auto_share = 0.0f;
        if (auto_count && space_left > 0)
        {
            auto_share = space_left / static_cast<float>(auto_count);
            space_left = 0;
        }

        const Justification justify = eecs::get_comp_or(registry, parent, COMPID(Justification, gui_justify), Justification::Start);
        float next_child_margin_start = content_start + alignment_offset(justify, space_left);
        const float gap = gap_of(parent);
        for (EntityId child : children)
        {
            const Sides margin = margins_of(child, axis);
            const float start = next_child_margin_start + (margin.leading_auto ? auto_share : margin.leading);
            const float end = start + size_of(child, axis);
            if (write_position(child, axis, start, end) != 0)
                return 1;
            next_child_margin_start = end + (margin.trailing_auto ? auto_share : margin.trailing) + gap;
        }
        return 0;
    }

    int align_children_on_axis(Axis axis, const std::vector<EntityId>& children,
                               float content_start, float parent_content_size)
    {
        for (EntityId child : children)
        {
            const Sides margin = margins_of(child, axis);
            const float size = size_of(child, axis);
            const float margin_total = margin.total();
            if (!std::isfinite(size + margin_total))
                return axis_error(child, axis, "Child size including margins must be finite");
            const float spare = parent_content_size - size - margin_total;
            float start = content_start + margin.leading;
            const int auto_count = margin.auto_count();
            if (auto_count && spare > 0)
            {
                if (margin.leading_auto)
                    start += spare / auto_count;
            }
            else
            {
                const Justification align = eecs::get_comp_or(registry, child, COMPID(Justification, gui_align_self), Justification::Center);
                start += alignment_offset(align, spare);
            }

            if (write_position(child, axis, start, start + size) != 0)
                return 1;
        }
        return 0;
    }

    int write_position(EntityId child, Axis axis, float start, float end)
    {
        if (!std::isfinite(end)) return axis_error(child, axis, "Invalid position");
        eecs::EntityWrap entity = eecs::wrap_entity(registry, child);
        vec2f child_position = entity.get_or(COMPID(vec2f, gui_local_position), {});
        if (axis == Axis::X)
            child_position.x = start;
        else
            child_position.y = start;
        entity.set(COMPID(vec2f, gui_local_position), child_position);
        return 0;
    }

    // Finalize each descendant's width, height, and offset from its immediate parent.
    int size_and_place_descendants(EntityId parent)
    {
        // Process both axes before recursing so children can use their parent's final size.
        const int x_status = size_and_place_children_on_axis(parent, Axis::X);
        const int y_status = size_and_place_children_on_axis(parent, Axis::Y);
        if (x_status || y_status) return 1;
        int status = 0;
        for (EntityId child : children_of(parent))
            if (size_and_place_descendants(child)) status = 1;
        return status;
    }
};
}

int layout(eecs::Registry& reg, eecs::EntityId root, std::string& messages)
{
    return Layout(reg, messages).run(root);
}
}
