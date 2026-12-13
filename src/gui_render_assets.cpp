#include <dcengine/gui_render_assets.h>

#include <dcengine/ui.h>
#include <eecs.h>
#include <raylib.h>

#include <string>
#include <utility>

namespace gui
{
RenderAssets::~RenderAssets()
{
    clear();
}

void RenderAssets::clear()
{
    for (const auto& [key, border] : borders)
        for (const auto slice : border.rects)
            UnloadTexture(slice);
    for (const auto& [path, image] : images)
        UnloadTexture(image);
    for (const auto& [key, font] : fonts)
        UnloadFont(font);
    borders.clear();
    images.clear();
    fonts.clear();
}

const NineRect* RenderAssets::load_border(eecs::EntityWrap asset)
{
    const auto path = asset.get_or(COMPID(std::string, texture_filename), {});
    const int slice = asset.get_or(COMPID(int, gui_border_slice_size), 0);
    if (!path.empty() && slice > 0)
    {
        const auto key = std::pair{path, slice};
        if (const auto found = borders.find(key); found != borders.end())
            return &found->second;

        const Image source = LoadImage(path.c_str());
        if (IsImageValid(source))
        {
            const NineRect* border = nullptr;
            if (slice <= (source.width - 1) / 2 && slice <= (source.height - 1) / 2)
                border = &borders.emplace(key, create_9rect(source, slice)).first->second;
            UnloadImage(source);
            if (border)
                return border;
        }
    }
    TraceLog(LOG_WARNING, "Could not load gui_border asset %u (texture '%s', slice size %d)",
             static_cast<unsigned>(asset.eid), path.c_str(), slice);
    return nullptr;
}

Texture2D RenderAssets::load_image(eecs::EntityWrap asset)
{
    const auto path = asset.get_or(COMPID(std::string, texture_filename), {});
    if (path.empty())
    {
        TraceLog(LOG_WARNING, "gui_image asset %u is missing texture_filename", static_cast<unsigned>(asset.eid));
        return {};
    }
    if (const auto found = images.find(path); found != images.end())
        return found->second;

    const Texture2D texture = LoadTexture(path.c_str());
    if (IsTextureValid(texture))
        images.emplace(path, texture);
    else
        TraceLog(LOG_WARNING, "Could not load gui_image asset %u (texture '%s')", static_cast<unsigned>(asset.eid), path.c_str());
    return texture;
}

const Font* RenderAssets::load_font(eecs::EntityWrap asset)
{
    const auto path = asset.get_or(COMPID(std::string, font_filename), {});
    const int base_size = asset.get_or(COMPID(int, font_base_size), 0);
    if (!path.empty() && base_size > 0)
    {
        const auto key = std::pair{path, base_size};
        if (const auto found = fonts.find(key); found != fonts.end())
            return &found->second;

        const Font font = LoadFontEx(path.c_str(), base_size, nullptr, 0);
        if (font.texture.id != GetFontDefault().texture.id)
        {
            if (IsFontValid(font) && IsTextureValid(font.texture))
                return &fonts.emplace(key, font).first->second;

            if (font.glyphs || font.recs || font.texture.id != 0)
                UnloadFont(font);
        }
    }
    TraceLog(LOG_WARNING, "Could not load GUI font asset %u (font '%s', base size %d)",
             static_cast<unsigned>(asset.eid), path.c_str(), base_size);
    return nullptr;
}
}
