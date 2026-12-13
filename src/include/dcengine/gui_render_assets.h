#pragma once

#include <map>
#include <string>
#include <unordered_map>
#include <utility>

namespace eecs
{
struct EntityWrap;
struct Registry;
}

#include <dcengine/ui.h>

namespace gui
{
// Owns GUI image textures, nine-slice borders, and fonts. Clear the cache
// or destroy it before closing the graphics context.
class RenderAssets
{
public:
    RenderAssets() = default;
    RenderAssets(const RenderAssets&) = delete;
    RenderAssets& operator=(const RenderAssets&) = delete;
    ~RenderAssets();

    // Load the supplied asset entity's texture on a cache miss.
    // Images are cached by texture_filename. Borders are cached by filename and
    // slice size. Asset entities with the same key share the cached textures.
    // Return nullptr or an empty texture if the asset fails to load.
    const NineRect* load_border(eecs::EntityWrap asset);
    Texture2D load_image(eecs::EntityWrap asset);

    // Cache fonts by font_filename and font_base_size. Return nullptr on failure.
    const Font* load_font(eecs::EntityWrap asset);
    void clear();

private:
    std::map<std::pair<std::string, int>, NineRect> borders;
    std::unordered_map<std::string, Texture2D> images;
    std::map<std::pair<std::string, int>, Font> fonts;
};
}
