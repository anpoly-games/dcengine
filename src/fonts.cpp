#include <eecs.h>
#include <raylib.h>

#include <string>
#include <vector>

#include "dcengine/fonts.h"

static std::vector<Font> loadedFonts;

void register_fonts(eecs::Registry& reg)
{
    eecs::reg_enter(reg, [&](eecs::EntityId eid, const std::string& font_filename, int font_base_size)
    {
        constexpr auto fontComponent = COMPID(Font, font_loaded);
        const std::string entName = "font:" + std::to_string(font_base_size) + ":" + font_filename;
        const auto fontEid = eecs::find_entity(reg, entName.c_str());
        if (fontEid != eecs::invalid_eid)
        {
            eecs::query_component(reg, fontEid, [&](Font font)
            {
                eecs::set_component(reg, eid, fontComponent, font);
            }, fontComponent);
            return;
        }

        Font font{};
        if (!font_filename.empty() && font_base_size > 0)
            font = LoadFontEx(font_filename.c_str(), font_base_size, nullptr, 0);

        if (IsFontValid(font) && IsTextureValid(font.texture))
        {
            loadedFonts.push_back(font);
            eecs::create_entity_wrap(reg, entName.c_str()).set(fontComponent, font);
            eecs::set_component(reg, eid, fontComponent, font);
            return;
        }

        if (font.glyphs || font.recs || font.texture.id != 0)
            UnloadFont(font);
        TraceLog(LOG_WARNING, "Could not load GUI font for entity %u (font '%s', base size %d)",
                 static_cast<unsigned>(eid), font_filename.c_str(), font_base_size);
    }, COMPID(const std::string, font_filename), COMPID(const int, font_base_size));
}

void unload_fonts()
{
    for (const auto font : loadedFonts)
        UnloadFont(font);
    loadedFonts.clear();
}
