#include <eecs.h>
#include <raylib.h>
#include <math.h>

#include "dcengine/textures.h"
#include "dcengine/tags.h"
#include "dcengine/math.h"

void register_textures(eecs::Registry& reg)
{
    eecs::reg_enter(reg, [&](eecs::EntityId eid, const std::string& texture_filename)
    {
        std::string entName = TextFormat("tex:%s", texture_filename.c_str());
        eecs::EntityId texEid = eecs::find_entity(reg, entName.c_str());
        if (texEid == eecs::invalid_eid)
        {
            Texture2D tex = LoadTexture(texture_filename.c_str());
            eecs::create_entity_wrap(reg, entName.c_str())
                .set(COMPID(Texture2D, texture), tex);
            eecs::set_component(reg, eid, COMPID(Texture2D, texture_diff), tex);
        }
        else
        {
            eecs::query_component(reg, texEid, [&](Texture2D texture)
            {
                eecs::set_component(reg, eid, COMPID(Texture2D, texture_diff), texture);
            }, COMPID(Texture2D, texture));
        }
    }, COMPID(const std::string, texture_filename));
    eecs::reg_enter(reg, [&](eecs::EntityId eid, const std::string& texture_filename, Tag texture_hasOutline)
    {
        std::string entName = TextFormat("tex_outline:%s", texture_filename.c_str());
        eecs::EntityId texEid = eecs::find_entity(reg, entName.c_str());
        if (texEid == eecs::invalid_eid)
        {
            Image img = LoadImage(texture_filename.c_str());

            Image grown = ImageFromChannel(img, 3);
            float growKernel[9] = {0.f, 1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 1.f, 0.f};
            ImageKernelConvolution(&grown, growKernel, 9);
            Image grownWithAlpha = ImageCopy(grown);
            ImageAlphaMask(&grownWithAlpha, grown);

            Texture2D outlineTex = LoadTextureFromImage(grownWithAlpha);

            eecs::create_entity_wrap(reg, entName.c_str())
                .set(COMPID(Texture2D, texture), outlineTex);
            eecs::set_component(reg, eid, COMPID(Texture2D, texture_outline), outlineTex);

            UnloadImage(img);
            UnloadImage(grown);
            UnloadImage(grownWithAlpha);
        }
        else
        {
            eecs::query_component(reg, texEid, [&](Texture2D texture)
            {
                eecs::set_component(reg, eid, COMPID(Texture2D, texture_outline), texture);
            }, COMPID(Texture2D, texture));
        }
    }, COMPS(texture_filename, texture_hasOutline));
    eecs::reg_enter(reg, [&](eecs::EntityId eid, const std::string& texture_emissiveFilename)
    {
        std::string entName = TextFormat("tex:%d", texture_emissiveFilename.c_str());
        eecs::EntityId texEid = eecs::find_entity(reg, entName.c_str());
        if (texEid == eecs::invalid_eid)
        {
            Texture2D tex = LoadTexture(texture_emissiveFilename.c_str());
            eecs::create_entity_wrap(reg, entName.c_str())
                .set(COMPID(Texture2D, texture), tex);
            eecs::set_component(reg, eid, COMPID(Texture2D, texture_emissive), tex);
        }
        else
        {
            eecs::query_component(reg, texEid, [&](Texture2D texture)
            {
                eecs::set_component(reg, eid, COMPID(Texture2D, texture_emissive), texture);
            }, COMPID(Texture2D, texture));
        }
    }, COMPID(const std::string, texture_emissiveFilename));
}

