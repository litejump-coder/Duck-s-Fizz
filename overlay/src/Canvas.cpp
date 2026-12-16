#include "Canvas.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

namespace dfz
{
extern const unsigned char fontData[];

namespace
{
    // Baked glyphs per pixel size, for printable ASCII.
    struct GlyphSet
    {
        struct Glyph
        {
            std::vector<uint8_t> bitmap;
            int w = 0, h = 0, xoff = 0, yoff = 0;
            float advance = 0;
        };

        Glyph glyphs[96];
        float scale = 1;
    };

    stbtt_fontinfo& font()
    {
        static stbtt_fontinfo info;
        static bool loaded = [] { return stbtt_InitFont (&info, fontData, stbtt_GetFontOffsetForIndex (fontData, 0)) != 0; }();
        (void) loaded;
        return info;
    }

    const GlyphSet& glyphsFor (int sizePx)
    {
        static std::map<int, std::unique_ptr<GlyphSet>> cache;
        auto& slot = cache[sizePx];

        if (! slot)
        {
            slot = std::make_unique<GlyphSet>();
            auto& f = font();
            slot->scale = stbtt_ScaleForPixelHeight (&f, (float) sizePx);

            for (int c = 32; c < 128; ++c)
            {
                auto& g = slot->glyphs[c - 32];
                int advance, lsb;
                stbtt_GetCodepointHMetrics (&f, c, &advance, &lsb);
                g.advance = advance * slot->scale;

                unsigned char* bmp = stbtt_GetCodepointBitmap (&f, 0, slot->scale, c, &g.w, &g.h, &g.xoff, &g.yoff);
                if (bmp != nullptr)
                {
                    g.bitmap.assign (bmp, bmp + g.w * g.h);
                    stbtt_FreeBitmap (bmp, nullptr);
                }
            }
        }

        return *slot;
    }

    float distanceToSegment (float px, float py, Point a, Point b)
    {
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float len2 = dx * dx + dy * dy;
        float t = len2 > 0 ? ((px - a.x) * dx + (py - a.y) * dy) / len2 : 0;
        t = std::clamp (t, 0.0f, 1.0f);
        const float ex = a.x + t * dx - px, ey = a.y + t * dy - py;
        return std::sqrt (ex * ex + ey * ey);
    }
}

Canvas::Canvas (int width, int height)
    : w (width), h (height), rgba ((size_t) width * height * 4, 0), mask ((size_t) width * height, 0),
      dirtyMinY (height), dirtyMaxY (-1)
{
}

void Canvas::clear (Colour c)
{
    const uint8_t px[4] = { (uint8_t) std::lround (c.r * 255), (uint8_t) std::lround (c.g * 255),
                            (uint8_t) std::lround (c.b * 255), (uint8_t) std::lround (c.a * 255) };

    if (px[3] == 0)
    {
        // Only wipe the rows that were drawn on since the last clear.
        if (dirtyMaxY >= dirtyMinY)
            std::fill (rgba.begin() + (ptrdiff_t) ((size_t) dirtyMinY * w * 4),
                       rgba.begin() + (ptrdiff_t) ((size_t) (dirtyMaxY + 1) * w * 4), 0);
    }
    else
    {
        for (size_t i = 0; i < rgba.size(); i += 4)
            std::copy (px, px + 4, rgba.begin() + (ptrdiff_t) i);
    }

    dirtyMinY = px[3] == 0 ? h : 0;
    dirtyMaxY = px[3] == 0 ? -1 : h - 1;
}

void Canvas::blendPixel (int x, int y, Colour c, float coverage)
{
    if (x < 0 || y < 0 || x >= w || y >= h || coverage <= 0)
        return;

    uint8_t* p = &rgba[((size_t) y * w + x) * 4];
    const float sa = std::min (1.0f, c.a * coverage);

    markDirty (x, y);

    if (p[3] == 0)
    {
        // Fast path: nothing underneath (the usual case on a track layer).
        p[0] = (uint8_t) (c.r * 255.0f + 0.5f);
        p[1] = (uint8_t) (c.g * 255.0f + 0.5f);
        p[2] = (uint8_t) (c.b * 255.0f + 0.5f);
        p[3] = (uint8_t) (sa * 255.0f + 0.5f);
        return;
    }

    const float da = p[3] / 255.0f;
    const float oa = sa + da * (1 - sa);

    if (oa <= 0)
        return;

    auto mix = [&] (float s, uint8_t d) { return (uint8_t) std::lround (std::clamp ((s * sa + d / 255.0f * da * (1 - sa)) / oa, 0.0f, 1.0f) * 255); };
    p[0] = mix (c.r, p[0]);
    p[1] = mix (c.g, p[1]);
    p[2] = mix (c.b, p[2]);
    p[3] = (uint8_t) std::lround (oa * 255);
}

void Canvas::fillRect (float x, float y, float width, float height, Colour c)
{
    const int x0 = std::max (0, (int) std::floor (x)), x1 = std::min (w, (int) std::ceil (x + width));
    const int y0 = std::max (0, (int) std::floor (y)), y1 = std::min (h, (int) std::ceil (y + height));

    for (int py = y0; py < y1; ++py)
    {
        const float cy = std::clamp (std::min (py + 1.0f, y + height) - std::max ((float) py, y), 0.0f, 1.0f);
        for (int px = x0; px < x1; ++px)
        {
            const float cx = std::clamp (std::min (px + 1.0f, x + width) - std::max ((float) px, x), 0.0f, 1.0f);
            blendPixel (px, py, c, cx * cy);
        }
    }
}

void Canvas::fillRoundedRect (float x, float y, float width, float height, float radius, Colour c)
{
    const int x0 = std::max (0, (int) std::floor (x)), x1 = std::min (w, (int) std::ceil (x + width));
    const int y0 = std::max (0, (int) std::floor (y)), y1 = std::min (h, (int) std::ceil (y + height));

    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px)
        {
            // Signed distance to a rounded box, sampled at the pixel centre.
            const float cx = px + 0.5f - (x + width / 2), cy = py + 0.5f - (y + height / 2);
            const float qx = std::abs (cx) - (width / 2 - radius), qy = std::abs (cy) - (height / 2 - radius);
            const float outside = std::sqrt (std::max (qx, 0.0f) * std::max (qx, 0.0f) + std::max (qy, 0.0f) * std::max (qy, 0.0f));
            const float d = outside + std::min (std::max (qx, qy), 0.0f) - radius;
            blendPixel (px, py, c, std::clamp (0.5f - d, 0.0f, 1.0f));
        }
}

void Canvas::drawPolyline (const std::vector<Point>& pts, float lineWidth, Colour c)
{
    if (pts.size() < 2)
        return;

    const float half = lineWidth * 0.5f;
    const float reach = half + 1.0f;
    int minX = w, minY = h, maxX = -1, maxY = -1;

    // Pass 1: max coverage per pixel into the mask, so overlapping segments don't stack up.
    // Each segment only visits pixels within reach of it (walking along its major axis).
    auto cover = [&] (int px, int py, Point a, Point b)
    {
        if (px < 0 || py < 0 || px >= w || py >= h)
            return;

        const float d = distanceToSegment (px + 0.5f, py + 0.5f, a, b);
        const float cov = half + 0.5f - d;

        if (cov > 0)
        {
            auto& m = mask[(size_t) py * w + px];
            m = std::max (m, (uint8_t) (std::min (cov, 1.0f) * 255.0f + 0.5f));
            minX = std::min (minX, px); maxX = std::max (maxX, px);
            minY = std::min (minY, py); maxY = std::max (maxY, py);
        }
    };

    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const Point a = pts[i], b = pts[i + 1];
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float len = std::sqrt (dx * dx + dy * dy);

        if (std::abs (dx) >= std::abs (dy))
        {
            const float spread = reach * len / std::max (std::abs (dx), 1e-3f) + 1.0f;
            const int x0 = (int) std::floor (std::min (a.x, b.x) - reach), x1 = (int) std::ceil (std::max (a.x, b.x) + reach);

            for (int px = x0; px <= x1; ++px)
            {
                const float t = std::clamp ((px + 0.5f - a.x) / (dx == 0 ? 1e-3f : dx), 0.0f, 1.0f);
                const float yc = a.y + dy * t;
                for (int py = (int) std::floor (yc - spread); py <= (int) std::ceil (yc + spread); ++py)
                    cover (px, py, a, b);
            }
        }
        else
        {
            const float spread = reach * len / std::abs (dy) + 1.0f;
            const int y0 = (int) std::floor (std::min (a.y, b.y) - reach), y1 = (int) std::ceil (std::max (a.y, b.y) + reach);

            for (int py = y0; py <= y1; ++py)
            {
                const float t = std::clamp ((py + 0.5f - a.y) / dy, 0.0f, 1.0f);
                const float xc = a.x + dx * t;
                for (int px = (int) std::floor (xc - spread); px <= (int) std::ceil (xc + spread); ++px)
                    cover (px, py, a, b);
            }
        }
    }

    // Pass 2: blend and reset the mask.
    for (int py = minY; py <= maxY; ++py)
        for (int px = minX; px <= maxX; ++px)
        {
            auto& m = mask[(size_t) py * w + px];
            if (m != 0)
            {
                blendPixel (px, py, c, m / 255.0f);
                m = 0;
            }
        }
}

void Canvas::fillUnder (const std::vector<Point>& pts, float baseY, float fadeDepth, Colour c, float alphaTop)
{
    if (pts.size() < 2)
        return;

    const uint8_t r = (uint8_t) (c.r * 255 + 0.5f), g = (uint8_t) (c.g * 255 + 0.5f), b = (uint8_t) (c.b * 255 + 0.5f);

    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const Point p0 = pts[i], p1 = pts[i + 1];
        const int x0 = std::max (0, (int) std::floor (p0.x)), x1 = std::min (w, (int) std::floor (p1.x));

        for (int px = x0; px < x1; ++px)
        {
            const float t = p1.x > p0.x ? (px + 0.5f - p0.x) / (p1.x - p0.x) : 0.0f;
            const float top = p0.y + (p1.y - p0.y) * t;
            const int yStart = std::max (0, (int) std::ceil (top + 1.0f));
            const float end = std::min (baseY, top + fadeDepth);
            const int yEnd = std::min (h, (int) end);
            const float span = std::max (1.0f, end - top);

            for (int py = yStart; py < yEnd; ++py)
            {
                const float a = alphaTop * (1.0f - (py - top) / span);
                uint8_t* d = &rgba[((size_t) py * w + px) * 4];

                if (d[3] == 0)
                {
                    // Usual case (the fill is drawn first on a clear layer): plain write.
                    d[0] = r; d[1] = g; d[2] = b; d[3] = (uint8_t) (a * 255.0f + 0.5f);
                }
                else
                {
                    blendPixel (px, py, c.withAlpha (a), 1.0f);
                }
            }

            if (yStart < yEnd)
            {
                markDirty (px, yStart);
                markDirty (px, yEnd - 1);
            }
        }
    }
}

void Canvas::prepareFontSizes (std::initializer_list<int> sizes)
{
    for (int size : sizes)
        glyphsFor (size);
}

float Canvas::textWidth (const std::string& text, float sizePx)
{
    const auto& gs = glyphsFor ((int) std::lround (sizePx));
    float width = 0;

    for (char ch : text)
    {
        const int c = (unsigned char) ch;
        if (c >= 32 && c < 128)
            width += gs.glyphs[c - 32].advance;
    }

    return width;
}

float Canvas::drawText (const std::string& text, float x, float y, float sizePx, Colour c, Align align)
{
    const auto& gs = glyphsFor ((int) std::lround (sizePx));
    const float width = textWidth (text, sizePx);

    if (align == Align::centre) x -= width / 2;
    if (align == Align::right)  x -= width;

    float pen = std::round (x);
    const int baseline = (int) std::lround (y);

    for (char ch : text)
    {
        const int code = (unsigned char) ch;
        if (code < 32 || code >= 128)
            continue;

        const auto& g = gs.glyphs[code - 32];
        const int gx = (int) std::lround (pen) + g.xoff, gy = baseline + g.yoff;

        for (int j = 0; j < g.h; ++j)
            for (int i = 0; i < g.w; ++i)
                if (const uint8_t v = g.bitmap[(size_t) j * g.w + i])
                    blendPixel (gx + i, gy + j, c, v / 255.0f);

        pen += g.advance;
    }

    return width;
}

void Canvas::composite (const Canvas& src, int dx, int dy, float opacity)
{
    for (int y = 0; y < src.h; ++y)
    {
        const int ty = y + dy;
        if (ty < 0 || ty >= h)
            continue;

        for (int x = 0; x < src.w; ++x)
        {
            const uint8_t* s = &src.rgba[((size_t) y * src.w + x) * 4];
            if (s[3] == 0)
                continue;

            blendPixel (x + dx, ty, { s[0] / 255.0f, s[1] / 255.0f, s[2] / 255.0f, s[3] / 255.0f * opacity }, 1.0f);
        }
    }
}
} // namespace dfz
