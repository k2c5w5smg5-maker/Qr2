#include "Being.h"
#include "../SampleEditor.h"

using namespace juce;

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
    return composited.isNull() ? 0 : (size_t) composited.getWidth() * (size_t) composited.getHeight() * 5;   // pixels and glow mask
}

void Being::makeHalo (Halo& h, const geometry::Source& source) const
{
    auto lines = geometry::pattern (source);
    lines.applyTransform (AffineTransform::scale (haloRadius));

    h.lines.clear();
    PathStrokeType (1.3f, PathStrokeType::beveled, PathStrokeType::butt).createStrokedPath (h.lines, lines);
    h.colour = waveColour (source.wave);
}

void Being::makeGlowMask()
{
    // a soft disc of light behind the being, as one byte per pixel of the composited image
    glowMask.free();

    if (frames == nullptr || composited.isNull())
        return;

    const int w = composited.getWidth(), h = composited.getHeight();
    glowMask.malloc ((size_t) w * (size_t) h);

    const float k = (float) frames->cell / diameter;                    // pixels per design unit
    const float cx = (float) frames->cell * 0.5f - (float) frames->area.getX();
    const float cy = (float) frames->cell * 0.5f - (float) frames->area.getY();
    const float radius = diameter * 0.5f * k;

    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const float d = std::hypot ((float) x + 0.5f - cx, (float) y + 0.5f - cy) / radius;
            const float v = d >= 1.0f ? 0.0f : std::pow (1.0f - d, 1.6f);
            glowMask[(size_t) (y * w + x)] = (uint8) jlimit (0, 255, roundToInt (v * 255.0f));
        }
    }
}

void Being::setGeometry (const geometry::Source& source, bool crossfade)
{
    if (crossfade && ! halo.lines.isEmpty())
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
    glowMask.free();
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
    if (haloMix >= 1.0f && ! previousHalo.lines.isEmpty())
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

    // the halo is redrawn when it has turned by a visible amount (always while the oscillator plays: the frames
    // change every tick then anyway) or its brightness moved
    const float haloAlpha = haloBrightness * (previousHalo.lines.isEmpty() ? 1.0f : smooth01 (haloMix));
    const float rimMovement = std::abs (haloAngle - shownHaloAngle) * haloRadius;

    if (needsRepaint || rimMovement > 1.5f || std::abs (haloAlpha - shownHaloAlpha) > 0.01f || ! previousHalo.lines.isEmpty())
    {
        shownHaloAngle = haloAngle;
        shownHaloAlpha = haloAlpha;
        needsRepaint = false;
        repaint();
    }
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

    // blended between frames while the oscillator plays; a switched-off ghost just steps (and costs almost nothing)
    const int mix = state.on ? jlimit (0, 64, roundToInt ((float) (phase - std::floor (phase)) * 64.0f)) : 0;
    const auto glow = glowColour.withAlpha (jlimit (0.0f, 1.0f, 0.55f * glowBrightness)).getPixelARGB();   // premultiplied
    const uint32 glowWord = glowBrightness > 0.01f ? glow.getNativeARGB() : 0u;

    if (compositeValid && i0 == shownFrame && mix == shownMix && matrix == shownMatrix && glowWord == shownGlow)
        return;

    const auto& area = frames->area;

    if (composited.isNull() || composited.getWidth() != area.getWidth() || composited.getHeight() != area.getHeight())
    {
        composited = Image (Image::ARGB, area.getWidth(), area.getHeight(), false);
        makeGlowMask();
    }

    const auto start = Time::getMillisecondCounterHiRes();
    composite (composited, frames->frames[(size_t) i0], frames->offsets[(size_t) i0],
               &frames->frames[(size_t) i1], frames->offsets[(size_t) i1], (float) mix / 64.0f, matrix,
               glowMask.get(), glowWord);
    needsRepaint = true;
    worstCompositeMs = jmax (worstCompositeMs, Time::getMillisecondCounterHiRes() - start);

    shownFrame = i0;
    shownMix = mix;
    shownMatrix = matrix;
    shownGlow = glowWord;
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

    // the sacred geometry, turning (the glow is part of the composited image)
    const auto turn = AffineTransform::rotation (haloAngle).translated (centre);

    auto drawHalo = [&g, &turn] (const Halo& h, float alpha)
    {
        if (alpha <= 0.004f || h.lines.isEmpty())
            return;

        g.setColour (h.colour.interpolatedWith (Colours::white, 0.3f).withAlpha (jmin (1.0f, 0.5f * alpha)));
        g.fillPath (h.lines, turn);
    };

    drawHalo (previousHalo, haloBrightness * (1.0f - smooth01 (haloMix)));
    drawHalo (halo, haloBrightness * (previousHalo.lines.isEmpty() ? 1.0f : smooth01 (haloMix)));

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
