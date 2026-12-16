#pragma once
// A small CPU canvas (RGBA, straight alpha) with anti-aliased thick polylines and text.
// Used for the VR overlay layers and for the desktop preview.

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace dfz
{
struct Colour
{
    float r = 1, g = 1, b = 1, a = 1;

    static Colour fromArgb (uint32_t argb, float alpha = 1.0f)
    {
        return { ((argb >> 16) & 255) / 255.0f, ((argb >> 8) & 255) / 255.0f, (argb & 255) / 255.0f, alpha };
    }

    Colour withAlpha (float alpha) const { return { r, g, b, alpha }; }
};

struct Point { float x, y; };

enum class Align { left, centre, right };

class Canvas
{
public:
    Canvas (int width, int height);

    int width() const { return w; }
    int height() const { return h; }
    const uint8_t* pixels() const { return rgba.data(); }
    uint8_t* pixels() { return rgba.data(); }

    void clear (Colour c = { 0, 0, 0, 0 });
    void fillRect (float x, float y, float width, float height, Colour c);
    void fillRoundedRect (float x, float y, float width, float height, float radius, Colour c);

    /** Anti-aliased polyline of the given width in pixels. Joints are not double-blended. */
    void drawPolyline (const std::vector<Point>& points, float lineWidth, Colour c);
    void drawLine (Point a, Point b, float lineWidth, Colour c) { drawPolyline ({ a, b }, lineWidth, c); }

    /** Fills below the polyline with a vertical fade: alphaTop at the line, 0 after fadeDepth
        pixels (or at baseY, whichever comes first). */
    void fillUnder (const std::vector<Point>& points, float baseY, float fadeDepth, Colour c, float alphaTop);

    /** Bakes the glyphs for these sizes now, so text can then be drawn from several threads. */
    static void prepareFontSizes (std::initializer_list<int> sizes);

    /** Draws text with its baseline at y. Returns the width in pixels. */
    float drawText (const std::string& text, float x, float y, float sizePx, Colour c, Align align = Align::left);
    static float textWidth (const std::string& text, float sizePx);

    /** Alpha-composites another canvas onto this one at an offset. */
    void composite (const Canvas& src, int dx, int dy, float opacity = 1.0f);

    void blendPixel (int x, int y, Colour c, float coverage);

private:
    int w, h;
    std::vector<uint8_t> rgba;
    std::vector<uint8_t> mask;   // coverage scratch for polylines
    int dirtyMinY, dirtyMaxY;  // rows touched since the last clear()

    void markDirty (int, int y)
    {
        if (y < dirtyMinY) dirtyMinY = y;
        if (y > dirtyMaxY) dirtyMaxY = y;
    }
};
} // namespace dfz
