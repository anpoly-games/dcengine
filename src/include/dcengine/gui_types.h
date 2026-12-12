#pragma once

namespace gui
{
enum class LayoutDirection { Row, Column };
enum class SizingMode { Fixed, Fit, Percent };
enum class Justification { Start, Center, End };

// Used by gui_width and gui_height. The value is a length for Fixed and a
// percentage for Percent. Fit measures the contents instead.
struct Sizing
{
    SizingMode mode;
    float value = 0.0f;
};

struct Margin
{
    enum class Mode { Length, Auto };
    Mode mode = Mode::Length;
    float value = 0.0f;

    Margin() = default;
    Margin(float length) : value(length) {}
    static Margin automatic() { Margin result; result.mode = Mode::Auto; return result; }
};

struct Margins
{
    Margin left, right, top, bottom;
};

}
