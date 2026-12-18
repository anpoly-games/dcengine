#pragma once

inline bool operator==(const Color& lhs, const Color& rhs)
{
    return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
}

inline bool operator!=(const Color& lhs, const Color& rhs)
{
    return !(lhs == rhs);
}

inline uint8_t c8bit_4bit(uint8_t c8)
{
    return uint8_t(((int)c8 + 8) / 17);
}

inline uint8_t c4bit_8bit(uint8_t c4)
{
    return (c4 << 4) | c4;
}

inline Color col2_12bit(Color in)
{
    return Color{
        c4bit_8bit(c8bit_4bit(in.r)),
        c4bit_8bit(c8bit_4bit(in.g)),
        c4bit_8bit(c8bit_4bit(in.b)),
        in.a};
}

inline Color col2halfbrite(Color in)
{
    return Color{
        c4bit_8bit(c8bit_4bit(in.r) >> 1),
        c4bit_8bit(c8bit_4bit(in.g) >> 1),
        c4bit_8bit(c8bit_4bit(in.b) >> 1),
        in.a};
}

inline vec3f col2vec(Color in)
{
    return vec3f{
        float(in.r) / 255.f,
        float(in.g) / 255.f,
        float(in.b) / 255.f
    };
}

constexpr float kColorGamma = 2.4f;

inline vec3f srgb2lrgb(vec3f in)
{
    auto f = [](float c) -> float { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, kColorGamma); };
    return vec3f{
        f(in.x),
        f(in.y),
        f(in.z)};
}

inline vec3f lrgb2srgb(vec3f in)
{
    auto fi = [](float c) -> float { return c <= 0.0031308f ? c * 12.92f : (1.055f * powf(c, 1.f/kColorGamma) - 0.055f); };
    return vec3f{
        fi(in.x),
        fi(in.y),
        fi(in.z)};
}

inline Color vec2col(vec3f in)
{
    return Color{
        uint8_t(clamp(in.x * 255.f, 0.f, 255.f)),
        uint8_t(clamp(in.y * 255.f, 0.f, 255.f)),
        uint8_t(clamp(in.z * 255.f, 0.f, 255.f)),
        255
    };
}

inline vec3f col2lrgb(Color col)
{
    return srgb2lrgb(col2vec(col));
}

inline Color lrgb2col(vec3f in)
{
    return vec2col(lrgb2srgb(in));
}

inline vec3f col2xyz(Color col)
{
    vec3f lin = srgb2lrgb(col2vec(col));
    const mat33f m(
            0.4124564f, 0.3575761f, 0.1804375f,
            0.2126729f, 0.7151522f, 0.0721750f,
            0.0193339f, 0.1191920f, 0.9503041f);
    return m * lin;
}

inline vec3f xyz2oklab(vec3f xyz)
{
    const mat33f m1(
            0.8189330101, 0.3618667424, -0.1288597137,
            0.0329845436, 0.9293118715, 0.0361456387,
            0.0482003018, 0.2643662691, 0.6338517070);

    const mat33f m2(
            0.2104542553, 0.7936177850, -0.0040720468,
            1.9779984951, -2.4285922050, 0.4505937099,
            0.0259040371, 0.7827717662, -0.8086757660);

    const vec3f lms = m1 * xyz;
    const vec3f lms_prime(
            powf(lms.x, 1.f/3.f),
            powf(lms.y, 1.f/3.f),
            powf(lms.z, 1.f/3.f));

    return m2 * lms_prime;
}

inline vec3f oklab2xyz(vec3f oklab)
{

   const mat33f m1i(
           1.227014,  -0.557800,   0.281256,
           -0.040580,   1.112257,  -0.071677,
           -0.076381,  -0.421482,   1.586163);
   const mat33f m2i(
           1.000000,   0.396338,   0.215804,
           1.000000,  -0.105561,  -0.063854,
           1.000000,  -0.089484,  -1.291486);

   const vec3f lms_prime = m2i * oklab;
   const vec3f lms(
           powf(lms_prime.x, 3.f),
           powf(lms_prime.y, 3.f),
           powf(lms_prime.z, 3.f));

   return m1i * lms;
}

constexpr float klab_delta = 6.f / 29.f;

inline vec3f xyz2lab(vec3f xyz)
{
    const float delta3 = powf(klab_delta, 3.f);
    const float delta_m2 = powf(klab_delta, -2.f);

    const vec3f xyz_n{95.0489f, 100.f, 108.8840f};
    auto f = [&](float input) { return input > delta3 ? powf(input, 1.f / 3.f) : (input / 3.f * delta_m2 + 4.f / 29.f); };
    float L = 116.f * f(xyz.x / xyz_n.x) - 16.f;
    float a = 500.f * (f(xyz.x / xyz_n.x) - f(xyz.y / xyz_n.y));
    float b = 200.f * (f(xyz.y / xyz_n.y) - f(xyz.z / xyz_n.z));
    return vec3f{L, a, b};
}

inline vec3f lab2xyz(vec3f lab)
{
    constexpr float delta2 = klab_delta * klab_delta;
    constexpr float delta3 = delta2 * klab_delta;
    const vec3f xyz_n{95.0489f, 100.f, 108.8840f};

    auto finv = [&](float input) { return input > klab_delta ? powf(input, 3.f) : 3.f * delta2 * (input - 4.f / 29.f); };

    float X = xyz_n.x * finv((lab.x + 16.f) / 116.f + lab.y / 500.f);
    float Y = xyz_n.y * finv((lab.x + 16.f) / 116.f);
    float Z = xyz_n.z * finv((lab.x + 16.f) / 116.f - lab.z / 200.f);
    return vec3f{X, Y, Z};
}

inline vec3f xyz2lrgb(vec3f xyz)
{
    // inverse of m0/m1/m2 from col2xyz
    vec3f im0{3.240455,  -1.537139,  -0.498532};
    vec3f im1{-0.969266, 1.876011,   0.041556};
    vec3f im2{0.055643,  -0.204026,   1.057225};
    float R = im0.dot(xyz);
    float G = im1.dot(xyz);
    float B = im2.dot(xyz);
    return vec3f(R, G, B);
}

inline vec3f col2lab(Color col)
{
    return xyz2lab(col2xyz(col));
}

inline Color lab2col(vec3f lab)
{
    return vec2col(lrgb2srgb(xyz2lrgb(lab2xyz(lab))));
}

inline vec3f col2oklab(Color col)
{
    return xyz2oklab(col2xyz(col));
}

