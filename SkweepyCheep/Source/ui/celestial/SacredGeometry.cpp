#include "SacredGeometry.h"

using namespace juce;

namespace skweepy::ui::celestial::geometry
{

namespace
{
    constexpr float twoPi = MathConstants<float>::twoPi;

    Point<float> polar (float radius, float angle)
    {
        return { radius * std::sin (angle), -radius * std::cos (angle) };     // angle 0 = 12 o'clock, clockwise
    }

    void circle (Path& p, Point<float> c, float r)
    {
        const int segments = jlimit (20, 96, roundToInt (r * 100.0f));

        for (int i = 0; i <= segments; ++i)
        {
            const auto pt = c + polar (r, twoPi * (float) i / (float) segments);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }

        p.closeSubPath();
    }

    void polygon (Path& p, int sides, float r, float startAngle)
    {
        for (int i = 0; i <= sides; ++i)
        {
            const auto pt = polar (r, startAngle + twoPi * (float) i / (float) sides);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }

        p.closeSubPath();
    }

    void line (Path& p, Point<float> a, Point<float> b)
    {
        p.startNewSubPath (a);
        p.lineTo (b);
    }

    // a closed curve around the centre whose radius follows `values` (repeated `repeats` times around)
    void polarCurve (Path& p, const float* values, int count, int repeats, float base, float depth, bool reversed)
    {
        const int total = count * repeats;

        for (int i = 0; i <= total; ++i)
        {
            const int index = reversed ? (count - 1 - (i % count)) : (i % count);
            const float r = jmax (0.02f, base + depth * values[index]);
            const auto pt = polar (r, twoPi * (float) i / (float) total);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }

        p.closeSubPath();
    }

    Path flowerOfLife()
    {
        Path p;
        const float r = 0.25f;
        circle (p, {}, r);

        for (int i = 0; i < 6; ++i)
        {
            const float a = twoPi * (float) i / 6.0f;
            circle (p, polar (r, a), r);
            circle (p, polar (2.0f * r, a), r);
            circle (p, polar (r * std::sqrt (3.0f), a + twoPi / 12.0f), r);
        }

        circle (p, {}, 3.0f * r);
        circle (p, {}, 3.0f * r + 0.03f);
        circle (p, {}, 0.90f);
        circle (p, {}, 0.97f);
        return p;
    }

    Path starTetrahedron()
    {
        Path p;
        const float r = 0.92f;
        polygon (p, 3, r, 0.0f);
        polygon (p, 3, r, twoPi / 6.0f);
        polygon (p, 6, r / std::sqrt (3.0f), twoPi / 12.0f);

        for (int i = 0; i < 6; ++i)
            line (p, {}, polar (r, twoPi * (float) i / 6.0f));

        polygon (p, 3, 0.40f, twoPi / 6.0f);
        polygon (p, 3, 0.40f, 0.0f);
        circle (p, {}, 0.97f);
        return p;
    }

    Path metatronsCube()
    {
        Path p;
        const float rc = 0.185f;
        std::vector<Point<float>> centres { {} };

        for (int ring = 1; ring <= 2; ++ring)
            for (int i = 0; i < 6; ++i)
                centres.push_back (polar (2.0f * rc * (float) ring, twoPi * (float) i / 6.0f));

        for (const auto& c : centres)
            circle (p, c, rc);

        for (size_t i = 0; i < centres.size(); ++i)
            for (size_t j = i + 1; j < centres.size(); ++j)
                line (p, centres[i], centres[j]);

        circle (p, {}, 4.0f * rc + rc + 0.02f);
        return p;
    }

    Path nestedSquares()
    {
        Path p;
        float r = 0.94f;

        for (int i = 0; i < 5; ++i)
        {
            polygon (p, 4, r, (i % 2 == 0) ? 0.0f : twoPi / 8.0f);
            r /= std::sqrt (2.0f);
        }

        // an isometric cube in the middle: a hexagon with all six spokes (front and hidden edges)
        const float c = 0.5f;
        polygon (p, 6, c, 0.0f);
        for (int i = 0; i < 6; ++i)
            line (p, {}, polar (c, twoPi * (float) i / 6.0f));

        circle (p, {}, 0.98f);
        return p;
    }

    Path mandala (const EditorHost::WaveShape& w)
    {
        Path p;
        const int n = (int) w.size();
        polarCurve (p, w.data(), n, 6, 0.74f, 0.17f, false);      // six petals of the wave
        polarCurve (p, w.data(), n, 6, 0.74f, -0.17f, false);     // and their mirror
        polarCurve (p, w.data(), n, 3, 0.42f, 0.13f, true);       // three inner petals, turning the other way
        polarCurve (p, w.data(), n, 12, 0.94f, 0.035f, false);    // a fine rim
        circle (p, {}, 0.2f);

        for (int i = 0; i < 12; ++i)
        {
            const float a = twoPi * (float) i / 12.0f;
            line (p, polar (0.2f, a), polar (0.56f, a));
        }

        return p;
    }

    Path soundRings (const std::vector<float>& peaks)
    {
        Path p;

        for (float r : { 0.30f, 0.44f, 0.58f })
            circle (p, {}, r);

        if (! peaks.empty())
        {
            // the recording's outline wrapped around the tongue's ring, mirrored inwards
            constexpr int columns = 240;
            std::array<float, columns> values {};

            for (int i = 0; i < columns; ++i)
            {
                const size_t a = (size_t) (i * (int) peaks.size() / columns);
                const size_t b = (size_t) jmax ((int) a + 1, (i + 1) * (int) peaks.size() / columns);
                float peak = 0.0f;
                for (size_t k = a; k < b && k < peaks.size(); ++k)
                    peak = jmax (peak, peaks[k]);
                values[(size_t) i] = jlimit (0.0f, 1.0f, peak);
            }

            // a corona just outside the being: the recording's outline, mirrored
            polarCurve (p, values.data(), columns, 1, 0.905f, 0.095f, false);
            polarCurve (p, values.data(), columns, 1, 0.905f, -0.05f, false);
            polarCurve (p, values.data(), columns, 1, 0.70f, 0.12f, false);
        }
        else
        {
            circle (p, {}, 0.78f);
        }

        for (int i = 0; i < 36; ++i)
        {
            const float a = twoPi * (float) i / 36.0f;
            line (p, polar (i % 3 == 0 ? 0.62f : 0.66f, a), polar (0.70f, a));
        }

        return p;
    }
}

Path pattern (const Source& s)
{
    switch (s.wave)
    {
        case wave::triangle:  return starTetrahedron();
        case wave::saw:       return metatronsCube();
        case wave::square:    return nestedSquares();
        case wave::custom:    return mandala (s.drawn);
        case wave::sample:    return soundRings (s.peaks);
        default:              break;
    }

    return flowerOfLife();
}

} // namespace skweepy::ui::celestial::geometry
