# GUI layout and drawing

GUI layouts are trees of EECS entities. Layout computes node sizes and child
offsets. Drawing and hit testing resolve them into screen rectangles.

## Layout components

| Component | EDAT type | Meaning |
| --- | --- | --- |
| `screen_position` | `float[2]` | Optional root placement in the view's layout units. Drawing and hit testing default to `(0, 0)`. |
| `gui_children` | `eid[]` | Entity references to the container's immediate children, in layout order. |
| `gui_width`, `gui_height` | `gui_sizing` | Both are required on every node, including roots and leaves. Choose `fixed:<number>`, `percent:<number>`, or `fit` independently for each axis. |
| `gui_direction` | `gui_direction` | Sets how a container arranges its immediate children. Use `row` to place them left to right or `column` to place them top to bottom. That direction is the **main axis**. The **cross axis** runs perpendicular to it. A container with children must set this field. |
| `gui_padding` | `float[4]` | Space inside the box between its edge and its content. The sides are in **left, right, top, bottom** order. Each side defaults to zero. |
| `gui_margin` | `gui_margin[4]` | Space outside the box in **left, right, top, bottom** order. Each side defaults to zero and accepts a nonnegative length or `auto`. An `auto` side takes a share of the spare space on that axis. |
| `gui_gap` | `float` | Space between children along the main axis. Defaults to zero. |
| `gui_grow` | `float` | Uses a percentage of the parent's spare space to increase a child's size along the main axis. Defaults to zero. Siblings may claim up to 100% in total. |
| `gui_justify` | `gui_justification` | Set on the parent to position its children as a group along the main axis. Accepts `start`, `center`, or `end`. Defaults to `start`. |
| `gui_align_self` | `gui_justification` | Set on a child to position it along its parent's cross axis. Accepts `start`, `center`, or `end`. Defaults to `center`. |

### Sizing and padding

- **Fixed** sets the starting outer size to a finite, nonnegative length. The node's padding comes out of that size.
- **Percent** requires a parent and accepts values from `0` through `100`, inclusive. It uses the parent's final content size on the same axis to set the child's starting outer size. The child's padding comes out of that size.
- **Fit** requires at least one child. It adds the node's padding to the space its children need. On the main axis, it sums child sizes, fixed margins, and gaps. On the cross axis, it uses the largest child size including that child's fixed margins. Auto margins count as zero during Fit measurement.

A root uses Fixed or Fit on each axis. A child cannot use Percent on an axis
where its immediate parent uses Fit because each would need the other's size
first. This restriction applies independently to width and height. For example,
a parent with Fixed width and Fit height can have a child with Percent width
and Fixed height.

Left and right padding together must fit within the node's final width. Top and
bottom padding together must fit within its final height. Layout checks these
limits after Grow. Padding that exceeds either limit causes a layout error.
Padding that exactly fills an axis leaves a valid content size of zero.

### How Grow and Auto margins share spare space

`gui_grow` adds space to a child along the main axis when the child's value
is greater than zero and the parent has room left. To find that room, layout
subtracts the children's measured sizes, fixed margins, and gaps from the
parent's content size on the main axis. The child gets its `gui_grow`
percentage of that space added to its width in a row or height in a column.

For example, a 320-unit row with 10 units of padding on each side, two
100-unit children, and a 20-unit gap has **80 units of spare space**. With
`gui_grow` values of `25` and `50`, the first child gets 20 extra units and
becomes 120 wide. The second gets 40 extra units and becomes 140 wide.

Auto margin sides split the 20 units that remain in this example. If the
second child's left margin is the only `auto` side, it gets all 20 units and
pushes that child to the right. Justification uses any space left after Auto
margins. On the cross axis, each child splits its own positive spare space
among its Auto margins before self-alignment can apply.

### Overflow

Children keep their sizes and explicit margins when they overflow. Auto margins
resolve to zero on either axis. On the main axis, `gui_justify` places the
group. On the cross axis, `gui_align_self` places each child. For example,
`center` places a 140-unit-tall child 20 units above and below a 100-unit-tall
row, even with an Auto top margin.

## From layout to drawing

`gui::layout` writes `gui_computed_width` and `gui_computed_height` on every
node. On each descendant, it writes `gui_local_position` as an offset from the
outer top-left corner of that node's immediate parent, accounting for the
parent's padding. Layout marks the root invalid at the start and sets
`gui_layout_valid` to true after the whole pass succeeds. Drawing and hit
testing skip a root without a valid layout.

Run layout before the first draw or hit test, and rerun it from the affected
root after changing the tree or its layout inputs. This includes adding,
removing, or reordering children and changing sizing, direction, padding,
margins, gap, Grow, justification, or self-alignment. Changes to existing text,
text style, images, or visibility can reuse the computed geometry.

Drawing and hit testing share a tree walk. The walk adds each child's local
offset to its parent's resolved origin, scales the resulting position and size,
and adds the view's offset in screen pixels. The resolved rectangle exists only
during the walk. A non-finite resolved origin causes the walk to skip that
subtree. Changing the root's `screen_position` moves the whole tree and its
clickable regions without another layout pass.

Backgrounds and borders use the full box. Text and images use the content
box. A parent's content bounds clip its children.

## Drawing components

| Component | EDAT type | Meaning |
| --- | --- | --- |
| `gui_visible` | `bool` | Controls whether the node is drawn. Defaults to `false`. A hidden node still takes up space in layout. Its children use their own visibility settings. |
| `gui_text` | `str` | Text drawn in the content box of a node with no children. Text is vertically centered. |
| `gui_text_style` | `eid` | Optional reference to a reusable text style. The style entity holds `size` (`float`, default `16` layout units), `spacing` (`float`, default `3`, drawn in whole screen pixels), `color` (`float[4]`, red, green, blue, alpha from 0 to 1, default opaque white), `align` (`gui_justification`, horizontal text alignment, accepts `start`, `center`, or `end`, default `center`), and an optional `font` (`eid`) referencing a font asset. |
| `gui_image` | `eid` | Reference to an image asset entity with a `texture_filename` (`str`). A leaf node draws the image at the UI scale, centered in its content box. Nodes that use the same filename share a cached texture within the renderer's asset cache. |
| `gui_background_color` | `float[4]` | Fill behind the border and content, covering the full box including padding. Uses red, green, blue, alpha order, with values from 0 to 1. For example, `["0", "0", "0", "1"]` gives an opaque black fill. |
| `gui_border` | `eid` | Entity reference to a border asset. The asset defines `texture_filename` (`str`) and `gui_border_slice_size` (a positive `int` in source image pixels). The renderer cuts that many pixels in from each edge of the image, keeps the four corners intact, and tiles the edges and center. The frame is drawn inside the node's full box, including its padding. |

Text and image boxes use their authored `gui_width` and `gui_height`. Content
is clipped at the content box edges. Changing the text, style, or image
keeps the box the same size. A button can hold its text, border, and click
event on the same node. To show both text and an image, give each its own box.

## Mouse input

Call `gui::hover_roots(reg, view, point)` once per frame, even when the mouse
hasn't moved. Call `gui::click_roots(reg, view, point)` when a click occurs.
Each call returns the first eligible target or `eecs::invalid_eid` on a miss.
The event source is `eecs::invalid_eid`.

`draw_roots` draws visible, valid roots by ascending `gui_draw_order` (an
`int`, default 0), breaking ties by entity ID. Input follows the reverse
order. A root with `gui_modal : bool = "true"` blocks input to every root
behind it, even when the pointer is outside its bounds. Roots in front
remain interactive. `gui::top_modal(reg)` returns the frontmost such root
or `eecs::invalid_eid` when none is active.

### Hover events

Set `gui_hoverable` to `true` and supply at least one nonempty event name.
All three event components are optional strings.

| Component | When the event fires |
| --- | --- |
| `gui_hover_exit_event` | Once on the previous target when it loses hover. |
| `gui_hover_enter_event` | Once on the new target when it gains hover. |
| `gui_hover_event` | On each call with a target, including the first. |

`hover_roots` dispatches events in the order above and maintains the
`gui_hovered` tag on the current target in each registry. Hiding a target
or opening a modal above it triggers an exit on the next call.

### Single-root input

`hit_top` returns the topmost visible entity under a point. `hit_all` returns
all visible hits in front-to-back order. Both use clipped screen rectangles.

`hover_top` emits only the continuous `gui_hover_event` for one tree.
It leaves the registry's cross-root hover state alone.

Call `click_top` when a click occurs. It finds the topmost eligible entity under
the pointer and emits one event. A handler for the event decides what the click
does. If the handler can change the GUI tree, finish drawing before dispatching
the click.

`hit_top` and `click_top` also accept a list of candidate entities. `hit_top`
can find an entity for highlighting even if it has no click binding. An empty
candidate list matches nothing.

### `gui_clickable`

A `bool` that makes a visible node a candidate for mouse clicks. Defaults to
`false`. Its clickable area is the node's full box, clipped to the view and
its ancestors' content bounds.

### `gui_click_event`

A `str` that names the EECS event to emit. The event targets the node that was
clicked. To receive a click, the node needs a nonempty event name and both
`gui_visible` and `gui_clickable` set to `true`.

