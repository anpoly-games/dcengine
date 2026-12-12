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
    borders.clear();
    images.clear();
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
}
