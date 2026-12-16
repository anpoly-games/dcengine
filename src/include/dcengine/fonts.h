#pragma once

namespace eecs
{
struct Registry;
}

void register_fonts(eecs::Registry& reg);
void unload_fonts();
