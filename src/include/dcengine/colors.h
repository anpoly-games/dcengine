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

inline Color vec2col(vec3f in)
{
    return Color{
        uint8_t(clamp(in.x * 255.f, 0.f, 255.f)),
        uint8_t(clamp(in.y * 255.f, 0.f, 255.f)),
        uint8_t(clamp(in.z * 255.f, 0.f, 255.f)),
        255
    };
}

inline vec3f col2xyz(Color col)
{
    vec3f lin = col2vec(col);
    vec3f m0{0.4124564f, 0.3575761f, 0.1804375f};
    vec3f m1{0.2126729f, 0.7151522f, 0.0721750f};
    vec3f m2{0.0193339f, 0.1191920f, 0.9503041f};
    float X = m0.dot(lin);
    float Y = m1.dot(lin);
    float Z = m2.dot(lin);
    return vec3f{X, Y, Z};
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

inline Color xyz2lrgb(vec3f xyz)
{
    // inverse of m0/m1/m2 from col2xyz
    vec3f im0{3.240455,  -1.537139,  -0.498532};
    vec3f im1{-0.969266, 1.876011,   0.041556};
    vec3f im2{0.055643,  -0.204026,   1.057225};
    float R = im0.dot(xyz);
    float G = im1.dot(xyz);
    float B = im2.dot(xyz);
    return vec2col(vec3f(R, G, B));
}

inline vec3f col2lab(Color col)
{
    return xyz2lab(col2xyz(col));
}

inline Color lab2lrgb(vec3f lab)
{
    return xyz2lrgb(lab2xyz(lab));
}

