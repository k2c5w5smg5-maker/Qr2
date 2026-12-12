#include "CelestialArt.h"

#if SKWEEPY_HAS_ASSETS
 #include "SkweepyAssets.h"
#endif

using namespace juce;

namespace skweepy::ui::celestial
{

//==============================================================================
namespace
{
    const String& serifFamily()
    {
        static const String family = []
        {
            const auto installed = Font::findAllTypefaceNames();

            // the first one that is installed and really draws (some systems list fonts JUCE cannot load, e.g. Type 1)
            for (const char* name : { "Palatino", "Palatino Linotype", "Book Antiqua", "Baskerville", "Constantia", "Georgia",
                                      "Charter", "Caladea", "Cambria", "Liberation Serif", "DejaVu Serif" })
                if (installed.contains (name, true)
                     && GlyphArrangement::getStringWidth (Font (FontOptions (name, 14.0f, Font::plain)), "Hg") > 1.0f)
                    return String (name);

            return Font::getDefaultSerifFontName();
        }();

        return family;
    }
}

Font serif (float height, bool bold)
{
    return Font (FontOptions (serifFamily(), height, bold ? Font::bold : Font::plain));
}

Font caps (float height, float spacing)
{
    return serif (height, true).withExtraKerningFactor (spacing);
}

Colour waveColour (int w)
{
    switch (w)
    {
        case wave::triangle: return Colour (0xff52e8a6);   // emerald
        case wave::saw:      return Colour (0xffff5f7e);   // crimson rose
        case wave::square:   return Colour (0xff62adff);   // sapphire
        case wave::custom:   return Colour (0xffc08cff);   // amethyst
        case wave::wavetable:   return Colour (0xfffbe6e8);   // pearl
        default:             break;
    }

    return Colour (0xffffd27a);                            // gold
}

String waveName (int w)
{
    const char* names[] = { "Sine", "Triangle", "Saw", "Square", "Custom", "Wavetable" };
    return names[jlimit (0, (int) wave::count - 1, w)];
}

//==============================================================================
namespace
{
    using Matrix = std::array<float, 9>;

    Matrix multiply (const Matrix& a, const Matrix& b)
    {
        Matrix r {};

        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                r[(size_t) (i * 3 + j)] = a[(size_t) (i * 3)] * b[(size_t) j] + a[(size_t) (i * 3 + 1)] * b[(size_t) (3 + j)] + a[(size_t) (i * 3 + 2)] * b[(size_t) (6 + j)];

        return r;
    }

    // the usual luminance-preserving hue rotation and saturation matrices (as in SVG's feColorMatrix)
    Matrix hueRotation (float degrees)
    {
        const float a = degreesToRadians (degrees), c = std::cos (a), s = std::sin (a);
        return { 0.213f + c * 0.787f - s * 0.213f, 0.715f - c * 0.715f - s * 0.715f, 0.072f - c * 0.072f + s * 0.928f,
                 0.213f - c * 0.213f + s * 0.143f, 0.715f + c * 0.285f + s * 0.140f, 0.072f - c * 0.072f - s * 0.283f,
                 0.213f - c * 0.213f - s * 0.787f, 0.715f - c * 0.715f + s * 0.715f, 0.072f + c * 0.928f + s * 0.072f };
    }

    Matrix saturation (float s)
    {
        return { 0.213f + 0.787f * s, 0.715f - 0.715f * s, 0.072f - 0.072f * s,
                 0.213f - 0.213f * s, 0.715f + 0.285f * s, 0.072f - 0.072f * s,
                 0.213f - 0.213f * s, 0.715f - 0.715f * s, 0.072f + 0.928f * s };
    }

    Matrix tintRows (const Matrix& m, float r, float g, float b)
    {
        Matrix out = m;
        for (int j = 0; j < 3; ++j)
        {
            out[(size_t) j] *= r;
            out[(size_t) (3 + j)] *= g;
            out[(size_t) (6 + j)] *= b;
        }
        return out;
    }
}

ColourMatrix ColourMatrix::forWave (int w)
{
    ColourMatrix c;

    switch (w)
    {
        case wave::triangle: c.m = multiply (saturation (1.35f), hueRotation (112.0f)); break;
        case wave::saw:      c.m = tintRows (multiply (saturation (1.28f), hueRotation (-38.0f)), 1.0f, 0.78f, 0.84f); break;
        case wave::square:   c.m = multiply (saturation (1.45f), hueRotation (172.0f)); break;
        case wave::custom:   c.m = multiply (saturation (1.35f), hueRotation (-128.0f)); break;
        case wave::wavetable:   c.m = tintRows (multiply (saturation (0.42f), hueRotation (-18.0f)), 1.06f, 1.0f, 1.02f); break;   // warm pearl
        default:             break;                                                            // gold: the art as rendered
    }

    return c;
}

ColourMatrix ColourMatrix::ghost()
{
    ColourMatrix c;
    // a pale silver spectre: lighter than the sky behind it, so it still reads over bright clouds
    const float alpha = 0.36f, gain = 1.35f;
    c.m = tintRows (saturation (0.05f), 0.92f * gain * alpha, 0.96f * gain * alpha, 1.06f * gain * alpha);
    c.alpha = alpha;
    c.keep = 0.0f;                                          // a ghost is all one moonlit colour
    return c;
}

ColourMatrix ColourMatrix::blendedWith (const ColourMatrix& other, float t) const
{
    ColourMatrix c;
    for (size_t i = 0; i < m.size(); ++i)
        c.m[i] = m[i] + (other.m[i] - m[i]) * t;
    c.alpha = alpha + (other.alpha - alpha) * t;
    c.keep = keep + (other.keep - keep) * t;
    return c;
}

ColourMatrix ColourMatrix::scaled (float brightness, float alphaScale) const
{
    ColourMatrix c = *this;
    for (auto& v : c.m)
        v *= brightness * alphaScale;
    c.alpha *= alphaScale;
    return c;
}

bool ColourMatrix::isIdentity() const noexcept
{
    ColourMatrix id;
    id.keep = keep;                                         // keeping colours changes nothing when nothing is recoloured
    return *this == id;
}

bool ColourMatrix::operator== (const ColourMatrix& o) const noexcept
{
    for (size_t i = 0; i < m.size(); ++i)
        if (std::abs (m[i] - o.m[i]) > 1.0e-4f)
            return false;

    return std::abs (alpha - o.alpha) <= 1.0e-4f && std::abs (keep - o.keep) <= 1.0e-4f;
}

//==============================================================================
namespace
{
    // Tent-filter taps for one axis: bilinear when enlarging, area-averaging when shrinking.
    struct Taps
    {
        std::vector<int> start, count, offset;
        std::vector<float> weight;
        int maxCount = 1;
    };

    Taps makeTaps (float sourceStart, float sourceLength, int destCount, int limitStart, int limitEnd)
    {
        Taps t;
        t.start.resize ((size_t) destCount);
        t.count.resize ((size_t) destCount);
        t.offset.resize ((size_t) destCount);

        const float step = sourceLength / (float) destCount;
        const float support = jmax (1.0f, step);

        for (int i = 0; i < destCount; ++i)
        {
            const float centre = sourceStart + ((float) i + 0.5f) * step;
            const int first = (int) std::ceil (centre - support - 0.5f);
            const int last = (int) std::floor (centre + support - 0.5f);
            auto weightOf = [centre, support] (int s) { return jmax (0.0f, 1.0f - std::abs ((float) s + 0.5f - centre) / support); };

            float total = 0.0f;
            for (int s = first; s <= last; ++s)
                total += weightOf (s);

            // taps outside the limit are dropped but still count in the total: outside is transparent
            const int a = jmax (first, limitStart), b = jmin (last, limitEnd - 1);
            t.offset[(size_t) i] = (int) t.weight.size();
            t.start[(size_t) i] = a;
            t.count[(size_t) i] = jmax (0, b - a + 1);
            t.maxCount = jmax (t.maxCount, t.count[(size_t) i]);

            for (int s = a; s <= b; ++s)
                t.weight.push_back (total > 0.0f ? weightOf (s) / total : 0.0f);
        }

        return t;
    }

    inline uint8 toByte (float v, float limit)
    {
        return (uint8) jlimit (0, (int) limit, (int) (v + 0.5f));
    }
}

Image resample (const Image& source, Rectangle<float> area, Rectangle<int> limit, int width, int height, const ImageType& type, bool opaque)
{
    if (source.isNull() || width <= 0 || height <= 0 || area.isEmpty())
        return {};

    limit = limit.getIntersection (source.getBounds());
    const auto xt = makeTaps (area.getX(), area.getWidth(), width, limit.getX(), limit.getRight());
    const auto yt = makeTaps (area.getY(), area.getHeight(), height, limit.getY(), limit.getBottom());

    Image result (opaque ? Image::RGB : Image::ARGB, width, height, ! opaque, type);
    const Image::BitmapData src (source, Image::BitmapData::readOnly);
    Image::BitmapData dst (result, Image::BitmapData::writeOnly);
    const bool sourceHasAlpha = source.getFormat() == Image::ARGB;
    const bool destHasAlpha = dst.pixelFormat == Image::ARGB;

    // the horizontal pass, one source row at a time, kept in a small ring for the vertical pass
    const int ringRows = yt.maxCount + 1;
    const size_t rowFloats = (size_t) width * 4;
    std::vector<float> ring ((size_t) ringRows * rowFloats);
    std::vector<int> ringRow ((size_t) ringRows, std::numeric_limits<int>::min());

    auto filteredRow = [&] (int sy) -> const float*
    {
        const int slot = ((sy % ringRows) + ringRows) % ringRows;
        float* out = ring.data() + (size_t) slot * rowFloats;

        if (ringRow[(size_t) slot] == sy)
            return out;

        ringRow[(size_t) slot] = sy;
        const uint8* line = src.getLinePointer (sy);

        for (int x = 0; x < width; ++x)
        {
            float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
            const int n = xt.count[(size_t) x];
            const float* w = xt.weight.data() + xt.offset[(size_t) x];
            const uint8* p = line + xt.start[(size_t) x] * src.pixelStride;

            if (sourceHasAlpha)
            {
                for (int k = 0; k < n; ++k, p += src.pixelStride)
                {
                    const auto& px = *reinterpret_cast<const PixelARGB*> (p);
                    r += w[k] * (float) px.getRed();
                    g += w[k] * (float) px.getGreen();
                    b += w[k] * (float) px.getBlue();
                    a += w[k] * (float) px.getAlpha();
                }
            }
            else
            {
                for (int k = 0; k < n; ++k, p += src.pixelStride)
                {
                    const auto& px = *reinterpret_cast<const PixelRGB*> (p);
                    r += w[k] * (float) px.getRed();
                    g += w[k] * (float) px.getGreen();
                    b += w[k] * (float) px.getBlue();
                    a += w[k] * 255.0f;
                }
            }

            out[x * 4] = r;
            out[x * 4 + 1] = g;
            out[x * 4 + 2] = b;
            out[x * 4 + 3] = a;
        }

        return out;
    };

    std::vector<float> acc (rowFloats);

    for (int y = 0; y < height; ++y)
    {
        std::fill (acc.begin(), acc.end(), 0.0f);
        const int n = yt.count[(size_t) y];
        const float* w = yt.weight.data() + yt.offset[(size_t) y];

        for (int k = 0; k < n; ++k)
        {
            const float* row = filteredRow (yt.start[(size_t) y] + k);
            const float wk = w[k];

            for (size_t i = 0; i < rowFloats; ++i)
                acc[i] += wk * row[i];
        }

        uint8* line = dst.getLinePointer (y);

        for (int x = 0; x < width; ++x, line += dst.pixelStride)
        {
            const float* v = acc.data() + x * 4;

            if (destHasAlpha)
            {
                const uint8 a = toByte (v[3], 255.0f);
                reinterpret_cast<PixelARGB*> (line)->setARGB (a, toByte (v[0], a), toByte (v[1], a), toByte (v[2], a));
            }
            else
            {
                reinterpret_cast<PixelRGB*> (line)->setARGB (255, toByte (v[0], 255.0f), toByte (v[1], 255.0f), toByte (v[2], 255.0f));
            }
        }
    }

    return result;
}

Rectangle<int> opaqueBounds (const Image& image, Rectangle<int> area)
{
    area = area.getIntersection (image.getBounds());

    if (image.getFormat() != Image::ARGB)
        return area;

    const Image::BitmapData data (image, Image::BitmapData::readOnly);
    int x0 = area.getRight(), y0 = area.getBottom(), x1 = area.getX() - 1, y1 = area.getY() - 1;

    for (int y = area.getY(); y < area.getBottom(); ++y)
    {
        const auto* p = reinterpret_cast<const PixelARGB*> (data.getPixelPointer (area.getX(), y));

        for (int x = area.getX(); x < area.getRight(); ++x, p = addBytesToPointer (p, data.pixelStride))
        {
            if (p->getAlpha() != 0)
            {
                x0 = jmin (x0, x);  x1 = jmax (x1, x);
                y0 = jmin (y0, y);  y1 = jmax (y1, y);
            }
        }
    }

    return x1 < x0 ? Rectangle<int>() : Rectangle<int>::leftTopRightBottom (x0, y0, x1 + 1, y1 + 1);
}

void composite (Image& dest, Layer la, Layer lb, float t, const ColourMatrix& cm, const uint8* glowMask, uint32 glowColour,
                const Image* under, Rectangle<int> region)
{
    if (dest.isNull() || la.image == nullptr || la.image->isNull())
        return;

    const auto& a = *la.image;
    jassert (dest.getFormat() == Image::ARGB && a.getFormat() == Image::ARGB);

    Image::BitmapData d (dest, Image::BitmapData::writeOnly);
    const Image::BitmapData da (a, Image::BitmapData::readOnly);
    const bool useB = lb.image != nullptr && lb.image->isValid() && t > 0.004f;
    const Image::BitmapData db (useB ? *lb.image : a, Image::BitmapData::readOnly);
    const bool useUnder = under != nullptr && under->getFormat() == Image::ARGB
                           && under->getWidth() == dest.getWidth() && under->getHeight() == dest.getHeight();
    const Image::BitmapData du (useUnder ? *under : a, Image::BitmapData::readOnly);
    region = region.isEmpty() ? dest.getBounds() : region.getIntersection (dest.getBounds());

    const uint32 tb = useB ? (uint32) jlimit (0, 256, roundToInt (t * 256.0f)) : 0u, ta = 256u - tb;
    const bool identity = cm.isIdentity();
    const bool useGlow = glowMask != nullptr && (glowColour >> 24) != 0;
    const uint32 keepScale = (uint32) jlimit (0, 256, roundToInt (cm.keep * 256.0f));
    const bool useKeep = ! identity && keepScale > 0 && ((la.keep != nullptr && ! la.keep->values.empty())
                                                          || (useB && lb.keep != nullptr && ! lb.keep->values.empty()));
    int m[9];
    for (int i = 0; i < 9; ++i)
        m[i] = roundToInt (cm.m[(size_t) i] * 4096.0f);
    const int k = jlimit (0, 4096, roundToInt (cm.alpha * 4096.0f));

    // premultiplied ARGB pixels are 32-bit words 0xAARRGGBB; two channels are blended at a time
    auto blend = [] (uint32 p, uint32 q, uint32 wp, uint32 wq) noexcept -> uint32
    {
        const uint32 rb = (((p & 0x00ff00ffu) * wp + (q & 0x00ff00ffu) * wq) >> 8) & 0x00ff00ffu;
        const uint32 ag = (((p >> 8) & 0x00ff00ffu) * wp + ((q >> 8) & 0x00ff00ffu) * wq) & 0xff00ff00u;
        return rb | ag;
    };

    auto recolour = [&m, k] (uint32 p) noexcept -> uint32
    {
        const int alpha = (int) ((p >> 24) * (uint32) k) >> 12;
        const int r = (int) ((p >> 16) & 0xffu), g = (int) ((p >> 8) & 0xffu), bl = (int) (p & 0xffu);
        const int nr = jlimit (0, alpha, (m[0] * r + m[1] * g + m[2] * bl) >> 12);
        const int ng = jlimit (0, alpha, (m[3] * r + m[4] * g + m[5] * bl) >> 12);
        const int nb = jlimit (0, alpha, (m[6] * r + m[7] * g + m[8] * bl) >> 12);
        return ((uint32) alpha << 24) | ((uint32) nr << 16) | ((uint32) ng << 8) | (uint32) nb;
    };

    for (int y = region.getY(); y < region.getBottom(); ++y)
    {
        auto* out = reinterpret_cast<uint32*> (d.getLinePointer (y));
        const auto* below = useUnder ? reinterpret_cast<const uint32*> (du.getLinePointer (y)) : nullptr;
        const int ya = y - la.offset.y, yb = y - lb.offset.y;
        const bool inA = isPositiveAndBelow (ya, da.height), inB = useB && isPositiveAndBelow (yb, db.height);
        const auto* rowA = inA ? reinterpret_cast<const uint32*> (da.getLinePointer (ya)) : nullptr;
        const auto* rowB = inB ? reinterpret_cast<const uint32*> (db.getLinePointer (yb)) : nullptr;
        auto keepRow = [] (const KeepMask* mask, bool inFrame, int frameY) -> const uint8*
        {
            if (mask == nullptr || ! inFrame || mask->values.empty() || frameY < mask->area.getY() || frameY >= mask->area.getBottom())
                return nullptr;

            return mask->values.data() + (size_t) (frameY - mask->area.getY()) * (size_t) mask->area.getWidth();
        };

        const uint8* keepA = keepRow (la.keep, inA, ya);
        const uint8* keepB = keepRow (lb.keep, inB, yb);
        const int xa0 = la.offset.x, xa1 = la.offset.x + da.width, xb0 = lb.offset.x, xb1 = lb.offset.x + db.width;
        const int kax0 = la.keep != nullptr ? xa0 + la.keep->area.getX() : 0, kax1 = la.keep != nullptr ? kax0 + la.keep->area.getWidth() : 0;
        const int kbx0 = lb.keep != nullptr ? xb0 + lb.keep->area.getX() : 0, kbx1 = lb.keep != nullptr ? kbx0 + lb.keep->area.getWidth() : 0;
        const uint8* mask = useGlow ? glowMask + (size_t) y * (size_t) d.width : nullptr;

        for (int x = region.getX(); x < region.getRight(); ++x)
        {
            const bool hasA = rowA != nullptr && x >= xa0 && x < xa1, hasB = rowB != nullptr && x >= xb0 && x < xb1;
            const uint32 pa = hasA ? rowA[x - xa0] : 0u;
            const uint32 pb = hasB ? rowB[x - xb0] : 0u;
            const uint32 p0 = tb == 0 ? pa : blend (pa, pb, ta, tb);
            uint32 p = identity ? p0 : (p0 == 0 ? 0u : recolour (p0));

            if (useKeep && p0 != 0)
            {
                // marked pixels (the tongue, the seraph's feathers and eyes) keep their own colour
                const uint32 ka = keepA != nullptr && x >= kax0 && x < kax1 ? keepA[x - kax0] : 0u;
                const uint32 kb = keepB != nullptr && x >= kbx0 && x < kbx1 ? keepB[x - kbx0] : 0u;
                const uint32 kw = (((ka * ta + kb * tb) >> 8) * keepScale) >> 8;      // 0..255

                if (kw != 0)
                    p = blend (p, p0, 256u - kw, kw);
            }

            if (mask != nullptr && mask[x] != 0)
            {
                // the glow, seen through whatever the being leaves transparent ("under" compositing)
                const uint32 m8 = mask[x], cover = 256u - (p >> 24) - ((p >> 31) & 1u);
                const uint32 grb = (((glowColour & 0x00ff00ffu) * m8) >> 8) & 0x00ff00ffu;
                const uint32 gag = ((((glowColour >> 8) & 0x00ff00ffu) * m8) >> 8) & 0x00ff00ffu;
                p += (((grb * cover) >> 8) & 0x00ff00ffu) | ((gag * cover) & 0xff00ff00u);
            }

            if (below != nullptr && below[x] != 0)
            {
                // the halo, under the being and its glow
                const uint32 h = below[x], cover = 256u - (p >> 24) - ((p >> 31) & 1u);
                p += (((h & 0x00ff00ffu) * cover >> 8) & 0x00ff00ffu) | ((((h >> 8) & 0x00ff00ffu) * cover) & 0xff00ff00u);
            }

            out[x] = p;
        }
    }
}

KeepRule keepRuleFor (int being)
{
    // THE SWITCH: what keeps its own colours on each being (see KeepRule)
    switch (being)
    {
        case ArtLoader::eye:     return KeepRule::centre;       // the tongue in its frame
        case ArtLoader::seraph:  return KeepRule::allButGold;   // rainbow feathers with silver linings, many-coloured eyes
        default:                 break;                         // the ophan is always gold
    }

    return KeepRule::none;
}

KeepMask colourKeepMask (const Image& frame, KeepRule rule, Point<float> centre, float radius)
{
    KeepMask mask;

    if (rule == KeepRule::none || frame.isNull())
        return mask;

    const Image::BitmapData data (frame, Image::BitmapData::readOnly);
    std::vector<uint8> full ((size_t) data.width * (size_t) data.height, 0);

    auto smoothStep = [] (float e0, float e1, float x)
    {
        const float t = jlimit (0.0f, 1.0f, (x - e0) / (e1 - e0));
        return t * t * (3.0f - 2.0f * t);
    };

    constexpr float goldHue = 33.0f;                       // the rendered gold, measured on the art
    int x0 = data.width, y0 = data.height, x1 = -1, y1 = -1;

    for (int y = 0; y < data.height; ++y)
    {
        for (int x = 0; x < data.width; ++x)
        {
            const auto& p = *reinterpret_cast<const PixelARGB*> (data.getPixelPointer (x, y));
            const float a = (float) p.getAlpha();

            if (a < 8.0f)
                continue;

            float inside = 1.0f;

            if (rule == KeepRule::centre)
            {
                inside = 1.0f - smoothStep (0.86f, 1.0f, centre.getDistanceFrom ({ (float) x + 0.5f, (float) y + 0.5f }) / radius);

                if (inside <= 0.0f)
                    continue;
            }

            // how much this pixel looks like the gold metal: the gold's hue, and enough colour to be metal
            const float r = (float) p.getRed() / a, g = (float) p.getGreen() / a, b = (float) p.getBlue() / a;
            const float mx = jmax (r, g, b), mn = jmin (r, g, b), range = mx - mn;
            float gold = 0.0f;

            if (mx > 0.1f && range > 1.0e-4f)
            {
                const bool redIsMax = r >= g && r >= b, greenIsMax = ! redIsMax && g >= b;
                float hue = redIsMax ? std::fmod ((g - b) / range + 6.0f, 6.0f) : (greenIsMax ? (b - r) / range + 2.0f : (r - g) / range + 4.0f);
                hue *= 60.0f;
                const float distance = std::abs (std::fmod (hue - goldHue + 540.0f, 360.0f) - 180.0f);
                // the metal is a pale gold (saturation about 0.15 to 0.35); strongly coloured pixels near the same hue
                // (orange and yellow feathers, a red tongue) are not metal
                const float saturation = range / mx;
                gold = smoothStep (0.12f, 0.24f, saturation) * (1.0f - smoothStep (0.45f, 0.62f, saturation))
                     * (1.0f - smoothStep (12.0f, 24.0f, distance));
            }

            const auto v = (uint8) roundToInt (jlimit (0.0f, 1.0f, inside * (1.0f - gold)) * 255.0f);

            if (v != 0)
            {
                full[(size_t) (y * data.width + x)] = v;
                x0 = jmin (x0, x);  x1 = jmax (x1, x);
                y0 = jmin (y0, y);  y1 = jmax (y1, y);
            }
        }
    }

    if (x1 < x0)
        return mask;

    // keep only the part that has anything in it
    mask.area = Rectangle<int>::leftTopRightBottom (x0, y0, x1 + 1, y1 + 1);
    mask.values.resize ((size_t) mask.area.getWidth() * (size_t) mask.area.getHeight());

    for (int y = y0; y <= y1; ++y)
        std::copy_n (full.begin() + (y * data.width + x0), mask.area.getWidth(), mask.values.begin() + (ptrdiff_t) ((y - y0) * mask.area.getWidth()));

    return mask;
}

//==============================================================================
size_t ArtLoader::BeingFrames::bytes() const
{
    size_t total = 0;
    for (const auto& f : frames)
        total += (size_t) f.getWidth() * (size_t) f.getHeight() * 4;
    for (const auto& k : keep)
        total += k.values.size();
    return total;
}

struct ArtLoader::Shared
{
    std::atomic<bool> cancelled { false };
    std::atomic<int> pending { 0 };
    WaitableEvent done;                                      // auto-reset: each finished job wakes a waiter once
    CriticalSection lock;

    // finished work, waiting for collect()
    bool spritesReady = false;
    Image knob, orb, cap;
    std::array<FramesPtr, numBeings> beings;
    std::array<std::atomic<int>, numBeings> nativeCells {};
    bool skyReady = false;
    Sky sky;

    void finished()
    {
        --pending;
        done.signal();
    }
};

namespace
{
    struct Asset { const char* data = nullptr; int size = 0; };

    Asset beingAsset (int being)
    {
       #if SKWEEPY_HAS_ASSETS
        switch (being)
        {
            case ArtLoader::eye:    return { SkweepyAssets::eye_png, SkweepyAssets::eye_pngSize };
            case ArtLoader::ophan:  return { SkweepyAssets::ophan_png, SkweepyAssets::ophan_pngSize };
            case ArtLoader::seraph: return { SkweepyAssets::seraph_png, SkweepyAssets::seraph_pngSize };
            default:                break;
        }
       #else
        ignoreUnused (being);
       #endif
        return {};
    }

    Image load (const Asset& asset)
    {
        return asset.data != nullptr ? ImageFileFormat::loadFrom (asset.data, (size_t) asset.size) : Image();
    }

    // copies an RGB software image into a new native image, so the platform renderer can draw it directly
    Image toNative (const Image& soft)
    {
        Image native (Image::RGB, soft.getWidth(), soft.getHeight(), false);
        const Image::BitmapData src (soft, Image::BitmapData::readOnly);
        Image::BitmapData dst (native, Image::BitmapData::writeOnly);
        const bool destHasAlpha = dst.pixelFormat == Image::ARGB;

        for (int y = 0; y < src.height; ++y)
        {
            const uint8* s = src.getLinePointer (y);
            uint8* d = dst.getLinePointer (y);

            for (int x = 0; x < src.width; ++x, s += src.pixelStride, d += dst.pixelStride)
            {
                const auto& p = *reinterpret_cast<const PixelRGB*> (s);

                if (destHasAlpha)
                    reinterpret_cast<PixelARGB*> (d)->setARGB (255, p.getRed(), p.getGreen(), p.getBlue());
                else
                    reinterpret_cast<PixelRGB*> (d)->setARGB (255, p.getRed(), p.getGreen(), p.getBlue());
            }
        }

        return native;
    }
}

ArtLoader::ArtLoader()
    : shared (std::make_shared<Shared>()),
      pool (std::make_unique<ThreadPool> (ThreadPoolOptions{}.withThreadName ("Skweepy art").withNumberOfThreads (3)))
{
}

ArtLoader::~ArtLoader()
{
    shared->cancelled = true;
    pool->removeAllJobs (true, 10000);
    pool.reset();
}

int ArtLoader::nativeCell (int being) const
{
    return shared->nativeCells[(size_t) being].load();
}

namespace
{
    // a dimension of an embedded PNG, read from its header (no decoding): width at byte 16, height at 20; or 0
    int pngDimension (const char* data, int size, int offset)
    {
        if (data == nullptr || size < 24)
            return 0;

        const auto* b = reinterpret_cast<const uint8*> (data) + offset;
        return (int) (((uint32) b[0] << 24) | ((uint32) b[1] << 16) | ((uint32) b[2] << 8) | (uint32) b[3]);
    }

    int pngWidth (const char* data, int size)       { return pngDimension (data, size, 16); }
}

ArtLoader::LoopLayout ArtLoader::loopLayout (int being)
{
    // THE TABLE of the beings' sprite sheets (columns, rows, frames). A cell that is empty ends the loop early.
    switch (being)
    {
        case eye:
        {
            // the tongue (eye.png): 48 frames of 576 px in an 8 x 6 grid (4608 x 3456); the earlier square 6 x 6 sheet
            // of 36 frames is told apart by its shape
            const auto asset = beingAsset (eye);
            const int w = pngDimension (asset.data, asset.size, 16), h = pngDimension (asset.data, asset.size, 20);
            return w > h ? LoopLayout { 8, 6, 48 } : LoopLayout { 6, 6, 36 };
        }

        case ophan:   return { 6, 6, 36 };
        case seraph:  return { 6, 6, 36 };
        default:      break;
    }

    return { 6, 6, 36 };
}

bool ArtLoader::isBusy() const
{
    return shared->pending.load() > 0;
}

void ArtLoader::requestSprites()
{
   #if SKWEEPY_HAS_ASSETS
    auto s = shared;
    ++s->pending;

    pool->addJob ([s]
    {
        if (! s->cancelled)
        {
            auto knobImage = load ({ SkweepyAssets::knob_png, SkweepyAssets::knob_pngSize });
            auto orbImage = load ({ SkweepyAssets::orb_png, SkweepyAssets::orb_pngSize });
            auto capImage = load ({ SkweepyAssets::fader_cap_png, SkweepyAssets::fader_cap_pngSize });

            const ScopedLock sl (s->lock);
            s->knob = knobImage;
            s->orb = orbImage;
            s->cap = capImage;
            s->spritesReady = true;
        }

        s->finished();
    });
   #endif
}

void ArtLoader::requestBeing (int being, int cellPixels)
{
    if (! isPositiveAndBelow (being, (int) numBeings))
        return;

    const auto asset = beingAsset (being);

    if (asset.data == nullptr)
        return;

    // the art's own frame size is known from the sheet's header, so a request larger than it asks for the same frames
    if (shared->nativeCells[(size_t) being].load() <= 0)
        shared->nativeCells[(size_t) being] = pngWidth (asset.data, asset.size) / loopLayout (being).columns;

    if (const int native = shared->nativeCells[(size_t) being].load(); native > 0)
        cellPixels = cellPixels <= 0 ? native : jlimit (16, native, cellPixels);

    if (requestedCell[(size_t) being] == cellPixels)
        return;

    requestedCell[(size_t) being] = cellPixels;

    auto s = shared;
    ++s->pending;

    pool->addJob ([s, being, cellPixels, asset]
    {
        auto build = [&]() -> FramesPtr
        {
            const auto sheet = load (asset);

            if (sheet.isNull() || s->cancelled)
                return nullptr;

            const auto grid = loopLayout (being);
            const int columns = grid.columns;
            const int native = sheet.getWidth() / columns;           // the frame size comes from the sheet
            const int rows = jmin (grid.rows, jmax (1, sheet.getHeight() / jmax (1, native)));
            constexpr float ringInside = 0.86f;                      // the inner edge of a being's ring, as a fraction of its radius
            s->nativeCells[(size_t) being] = native;

            const int cell = cellPixels <= 0 ? native : jlimit (16, native, cellPixels);
            const float k = (float) cell / (float) native;
            auto result = std::make_shared<BeingFrames>();
            result->cell = cell;
            result->nativeCell = native;

            std::vector<Rectangle<int>> placed;

            for (int i = 0; i < jmin (grid.frames, columns * rows); ++i)
            {
                if (s->cancelled)
                    return nullptr;

                const Rectangle<int> cellArea ((i % columns) * native, (i / columns) * native, native, native);
                auto visible = opaqueBounds (sheet, cellArea);

                if (visible.isEmpty())
                {
                    if (i > 0)
                        break;                                       // the loop ends at the first empty cell

                    visible = Rectangle<int> (cellArea.getCentreX(), cellArea.getCentreY(), 1, 1);
                }

                const auto local = visible - cellArea.getPosition();
                const int x0 = (int) std::floor ((float) local.getX() * k), y0 = (int) std::floor ((float) local.getY() * k);
                const int x1 = jmin (cell, (int) std::ceil ((float) local.getRight() * k));
                const int y1 = jmin (cell, (int) std::ceil ((float) local.getBottom() * k));
                const auto out = Rectangle<int>::leftTopRightBottom (x0, y0, jmax (x0 + 1, x1), jmax (y0 + 1, y1));
                const Rectangle<float> sourceArea ((float) cellArea.getX() + (float) out.getX() / k, (float) cellArea.getY() + (float) out.getY() / k,
                                                   (float) out.getWidth() / k, (float) out.getHeight() / k);

                result->frames.push_back (resample (sheet, sourceArea, cellArea, out.getWidth(), out.getHeight(), SoftwareImageType()));
                placed.push_back (out);

                // parts that keep their own colours in every colourway (the tongue, the seraph's feathers and eyes)
                if (const auto rule = keepRuleFor (being); rule != KeepRule::none)
                {
                    const Point<float> centre ((float) cell * 0.5f - (float) out.getX(), (float) cell * 0.5f - (float) out.getY());
                    result->keep.push_back (colourKeepMask (result->frames.back(), rule, centre, (float) cell * 0.5f * ringInside));
                }
            }

            auto area = placed.front();
            for (const auto& r : placed)
                area = area.getUnion (r);

            result->area = area;
            for (const auto& r : placed)
                result->offsets.push_back (r.getPosition() - area.getPosition());

            return result;
        };

        if (auto frames = build())
        {
            const ScopedLock sl (s->lock);
            s->beings[(size_t) being] = std::move (frames);
        }

        s->finished();
    });
}

// The sky at night: the same clouds in moonlight. What was bright stays the brightest thing, but all of it is pulled far down
// and turned from sunset gold to indigo, darker still towards the bottom where the controls are.
static void gradeForNight (Image& image)
{
    Image::BitmapData data (image, Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
    {
        const float depth = 1.0f - 0.45f * (float) y / (float) jmax (1, data.height - 1);
        for (int x = 0; x < data.width; ++x)
        {
            const auto c = data.getPixelColour (x, y);
            const float lum = 0.299f * c.getFloatRed() + 0.587f * c.getFloatGreen() + 0.114f * c.getFloatBlue();
            const float k = 0.42f * std::pow (lum, 1.5f) * depth;
            data.setPixelColour (x, y, Colour::fromFloatRGBA (jmin (1.0f, k * 0.58f + 0.012f), jmin (1.0f, k * 0.62f + 0.014f), jmin (1.0f, k * 1.0f + 0.034f), 1.0f));
        }
    }
}

void ArtLoader::requestSky (float scale, Decorator decorate)
{
    if (std::abs (scale - requestedSkyScale) < 0.001f)
        return;

    requestedSkyScale = scale;
    auto s = shared;
    ++s->pending;

    pool->addJob ([s, scale, decorate]
    {
        if (! s->cancelled)
        {
            const int w = jmax (1, roundToInt ((float) design::width * scale)), h = jmax (1, roundToInt ((float) design::height * scale));
            Image soft;

           #if SKWEEPY_HAS_ASSETS
            {
                const auto sky = load ({ SkweepyAssets::sky_jpg, SkweepyAssets::sky_jpgSize });
                if (sky.isValid())
                {
                    soft = resample (sky, sky.getBounds().toFloat(), sky.getBounds(), w, h, SoftwareImageType(), true);
                    gradeForNight (soft);
                }
            }
           #endif

            if (soft.isNull())
            {
                soft = Image (Image::RGB, w, h, false, SoftwareImageType());
                Graphics g (soft);
                g.setGradientFill (ColourGradient (Colour (0xff0a0d22), 0.0f, 0.0f, Colour (0xff04040a), 0.0f, (float) h, false));
                g.fillAll();
            }

            if (decorate != nullptr && ! s->cancelled)
            {
                Graphics g (soft);
                g.addTransform (AffineTransform::scale ((float) w / (float) design::width, (float) h / (float) design::height));
                decorate (g);
            }

            if (! s->cancelled)
            {
                auto native = toNative (soft);
                const ScopedLock sl (s->lock);
                s->sky = { native, scale };
                s->skyReady = true;
            }
        }

        s->finished();
    });
}

bool ArtLoader::collect()
{
    bool changed = false;
    const ScopedLock sl (shared->lock);

    if (shared->spritesReady)
    {
        knob = std::exchange (shared->knob, Image());
        orb = std::exchange (shared->orb, Image());
        cap = std::exchange (shared->cap, Image());
        shared->spritesReady = false;
        changed = true;
    }

    for (size_t i = 0; i < beings.size(); ++i)
    {
        if (shared->beings[i] != nullptr)
        {
            beings[i] = std::move (shared->beings[i]);
            shared->beings[i] = nullptr;
            changed = true;
        }
    }

    if (shared->skyReady)
    {
        currentSky = std::exchange (shared->sky, Sky());
        shared->skyReady = false;
        changed = true;
    }

    return changed;
}

void ArtLoader::waitForPending (int timeoutMs)
{
    const auto end = Time::getMillisecondCounter() + (uint32) timeoutMs;

    while (shared->pending.load() > 0)
    {
        const auto now = Time::getMillisecondCounter();
        if (now >= end)
            break;

        shared->done.wait ((double) jmin<uint32> (20u, end - now));
    }
}

size_t ArtLoader::bytesInUse() const
{
    auto bytes = [] (const Image& i) { return i.isNull() ? (size_t) 0 : (size_t) i.getWidth() * (size_t) i.getHeight() * (i.getFormat() == Image::RGB ? 3u : 4u); };

    size_t total = bytes (knob) + bytes (orb) + bytes (cap) + bytes (currentSky.image);

    for (const auto& b : beings)
        if (b != nullptr)
            total += b->bytes();

    return total;
}

//==============================================================================
void SpriteCache::draw (Graphics& g, const Image& sheet, int columns, int index, Rectangle<float> area, float opacity)
{
    if (sheet.isNull() || area.isEmpty() || columns <= 0)
        return;

    const int cellW = sheet.getWidth() / columns;
    const int rows = jmax (1, sheet.getHeight() / jmax (1, cellW));
    const int cellH = columns == 1 ? sheet.getHeight() : sheet.getHeight() / rows;
    const float scale = jlimit (0.1f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = jmax (1, roundToInt (area.getWidth() * scale)), h = jmax (1, roundToInt (area.getHeight() * scale));

    if (image.isNull() || index != shownIndex || w != shownW || h != shownH || sheetId != sheet.getPixelData())
    {
        const Rectangle<int> cell ((index % columns) * cellW, (index / columns) * cellH, cellW, cellH);
        image = resample (sheet, cell.toFloat(), cell, w, h, NativeImageType());
        shownIndex = index;
        shownW = w;
        shownH = h;
        sheetId = sheet.getPixelData();
    }

    Graphics::ScopedSaveState state (g);
    g.setOpacity (opacity);
    g.drawImage (image, area);
}

//==============================================================================
void drawGlass (Graphics& g, Rectangle<float> r, float corner, float strength)
{
    // soft drop shadow, the dark glass, a faint top sheen and a fine gold rim
    g.setColour (Colours::black.withAlpha (0.28f * strength));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded (1.0f), corner + 1.0f);

    g.setGradientFill (ColourGradient (Colour (0xff1a1430).withAlpha (0.80f * strength), 0.0f, r.getY(),
                                       Colour (0xff07060f).withAlpha (0.86f * strength), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);

    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f * strength), 0.0f, r.getY(),
                                       Colours::transparentWhite, 0.0f, r.getY() + jmin (18.0f, r.getHeight() * 0.5f), false));
    g.fillRoundedRectangle (r.reduced (1.0f), jmax (0.0f, corner - 1.0f));

    ColourGradient rim (colour::goldLight.withAlpha (0.85f * strength), 0.0f, r.getY(),
                        colour::goldDeep.withAlpha (0.65f * strength), 0.0f, r.getBottom(), false);
    rim.addColour (0.5, colour::gold.withAlpha (0.45f * strength));
    g.setGradientFill (rim);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void drawShadowedText (Graphics& g, const String& text, Rectangle<float> r, Justification just, const Font& fontToUse, Colour c, float shadowAlpha)
{
    // squeeze (never cut) a line that is a little too wide for its place
    auto f = fontToUse;
    const float width = GlyphArrangement::getStringWidth (f, text);

    if (width > r.getWidth() && width > 0.0f)
        f = f.withHorizontalScale (f.getHorizontalScale() * jmax (0.68f, r.getWidth() / width));

    g.setFont (f);

    if (shadowAlpha > 0.0f)
    {
        // a soft dark halo all round (so gold text reads on the bright horizon too), heavier below
        g.setColour (Colours::black.withAlpha (0.42f * shadowAlpha * c.getFloatAlpha()));
        for (const auto offset : { Point<float> (-0.8f, 0.0f), Point<float> (0.8f, 0.0f), Point<float> (0.0f, -0.7f) })
            g.drawText (text, r + offset, just, false);

        g.setColour (Colours::black.withAlpha (shadowAlpha * c.getFloatAlpha()));
        g.drawText (text, r.translated (0.0f, 1.0f), just, false);
        g.setColour (Colours::black.withAlpha (0.35f * shadowAlpha * c.getFloatAlpha()));
        g.drawText (text, r.translated (0.0f, 1.8f), just, false);
    }

    g.setColour (c);
    g.drawText (text, r, just, false);
}

void drawSparkle (Graphics& g, Point<float> c, float radius, Colour colourToUse)
{
    Path p;
    const float w = radius * 0.22f;
    p.startNewSubPath (c.x, c.y - radius);
    p.quadraticTo (c.x + w, c.y - w, c.x + radius, c.y);
    p.quadraticTo (c.x + w, c.y + w, c.x, c.y + radius);
    p.quadraticTo (c.x - w, c.y + w, c.x - radius, c.y);
    p.quadraticTo (c.x - w, c.y - w, c.x, c.y - radius);
    p.closeSubPath();
    g.setColour (colourToUse);
    g.fillPath (p);
}

void drawCaption (Graphics& g, const String& text, Rectangle<float> r, Justification just, float size, bool rules)
{
    const auto f = caps (size);
    const float textW = GlyphArrangement::getStringWidth (f, text) + 4.0f;
    const float cy = r.getCentreY();
    Rectangle<float> textArea;

    if (just.testFlags (Justification::left))
        textArea = r.withWidth (textW);
    else if (just.testFlags (Justification::right))
        textArea = r.withLeft (r.getRight() - textW);
    else
        textArea = r.withSizeKeepingCentre (textW, r.getHeight());

    drawShadowedText (g, text, textArea, Justification::centred, f, colour::gold, 0.8f);

    if (! rules)
        return;

    auto rule = [&g, cy] (float from, float to)
    {
        if (std::abs (to - from) < 8.0f)
            return;

        ColourGradient grad (colour::gold.withAlpha (0.75f), from, cy, colour::gold.withAlpha (0.0f), to, cy, false);
        g.setGradientFill (grad);
        g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (from, to), cy - 0.5f, jmax (from, to), cy + 0.5f));
        drawSparkle (g, { from + (to > from ? 1.0f : -1.0f) * 3.0f, cy }, 2.6f, colour::goldLight.withAlpha (0.9f));
    };

    rule (textArea.getX() - 6.0f, r.getX());
    rule (textArea.getRight() + 6.0f, r.getRight());
}

void drawGlyph (Graphics& g, const String& glyph, Rectangle<float> area, Colour c, float thickness)
{
    const auto centre = area.getCentre();
    const float s = jmin (area.getWidth(), area.getHeight()) * 0.2f;
    Path p;
    g.setColour (c);

    if (glyph == "close")
    {
        p.startNewSubPath (centre.x - s, centre.y - s);  p.lineTo (centre.x + s, centre.y + s);
        p.startNewSubPath (centre.x + s, centre.y - s);  p.lineTo (centre.x - s, centre.y + s);
        g.strokePath (p, PathStrokeType (thickness * 1.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    else if (glyph == "load")
    {
        const float w = s * 2.2f;
        p.startNewSubPath (centre.x, centre.y - s * 1.9f);
        p.lineTo (centre.x, centre.y - s * 0.2f);
        p.startNewSubPath (centre.x - s * 0.7f, centre.y - s * 0.9f);
        p.lineTo (centre.x, centre.y - s * 0.2f);
        p.lineTo (centre.x + s * 0.7f, centre.y - s * 0.9f);
        p.startNewSubPath (centre.x - w, centre.y + s * 1.1f);
        p.cubicTo (centre.x - w * 0.5f, centre.y + s * 0.1f, centre.x - w * 0.2f, centre.y + s * 0.1f, centre.x, centre.y + s * 1.1f);
        p.cubicTo (centre.x + w * 0.2f, centre.y + s * 2.1f, centre.x + w * 0.5f, centre.y + s * 2.1f, centre.x + w, centre.y + s * 1.1f);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
    }
    else if (glyph == "smooth")
    {
        const float w = s * 2.2f, h = s * 0.9f;
        p.startNewSubPath (centre.x - w, centre.y + h);
        p.lineTo (centre.x - w * 0.6f, centre.y - h);
        p.lineTo (centre.x - w * 0.2f, centre.y + h);
        p.cubicTo (centre.x + w * 0.15f, centre.y - h * 1.6f, centre.x + w * 0.6f, centre.y - h * 1.6f, centre.x + w, centre.y + h * 0.2f);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
    }
    else if (glyph == "prev" || glyph == "next")
    {
        const float dir = glyph == "prev" ? -1.0f : 1.0f;
        p.addTriangle (centre.x - dir * s * 0.8f, centre.y - s * 1.2f, centre.x - dir * s * 0.8f, centre.y + s * 1.2f, centre.x + dir * s * 1.1f, centre.y);
        g.fillPath (p);
    }
}

} // namespace skweepy::ui::celestial
