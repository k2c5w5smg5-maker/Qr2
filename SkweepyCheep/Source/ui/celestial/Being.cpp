#include "Being.h"
#include "../SampleEditor.h"

using namespace juce;

#include <map>
namespace dbgprof { inline std::map<std::string, double>& table() { static std::map<std::string, double> t; return t; }
struct Scope { const char* n; double s; Scope (const char* name) : n (name), s (juce::Time::getMillisecondCounterHiRes()) {} ~Scope() { table()[n] += juce::Time::getMillisecondCounterHiRes() - s; } };
struct Dump { ~Dump() { for (auto& kv : table()) std::cerr << kv.first << " " << kv.second << " ms\n"; } }; inline Dump dumper; }


namespace skweepy::ui::celestial
{

namespace
{
    constexpr float transitionSeconds = 0.4f;

    float smooth01 (float x)
    {
        x = jlimit (0.0f, 1.0f, x);
        return x * x * (3.0f - 2.0f * x);
    }

    float approach (float current, float target, float rateUp, float rateDown, float seconds)
    {
        const float rate = target > current ? rateUp : rateDown;
        return current + (target - current) * jmin (1.0f, rate * seconds);
    }
}

Being::Being (int index, const String& tooltip, float d, float h)
    : artIndex (index), diameter (d), haloRadius (h)
{
    setTooltip (tooltip);
    setInterceptsMouseClicks (true, false);
    setPaintingIsUnclipped (false);

    fromMatrix = toMatrix = matrix = ColourMatrix::forWave (wave::sine);
    glowColour = waveColour (wave::sine);
}

Being::~Being() = default;

size_t Being::bytesInUse() const
{
    return composited.isNull() ? 0 : (size_t) composited.getWidth() * (size_t) composited.getHeight() * 4;
}

void Being::makeHalo (Halo& h, const geometry::Source& source) const
{
    auto lines = geometry::pattern (source);
    lines.applyTransform (AffineTransform::scale (haloRadius));

    h.thin.clear();
    h.glow.clear();
    PathStrokeType (1.15f, PathStrokeType::beveled, PathStrokeType::butt).createStrokedPath (h.thin, lines);
    PathStrokeType (4.5f, PathStrokeType::beveled, PathStrokeType::butt).createStrokedPath (h.glow, lines);
    h.colour = waveColour (source.wave);
}

void Being::setGeometry (const geometry::Source& source, bool crossfade)
{
    if (crossfade && ! halo.thin.isEmpty())
    {
        previousHalo = std::move (halo);
        halo = {};
        haloMix = 0.0f;
    }
    else
    {
        previousHalo = {};
        haloMix = 1.0f;
    }

    makeHalo (halo, source);
    repaint();
}

void Being::adoptFrames (ArtLoader::FramesPtr newFrames)
{
    if (newFrames == frames)
        return;

    frames = std::move (newFrames);
    composited = {};
    compositeValid = false;
    updateComposite();
    repaint();
}

void Being::advance (const State& s, double dt)
{
    const float seconds = (float) jlimit (0.0, 0.25, dt);
    const bool first = ! hasState;
    state = s;
    hasState = true;

    // the colourway (or the ghost, when switched off) blends over ~0.4 s
    if (s.wave != targetWave || s.on != targetOn)
    {
        fromMatrix = matrix;
        toMatrix = s.on ? ColourMatrix::forWave (s.wave) : ColourMatrix::ghost();
        targetWave = s.wave;
        targetOn = s.on;
        matrixMix = first ? 1.0f : 0.0f;
    }

    if (matrixMix < 1.0f || first)
    {
        matrixMix = jmin (1.0f, matrixMix + seconds / transitionSeconds);
        matrix = fromMatrix.blendedWith (toMatrix, smooth01 (matrixMix));
    }

    // speed: about 12 frames a second, faster with level and breath; a slow drift when off
    const float targetFps = s.on ? 7.0f + 5.0f * s.level + 14.0f * s.breath : 2.5f;
    fps = first ? targetFps : approach (fps, targetFps, 3.0f, 1.5f, seconds);
    phase = std::fmod (phase + (double) (fps * seconds), (double) ArtLoader::loopFrames);

    // the halo turns slowly (each being its own way), brighter with breath, dim when off
    haloMix = jmin (1.0f, haloMix + seconds / 0.45f);
    if (haloMix >= 1.0f && ! previousHalo.thin.isEmpty())
        previousHalo = {};

    const float turnDegrees = (s.on ? 3.0f + 14.0f * s.breath : 0.8f) * (artIndex == 1 ? -1.0f : 1.0f);
    haloAngle = std::fmod (haloAngle + degreesToRadians (turnDegrees) * seconds, MathConstants<float>::twoPi);

    const float haloTarget = s.on ? 0.42f + 0.18f * s.level + 0.55f * s.breath : 0.2f;
    const float glowTarget = s.on ? 0.30f + 0.15f * s.level + 0.55f * jmax (s.breath, s.activity) : 0.0f;
    haloBrightness = first ? haloTarget : approach (haloBrightness, haloTarget, 8.0f, 2.5f, seconds);
    glowBrightness = first ? glowTarget : approach (glowBrightness, glowTarget, 8.0f, 2.5f, seconds);

    const auto glowTargetColour = waveColour (s.wave);
    glowColour = first ? glowTargetColour : glowColour.interpolatedWith (glowTargetColour, jmin (1.0f, seconds * 6.0f));

    updateComposite();
    repaint();
}

void Being::settle()
{
    matrixMix = 1.0f;
    matrix = toMatrix;
    haloMix = 1.0f;
    previousHalo = {};
    updateComposite();
    repaint();
}

void Being::updateComposite()
{
    if (frames == nullptr || frames->frames.empty())
        return;

    const int n = (int) frames->frames.size();
    const int i0 = jlimit (0, n - 1, (int) phase);
    const int i1 = (i0 + 1) % n;
    const int mix = jlimit (0, 64, roundToInt ((float) (phase - std::floor (phase)) * 64.0f));

    if (compositeValid && i0 == shownFrame && mix == shownMix && matrix == shownMatrix)
        return;

    const auto& area = frames->area;

    if (composited.isNull() || composited.getWidth() != area.getWidth() || composited.getHeight() != area.getHeight())
        composited = Image (Image::ARGB, area.getWidth(), area.getHeight(), false);

    const auto start = Time::getMillisecondCounterHiRes();
    composite (composited, frames->frames[(size_t) i0], frames->offsets[(size_t) i0],
               &frames->frames[(size_t) i1], frames->offsets[(size_t) i1], (float) mix / 64.0f, matrix);
    worstCompositeMs = jmax (worstCompositeMs, Time::getMillisecondCounterHiRes() - start);

    shownFrame = i0;
    shownMix = mix;
    shownMatrix = matrix;
    compositeValid = true;
}

bool Being::hitTest (int x, int y)
{
    return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) < diameter * 0.47f;
}

void Being::paint (Graphics& g)
{
    paintedScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto centre = getLocalBounds().toFloat().getCentre();

    // a soft glow in the being's colour
    if (glowBrightness > 0.01f)
    {
        dbgprof::Scope sc ("being glow");
        const float r = haloRadius * 0.92f;
        ColourGradient glow (glowColour.withAlpha (jmin (1.0f, 0.40f * glowBrightness)), centre.x, centre.y,
                             glowColour.withAlpha (0.0f), centre.x + r, centre.y, true);
        glow.addColour (0.5, glowColour.withAlpha (jmin (1.0f, 0.14f * glowBrightness)));
        g.setGradientFill (glow);
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre));
    }

    // the sacred geometry, turning
    const auto turn = AffineTransform::rotation (haloAngle).translated (centre);

    auto drawHalo = [&g, &turn] (const Halo& h, float alpha)
    {
        if (alpha <= 0.004f || h.thin.isEmpty())
            return;

        g.setColour (h.colour.withAlpha (jmin (1.0f, 0.10f * alpha)));
        g.fillPath (h.glow, turn);
        g.setColour (h.colour.interpolatedWith (Colours::white, 0.3f).withAlpha (jmin (1.0f, 0.52f * alpha)));
        g.fillPath (h.thin, turn);
    };

    { dbgprof::Scope sc ("being halo");
    drawHalo (previousHalo, haloBrightness * (1.0f - smooth01 (haloMix)));
    drawHalo (halo, haloBrightness * (previousHalo.thin.isEmpty() ? 1.0f : smooth01 (haloMix))); }

    // the being itself
    if (frames != nullptr && composited.isValid())
    {
        const float k = (float) frames->cell / diameter;          // pixels per design unit
        const auto being = Rectangle<float> (diameter, diameter).withCentre (centre);
        const auto& a = frames->area;
        const Rectangle<float> dest (being.getX() + (float) a.getX() / k, being.getY() + (float) a.getY() / k,
                                     (float) a.getWidth() / k, (float) a.getHeight() / k);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);                                    // images take the current colour's alpha
        dbgprof::Scope sc ("being image");
        g.drawImage (composited, dest);
    }

    if (dragOver)
    {
        const auto ring = Rectangle<float> (diameter * 0.96f, diameter * 0.96f).withCentre (centre);
        g.setColour (colour::goldLight.withAlpha (0.2f));
        g.fillEllipse (ring);
        g.setColour (colour::goldLight);
        g.drawEllipse (ring, 2.0f);
        drawShadowedText (g, "Drop to play this recording", ring.withSizeKeepingCentre (ring.getWidth(), 24.0f).translated (0.0f, diameter * 0.3f),
                          Justification::centred, serif (16.0f, true), colour::ivory, 0.9f);
    }
}

bool Being::isInterestedInFileDrag (const StringArray& files)
{
    return onRecordingDropped != nullptr && std::any_of (files.begin(), files.end(), SampleEditor::isAudioFile);
}

void Being::fileDragEnter (const StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void Being::fileDragExit (const StringArray&)
{
    dragOver = false;
    repaint();
}

void Being::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (const auto& path : files)
        if (SampleEditor::isAudioFile (path))
        {
            if (onRecordingDropped != nullptr)
                onRecordingDropped (File (path));
            break;
        }
}

} // namespace skweepy::ui::celestial
