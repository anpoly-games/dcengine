#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <eecs.h>
#include <edat.h>
#include <parsers.h>
#include <float.h>
#include <unordered_set>

#include "dcengine/math.h"
#include "dcengine/cam.h"
#include "dcengine/tags.h"
#include "dcengine/renderer.h"
#include "dcengine/prefabs.h"
#include "dcengine/colors.h"

static bool usePalette = true;

void register_cam(eecs::Registry& reg)
{
    eecs::reg_system(reg, [&](eecs::EntityId eid, vec3f& position, vec3f& direction, const Camera&)
    {
        eecs::query_entities(reg, [&](eecs::EntityId plEid, const vec3f& ppos, const vec3f& pdir, Tag player)
        {
            position = move_to_vec<vec3f>(position, ppos + vec3f{0.f, 0.4f, 0.f}, GetFrameTime(), eecs::get_comp_or(reg, eid, COMPID(float, cam_moveSpeed), FLT_MAX));
            const float maxTime = 0.2f;
            float timeSinceHit = eecs::get_comp_or(reg, plEid, COMPID(float, timeSinceHit), maxTime);
            float vAngle = timeSinceHit < maxTime ? sinf(timeSinceHit / maxTime * PI) * 0.2f : 0.f;
            float curAngle = atan2f(direction.x, direction.z);
            const float targAngle = atan2f(pdir.x, pdir.z);
            if (fabsf(targAngle - curAngle) > PI)
                curAngle += sign(targAngle - curAngle) * PI * 2.f;
            curAngle = move_to(curAngle, targAngle, GetFrameTime(), eecs::get_comp_or(reg, eid, COMPID(float, cam_rotSpeed), FLT_MAX));
            direction = vec3f{sinf(curAngle) * cosf(vAngle), sinf(vAngle), cosf(curAngle) * cosf(vAngle)};
        }, COMPS(position, direction, player));
    }, COMPS(position, direction, camera));


    eecs::reg_system(reg, [&](eecs::EntityId eid, Camera& camera, const vec3f& position, const vec3f& direction, float cam_backOffset)
    {
        camera.position = toRLVec3(position - direction * cam_backOffset);
        camera.target = toRLVec3(position + direction);
        camera.up = Vector3{0.f, 1.f, 0.f};
    }, COMPS(camera, position, direction, cam_backOffset));
    eecs::reg_system(reg, [&](eecs::EntityId eid, Camera& camera, float cam_wideAngle, float cam_normalAngle)
    {
        if (IsKeyPressed(KEY_C))
        {
            if (camera.fovy == cam_normalAngle)
                camera.fovy = cam_wideAngle;
            else
                camera.fovy = cam_normalAngle;
        }
    }, COMPS(camera, cam_wideAngle, cam_normalAngle));

    eecs::reg_system(reg, [&](eecs::EntityId eid, float& cam_ambientOverride, float cam_defLightStr)
    {
        if (IsKeyPressed(KEY_L))
        {
            if (eecs::has_comp(reg, eid, COMPID(float, light_strength)))
            {
                eecs::del_component(reg, eid, COMPID(float, light_strength));
                cam_ambientOverride = 1.f;
            }
            else
            {
                eecs::set_component(reg, eid, COMPID(float, light_strength), cam_defLightStr);
                cam_ambientOverride = 0.f;
            }
        }
    }, COMPS(cam_ambientOverride, cam_defLightStr));

    eecs::reg_enter(reg, [&](eecs::EntityId eid, int cam_resWidth, int cam_resHeight)
    {
        RenderTexture2D renderTex = LoadRenderTexture(cam_resWidth, cam_resHeight);
        eecs::set_component(reg, eid, COMPID(RenderTexture2D, renderTex), renderTex);
    }, COMPS(cam_resWidth, cam_resHeight));

    eecs::reg_enter(reg, [&](eecs::EntityId eid, int cam_resWidth, int cam_resHeight, int cam_msaa)
    {
        RenderTexture2D renderTexMSAA = LoadRenderTexture(cam_resWidth * cam_msaa, cam_resHeight * cam_msaa);
        eecs::set_component(reg, eid, COMPID(RenderTexture2D, renderTexMSAA), renderTexMSAA);
    }, COMPS(cam_resWidth, cam_resHeight, cam_msaa));

    load_prefabs_from_file(reg, "res/prefabs/cam.edat");
}

void begin_cam(eecs::Registry& reg)
{
    if (IsKeyPressed(KEY_P) && false)
        usePalette = !usePalette;

    eecs::query_entities(reg, [&](eecs::EntityId eid, RenderTexture2D& renderTex)
    {
        bool hasMSAA = eecs::query_components(reg, eid, [&](RenderTexture2D& renderTexMSAA)
        {
            BeginTextureMode(renderTexMSAA);
        }, COMPS(renderTexMSAA));
        if (!hasMSAA)
            BeginTextureMode(renderTex);
    }, COMPS(renderTex));
    eecs::query_entities(reg, [&](eecs::EntityId eid, const Camera& camera)
    {
        if (!eecs::has_comp(reg, eid, COMPID(RenderTexture2D, renderTex)))
            BeginDrawing();
        Color clearColor = BLACK;
        eecs::query_entities(reg, [&](eecs::EntityId, const vec4f& clear_color)
        {
            clearColor = ColorFromNormalized(toRLVec4(clear_color));
        }, COMPS(clear_color));
        ClearBackground(clearColor);
        BeginMode3D(camera);
    }, COMPS(camera));
}

void end_cam(eecs::Registry& reg)
{
    eecs::query_entities(reg, [&](eecs::EntityId eid, const Camera& camera)
    {
        EndMode3D();
    }, COMPS(camera));
    eecs::query_entities(reg, [&](eecs::EntityId, RenderTexture2D& renderTex)
    {
        EndTextureMode();
    }, COMPS(renderTex));
    eecs::query_entities(reg, [&](eecs::EntityId, RenderTexture2D& renderTex, RenderTexture2D& renderTexMSAA)
    {
        SetTextureFilter(renderTexMSAA.texture, TEXTURE_FILTER_BILINEAR);
        Rectangle sourceRect = torect(0, 0, renderTexMSAA.texture.width, -renderTexMSAA.texture.height);
        Rectangle destRect = torect(0, 0, renderTex.texture.width, renderTex.texture.height);
        BeginTextureMode(renderTex);
            ClearBackground(BLACK);
            Camera2D screenCam = {0};
            screenCam.zoom = 1.f;
            BeginMode2D(screenCam);
                DrawTexturePro(renderTexMSAA.texture, sourceRect, destRect, {0.f, 0.f}, 0.f, WHITE);
            EndMode2D();
        EndTextureMode();
    }, COMPS(renderTex, renderTexMSAA));
}

static Color veci2col(vec3i in)
{
    return Color{
        uint8_t(clamp(in.x, 0, 255)),
        uint8_t(clamp(in.y, 0, 255)),
        uint8_t(clamp(in.z, 0, 255)),
        255
    };
}

static Color apply_palette(Color rgb, const std::vector<Color>& palette, const std::vector<uint8_t>& lookup,
                           int divisor, int levels)
{
    const int r = rgb.r / divisor;
    const int g = rgb.g / divisor;
    const int b = rgb.b / divisor;
    return palette[lookup[(r * levels + g) * levels + b]];
}

static void dither_palette(Image rimg, const std::vector<Color>& palette, const std::vector<uint8_t>& lookup,
                           int divisor, int levels)
{
    std::vector<vec3f> pixels;
    for (int y = 0; y < rimg.height; ++y)
        for (int x = 0; x < rimg.width; ++x)
        {
            Color col = ((Color*)rimg.data)[y * rimg.width + x];
            pixels.push_back(col2vec(col));
        }
    for (int y = 0; y < rimg.height; ++y)
        for (int x = 0; x < rimg.width; ++x)
        {
            vec3f col = pixels[y * rimg.width + x];
            Color bcol = vec2col(col);
            Color quant = apply_palette(bcol, palette, lookup, divisor, levels);
            vec3f err = (col - col2vec(quant)) / 8.f;
            ((Color*)rimg.data)[y * rimg.width + x] = quant;
            if (x < rimg.width - 1)
            {
                pixels[(y + 0) * rimg.width + (x + 1)] += err;
                if (x < rimg.width - 2)
                    pixels[(y + 0) * rimg.width + (x + 2)] += err;
            }
            if (y < rimg.height - 1)
            {
                if (x > 0)
                    pixels[(y + 1) * rimg.width + (x - 1)] += err;
                pixels[(y + 1) * rimg.width + (x + 0)] += err;
                if (x < rimg.width - 1)
                    pixels[(y + 1) * rimg.width + (x + 1)] += err;
                if (y < rimg.height - 2)
                    pixels[(y + 2) * rimg.width + (x + 0)] += err;
            }
        }
}

static void quantize_frame(Image image, const std::vector<Color>& palette, const std::vector<uint8_t>& lookup,
                           int divisor, int levels)
{
    std::unordered_set<int> exactColors;
    for (const auto color : palette)
        exactColors.insert(ColorToInt({color.r, color.g, color.b, 255}));

    auto* pixels = static_cast<Color*>(image.data);
    for (int i = 0; i < image.width * image.height; ++i)
    {
        auto& pixel = pixels[i];
        if (!exactColors.contains(ColorToInt({pixel.r, pixel.g, pixel.b, 255})))
        {
            const auto mapped = apply_palette(pixel, palette, lookup, divisor, levels);
            pixel = {mapped.r, mapped.g, mapped.b, pixel.a};
        }
    }
}
void pre_render_cam(eecs::Registry& reg)
{
    eecs::query_entities(reg, [&](eecs::EntityId eid, RenderTexture2D& renderTex)
    {
        eecs::query_entities(reg, [&](eecs::EntityId, const std::vector<Color>& cam_palette,
                                      const std::vector<uint8_t>& cam_col2palette, int cam_paletteResDiv)
        {
            if (!usePalette)
                return;
            Image rimg = LoadImageFromTexture(renderTex.texture);
            dither_palette(rimg, cam_palette, cam_col2palette, cam_paletteResDiv, 256 / cam_paletteResDiv);
            bool hasImg = eecs::query_components(reg, eid, [&](Image& renderTex_dithered)
            {
                UnloadImage(renderTex_dithered);
                renderTex_dithered = rimg;
            }, COMPS(renderTex_dithered));
            if (!hasImg)
                eecs::set_component(reg, eid, COMPID(Image, renderTex_dithered), rimg);
        }, COMPS(cam_palette, cam_col2palette, cam_paletteResDiv));
    }, COMPS(renderTex));
}

void render_cam(eecs::Registry& reg)
{
    eecs::query_entities(reg, [&](eecs::EntityId eid, RenderTexture2D& renderTex, float cam_resMult)
    {
        bool hasRtex = false;
        eecs::query_entities(reg, [&](eecs::EntityId eid, RenderTexture2D& window_rtex)
        {
            hasRtex = true;
        }, COMPS(window_rtex));
        eecs::query_entities(reg, [&](eecs::EntityId, float window_scaleFactor)
        {
            ClearBackground(BLACK);
            Camera2D screenCam = {0};
            screenCam.zoom = 1.f;
            float scaleFactor = hasRtex ? 1.f : window_scaleFactor;

            BeginMode2D(screenCam);
                Rectangle sourceRect = torect(0, 0, renderTex.texture.width, -renderTex.texture.height);
                vec2i rtexPos = eecs::get_comp_or(reg, eid, COMPID(vec2i, cam_rtexPos), vec2i{0, 0});
                Rectangle destRect = torect(rtexPos.x, rtexPos.y, renderTex.texture.width * cam_resMult * scaleFactor, renderTex.texture.height * cam_resMult * scaleFactor);

                bool hasPalette = false;
                eecs::query_entities(reg, [&](eecs::EntityId, const std::vector<Color>& cam_palette,
                                              const std::vector<uint8_t>& cam_col2palette, int cam_paletteResDiv)
                {
                    if (!usePalette)
                        return;
                    eecs::query_components(reg, eid, [&](Image& renderTex_dithered)
                    {
                        hasPalette = true;
                        static Texture2D dith = LoadTextureFromImage(renderTex_dithered);
                        UpdateTexture(dith, renderTex_dithered.data);
                        DrawTexturePro(dith, sourceRect, destRect, {0.f, 0.f}, 0.f, WHITE);
                    }, COMPS(renderTex_dithered));
                }, COMPS(cam_palette, cam_col2palette, cam_paletteResDiv));

                if (!hasPalette)
                    DrawTexturePro(renderTex.texture, sourceRect, destRect, {0.f, 0.f}, 0.f, WHITE);
            EndMode2D();
        }, COMPS(window_scaleFactor));
    }, COMPS(renderTex, cam_resMult));
}

void begin_postcam(eecs::Registry& reg)
{
    bool hasRtex = false;
    eecs::query_entities(reg, [&](eecs::EntityId eid, RenderTexture2D& window_rtex)
    {
        BeginTextureMode(window_rtex);
        ClearBackground(BLACK);
        hasRtex = true;
    }, COMPS(window_rtex));

    if (!hasRtex)
        BeginDrawing();
}

void end_postcam(eecs::Registry& reg)
{
    bool hasRtex = false;
    eecs::query_entities(reg, [&](eecs::EntityId eid, float window_width, float window_height, float window_scaleFactor, RenderTexture2D& window_rtex)
    {
        EndTextureMode();
        if (usePalette)
        {
            eecs::query_entities(reg, [&](eecs::EntityId, const std::vector<Color>& cam_palette,
                                          const std::vector<uint8_t>& cam_col2palette, int cam_paletteResDiv)
            {
                const Image image = LoadImageFromTexture(window_rtex.texture);
                quantize_frame(image, cam_palette, cam_col2palette, cam_paletteResDiv, 256 / cam_paletteResDiv);
                UpdateTexture(window_rtex.texture, image.data);
                UnloadImage(image);
            }, COMPS(cam_palette, cam_col2palette, cam_paletteResDiv));
        }
        hasRtex = true;
        Camera2D screenCam = {0};
        screenCam.zoom = 1.f;
        BeginMode2D(screenCam);
            Rectangle sourceRect = torect(0, 0, window_rtex.texture.width, -window_rtex.texture.height);
            Rectangle destRect = torect(0, 0, window_rtex.texture.width * window_scaleFactor, window_rtex.texture.height * window_scaleFactor);
            DrawTexturePro(window_rtex.texture, sourceRect, destRect, {0.f, 0.f}, 0.f, WHITE);
        EndMode2D();
    }, COMPS(window_width, window_height, window_scaleFactor, window_rtex));
    EndDrawing();
}

vec2i get_cam_wh(eecs::Registry& reg)
{
    int width = GetScreenWidth();
    int height = GetScreenHeight();
    eecs::query_entities(reg, [&](eecs::EntityId, float window_scaleFactor)
    {
        eecs::query_entities(reg, [&](eecs::EntityId, int cam_resWidth, int cam_resHeight, float cam_resMult)
        {
            width = cam_resWidth * cam_resMult * window_scaleFactor;
            height = cam_resHeight * cam_resMult * window_scaleFactor;
        }, COMPS(cam_resWidth, cam_resHeight, cam_resMult));
    }, COMPS(window_scaleFactor));
    return {width, height};
}

Vector3 GetWorldToScreen3dEx(eecs::Registry& reg, Vector3 position, Camera camera)
{
    const vec2i cam_wh = get_cam_wh(reg);
    // Calculate projection matrix (from perspective instead of frustum
    int width = cam_wh.x;
    int height = cam_wh.y;

    Matrix matProj = MatrixIdentity();

    if (camera.projection == CAMERA_PERSPECTIVE)
    {
        // Calculate projection matrix from perspective
        matProj = MatrixPerspective(camera.fovy*DEG2RAD, ((double)width/(double)height), rlGetCullDistanceNear(), rlGetCullDistanceFar());
    }
    else if (camera.projection == CAMERA_ORTHOGRAPHIC)
    {
        double aspect = (double)width/(double)height;
        double top = camera.fovy/2.0;
        double right = top*aspect;

        // Calculate projection matrix from orthographic
        matProj = MatrixOrtho(-right, right, -top, top, rlGetCullDistanceNear(), rlGetCullDistanceFar());
    }

    // Calculate view matrix from camera look at (and transpose it)
    Matrix matView = MatrixLookAt(camera.position, camera.target, camera.up);

    // TODO: Why not use Vector3Transform(Vector3 v, Matrix mat)?

    // Convert world position vector to quaternion
    Quaternion worldPos = { position.x, position.y, position.z, 1.0f };

    // Transform world position to view
    worldPos = QuaternionTransform(worldPos, matView);

    // Transform result to projection (clip space position)
    worldPos = QuaternionTransform(worldPos, matProj);

    // Calculate normalized device coordinates (inverted y)
    Vector3 ndcPos = { worldPos.x/worldPos.w, -worldPos.y/worldPos.w, worldPos.z/worldPos.w };

    // Calculate 2d screen position vector
    Vector2 screenPosition = { (ndcPos.x + 1.0f)/2.0f*(float)width, (ndcPos.y + 1.0f)/2.0f*(float)height };

    return Vector3{screenPosition.x, screenPosition.y, worldPos.w};
}

