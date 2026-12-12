#pragma once

#include <string>
#include <eecs.h>
#include <dcengine/gui_types.h>

namespace gui
{
// Compute sizes for the GUI subtree and write each descendant's gui_local_position
// as an offset from its immediate parent's outer top-left corner.
// Drawing and hit testing use the root's optional screen_position, defaulting to (0, 0).
//
// reg is the registry that contains the GUI entities and receives the computed layout.
// root is the ID of the entity whose subtree to lay out, including the root itself.
// messages is a caller-owned string that layout clears on entry and fills with any errors.
// Returns 0 on success or 1 on failure.
int layout(eecs::Registry& reg, eecs::EntityId root, std::string& messages);
}
