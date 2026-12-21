#include <eecs.h>
#include <raylib.h>
#include <math.h>
#include <filesystem>
#include <cstring>

#include "dcengine/textures.h"
#include "dcengine/tags.h"
#include "dcengine/math.h"

namespace fs = std::filesystem;

void register_textures(eecs::Registry& reg)
{
    eecs::reg_enter(reg, [&](eecs::EntityId eid, const std::string& texture_filename)
    {
        std::string entName = TextFormat("tex:%s", texture_filename.c_str());
        eecs::EntityId texEid = eecs::find_entity(reg, entName.c_str());
        if (texEid == eecs::invalid_eid)
        {
            Image img = LoadImage(texture_filename.c_str());
            const size_t extPos = texture_filename.find_last_of('.');
            if (extPos != std::string::npos)
            {
                int mip = 1;
                std::string sansExt = texture_filename.substr(0, extPos);
                std::string extension = texture_filename.substr(extPos, std::string::npos);
                auto mipFname = [&](int mip) -> std::string { return sansExt + "_mip0" + std::to_string(mip) + extension; };
                int wd = img.width;
                int ht = img.height;
                int mipSize = GetPixelDataSize(wd, ht, img.format);
                while ((wd != 1) || (ht != 1))
                {
                    if (wd != 1) wd /= 2;
                    if (ht != 1) ht /= 2;
                    if (wd < 1) wd = 1;
                    if (ht < 1) ht = 1;
                    mipSize += GetPixelDataSize(wd, ht, img.format); // We assume same format
                    mip++;
                }

                // Same loop, but now we actually load and copy the data copy from rtextures.c
                if (mip > 1)
                {
                    void *temp = RL_CALLOC(mipSize, 1);
                    memcpy(temp, img.data, GetPixelDataSize(img.width, img.height, img.format));
                    RL_FREE(img.data);
                    img.data = temp;
                    img.mipmaps = mip;

                    // Pointer to allocated memory point where store next mipmap level data
                    unsigned char *nextmip = (unsigned char *)img.data;

                    wd = img.width;
                    ht = img.height;
                    mipSize = GetPixelDataSize(wd, ht, img.format);
                    Image imCopy = ImageCopy(img);

                    for (int m = 1; m < mip; ++m)
                    {
                        nextmip += mipSize;

                        wd /= 2;
                        ht /= 2;

                        if (wd < 1) wd = 1;
                        if (ht < 1) ht = 1;

                        mipSize = GetPixelDataSize(wd, ht, img.format);
                        if (fs::exists(mipFname(m)))
                        {
                            Image mipImage = LoadImage(mipFname(m).c_str());

                            assert(mipImage.format == img.format);
                            assert(mipImage.width == wd);
                            assert(mipImage.height == ht);

                            memcpy(nextmip, mipImage.data, mipSize);

                            UnloadImage(imCopy);
                            imCopy = ImageCopy(mipImage);

                            UnloadImage(mipImage);
                        }
                        else
                        {
                            ImageResize(&imCopy, wd, ht);
                            memcpy(nextmip, imCopy.data, mipSize);
                        }
                    }
                    UnloadImage(imCopy);
                }
            }
            Texture2D tex = LoadTextureFromImage(img);
            SetTextureFilter(tex, TEXTURE_FILTER_POINT);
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

