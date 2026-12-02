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
    size_t bytes = composited.isNull() ? 0 : (size_t) composited.getWidth() * (size_t) composited.getHeight() * 5;   // pixels and glow mask
    if (haloLayer.isValid())
        bytes += (size_t) haloLayer.getWidth() * (size_t) haloLayer.getHeight() * 4;
    return bytes;
}

void Being::makeHalo (Halo& h, const geometry::Source& source) const
{
    auto lines = geometry::pattern (source);
    lines.applyTransform (AffineTransform::scale (haloRadius));

    h.lines.clear();
    PathStrokeType (1.3f, PathStrokeType::beveled, PathStrokeType::butt).createStrokedPath (h.lines, lines);
    h.colour = waveColour (colourwayOf (artIndex, source.wave));
}

void Being::makeGlowMask()
{
    // a soft disc of light behind the being, as one byte per pixel of the composited image
    glowMask.free();

    if (frames == nullptr || composited.isNull())
        return;

    const int w = composited.getWidth(), h = composited.getHeight();
    glowMask.malloc ((size_t) w * (size_t) h);

    const float k = pixelScale();
    const float radius = diameter * 0.5f * k;
    float cx = (float) frames->cell * 0.5f - (float) frames->area.getX();
    float cy = (float) frames->cell * 0.5f - (float) frames->area.getY();

    if (compositedMerged)
    {
        cx = (float) w * 0.5f;
        cy = (float) h * 0.5f;
    }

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

float Being::pixelScale() const
{
    return frames != nullptr ? (float) frames->cell / diameter : 0.0f;
}

bool Being::isMerged() const
{
    // the usual case: the frames were made for the scale the view is drawn at (or are the art's own size, smaller
    // than the screen wants, on a large or high-density window: then the one image is enlarged as it is drawn)
    return frames != nullptr && (paintedScale <= 0.0f || pixelScale() < paintedScale + 0.01f);
}

void Being::setGeometry (const geometry::Source& source, bool crossfade)
{
    haloDirty = true;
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
    haloDirty = true;
    updateComposite (true);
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
        toMatrix = s.on ? ColourMatrix::forWave (colourwayOf (artIndex, s.wave)) : ColourMatrix::ghost();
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
    const float targetFps = s.on ? 6.0f + 5.0f * s.level + 10.0f * s.breath : 2.5f;
    fps = first ? targetFps : approach (fps, targetFps, 3.0f, 1.5f, seconds);
    const int frameCount = frames != nullptr && ! frames->frames.empty() ? (int) frames->frames.size() : ArtLoader::loopLayout (artIndex).frames;
    phase = std::fmod (phase + (double) (fps * seconds), (double) frameCount);

    // the halo turns slowly (each being its own way), brighter with breath, dim when off
    haloMix = jmin (1.0f, haloMix + seconds / 0.45f);
    if (haloMix >= 1.0f && ! previousHalo.lines.isEmpty())
        previousHalo = {};

    const float turnDegrees = (s.on ? 2.4f + 14.0f * s.breath : 0.8f) * (artIndex == 1 ? -1.0f : 1.0f);
    haloAngle = std::fmod (haloAngle + degreesToRadians (turnDegrees) * seconds, MathConstants<float>::twoPi);

    const float haloTarget = s.on ? 0.42f + 0.18f * s.level + 0.55f * s.breath : 0.2f;
    const float glowTarget = s.on ? 0.30f + 0.15f * s.level + 0.55f * jmax (s.breath, s.activity) : 0.0f;
    haloBrightness = first ? haloTarget : approach (haloBrightness, haloTarget, 8.0f, 2.5f, seconds);
    glowBrightness = first ? glowTarget : approach (glowBrightness, glowTarget, 8.0f, 2.5f, seconds);

    const auto glowTargetColour = waveColour (colourwayOf (artIndex, s.wave));
    glowColour = first ? glowTargetColour : glowColour.interpolatedWith (glowTargetColour, jmin (1.0f, seconds * 6.0f));

    // the halo is redrawn when it has turned by a visible amount at its rim, or its brightness moved;
    // otherwise only the being's own square is repainted (its frames move every tick while it plays)
    const bool fading = ! previousHalo.lines.isEmpty();
    const float haloAlpha = haloBrightness * (fading ? smooth01 (haloMix) : 1.0f);
    const float rimMovement = std::abs (haloAngle - shownHaloAngle) * haloRadius;
    const bool haloMoved = rimMovement > 1.0f || std::abs (haloAlpha - shownHaloAlpha) > 0.02f || fading || haloDirty;

    if (haloMoved)
    {
        shownHaloAngle = haloAngle;
        shownHaloAlpha = haloAlpha;
        shownPreviousAlpha = fading ? haloBrightness * (1.0f - smooth01 (haloMix)) : 0.0f;
        haloDirty = true;
    }

    updateComposite (haloMoved);

    // FM mode: a ring of light whose outline is itself frequency-modulated, with rings travelling outwards
    fmFade = first ? (s.fm ? 1.0f : 0.0f) : approach (fmFade, s.fm ? 1.0f : 0.0f, 5.0f, 5.0f, seconds);
    fmSpin = std::fmod (fmSpin + seconds * (0.6f + 2.2f * s.breath), 1000.0f);

    if (haloMoved || fmFade > 0.01f)
    {
        needsRepaint = false;
        repaint();
    }
    else if (needsRepaint)
    {
        needsRepaint = false;
        repaint (beingArea());
    }
}

Rectangle<int> Being::beingArea() const
{
    if (frames == nullptr)
        return getLocalBounds();

    const float k = (float) frames->cell / diameter;
    const auto being = Rectangle<float> (diameter, diameter).withCentre (getLocalBounds().toFloat().getCentre());
    const auto& a = frames->area;
    return Rectangle<float> (being.getX() + (float) a.getX() / k, being.getY() + (float) a.getY() / k,
                             (float) a.getWidth() / k, (float) a.getHeight() / k).getSmallestIntegerContainer().expanded (1);
}

void Being::renderHaloLayer (float scale)
{
    const int w = jmax (1, (int) std::ceil ((float) getWidth() * scale)), h = jmax (1, (int) std::ceil ((float) getHeight() * scale));

    if (haloLayer.isNull() || haloLayer.getWidth() != w || haloLayer.getHeight() != h)
    {
       #if JUCE_WINDOWS
        // composited on the CPU, so it stays off Direct2D (no GPU read-backs each time it is redrawn)
        haloLayer = Image (Image::ARGB, w, h, true, SoftwareImageType());
       #else
        haloLayer = Image (Image::ARGB, w, h, true);
       #endif
    }
    else
        haloLayer.clear (haloLayer.getBounds());

    haloLayerScale = scale;
    haloDirty = false;

    Graphics g (haloLayer);
    const auto turn = AffineTransform::rotation (shownHaloAngle).translated (getLocalBounds().toFloat().getCentre())
                                                                .scaled ((float) w / (float) getWidth(), (float) h / (float) getHeight());

    auto drawHalo = [&g, &turn] (const Halo& layer, float alpha)
    {
        if (alpha <= 0.004f || layer.lines.isEmpty())
            return;

        g.setColour (layer.colour.interpolatedWith (Colours::white, 0.3f).withAlpha (jmin (1.0f, 0.5f * alpha)));
        g.fillPath (layer.lines, turn);
    };

    drawHalo (previousHalo, shownPreviousAlpha);
    drawHalo (halo, shownHaloAlpha);
}

void Being::settle()
{
    matrixMix = 1.0f;
    matrix = toMatrix;
    haloMix = 1.0f;
    previousHalo = {};
    shownHaloAngle = haloAngle;
    shownHaloAlpha = haloBrightness;
    shownPreviousAlpha = 0.0f;
    haloDirty = true;
    updateComposite (true);
    repaint();
}

void Being::updateComposite (bool haloMoved)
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
    const bool merged = isMerged();

    if (compositeValid && ! (merged && haloMoved) && i0 == shownFrame && mix == shownMix && matrix == shownMatrix && glowWord == shownGlow)
        return;

    // merged: the whole square (halo included) at the frames' scale; otherwise just the being's own area
    const float k = pixelScale();
    const auto& area = frames->area;
    const int w = merged ? jmax (1, (int) std::ceil ((float) getWidth() * k)) : area.getWidth();
    const int h = merged ? jmax (1, (int) std::ceil ((float) getHeight() * k)) : area.getHeight();
    const Point<int> origin = merged ? Point<int> (roundToInt (((float) w - (float) frames->cell) * 0.5f) + area.getX(),
                                                   roundToInt (((float) h - (float) frames->cell) * 0.5f) + area.getY())
                                     : Point<int>();

    const bool resized = composited.isNull() || composited.getWidth() != w || composited.getHeight() != h || compositedMerged != merged;

    if (resized)
    {
        composited = Image (Image::ARGB, w, h, false);
        compositedMerged = merged;
        makeGlowMask();
    }

    if (merged && (haloDirty || haloLayer.isNull() || std::abs (haloLayerScale - k) > 0.001f))
    {
        const auto haloStart = Time::getMillisecondCounterHiRes();
        renderHaloLayer (k);
        costMs += Time::getMillisecondCounterHiRes() - haloStart;
    }

    auto layer = [this, origin] (int i)
    {
        Layer l;
        l.image = &frames->frames[(size_t) i];
        l.offset = frames->offsets[(size_t) i] + origin;
        l.keep = frames->keep.empty() ? nullptr : &frames->keep[(size_t) i];
        return l;
    };

    // when only the frames changed, only the being's own pixels need redoing
    Rectangle<int> region;
    if (merged && ! haloMoved && ! resized && compositeValid)
        region = Rectangle<int> (origin.x, origin.y, area.getWidth(), area.getHeight()).expanded (1);

    const auto start = Time::getMillisecondCounterHiRes();
    composite (composited, layer (i0), layer (i1), (float) mix / 64.0f, matrix, glowMask.get(), glowWord,
               merged ? &haloLayer : nullptr, region);
    const auto spent = Time::getMillisecondCounterHiRes() - start;
    worstCompositeMs = jmax (worstCompositeMs, spent);
    costMs += spent;

    needsRepaint = true;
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
    const auto paintStart = Time::getMillisecondCounterHiRes();
    paintedScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto centre = getLocalBounds().toFloat().getCentre();

    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);                                        // images take the current colour's alpha

    if (compositedMerged && composited.isValid())
    {
        // halo, glow and being in one image, made for this scale: a straight copy (enlarged when the art is smaller)
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (composited, getLocalBounds().toFloat());
    }
    else
    {
        // drawn at another scale for a moment (while the frames are remade after a resize): halo, then the being
        const float scale = jlimit (0.25f, 8.0f, paintedScale);

        if (haloDirty || haloLayer.isNull() || std::abs (scale - haloLayerScale) > 0.001f)
            renderHaloLayer (scale);

        g.drawImage (haloLayer, getLocalBounds().toFloat());

        if (frames != nullptr && composited.isValid())
        {
            const float k = pixelScale();
            const auto being = Rectangle<float> (diameter, diameter).withCentre (centre);
            const auto& a = frames->area;
            g.drawImage (composited, Rectangle<float> (being.getX() + (float) a.getX() / k, being.getY() + (float) a.getY() / k,
                                                       (float) a.getWidth() / k, (float) a.getHeight() / k));
        }

        // switch to the merged image on the next tick if the scale now matches
        if (frames != nullptr && compositedMerged != isMerged())
            compositeValid = false;
    }

    if (fmFade > 0.01f)
    {
        const float radius = diameter * 0.5f;
        const auto cyan = Colour (0xff7df9ff), magenta = Colour (0xffff8af5);
        const auto light = cyan.interpolatedWith (magenta, jlimit (0.0f, 1.0f, state.breath));

        Path ring;                                              // r = R (1 + depth sin (7 a + index sin (2 a + t))): FM, drawn
        const float index = 2.0f + 2.5f * state.breath, depth = 0.028f + 0.02f * state.breath;
        for (int i = 0; i <= 180; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 180.0f;
            const float r = radius * 1.01f * (1.0f + depth * std::sin (7.0f * a + index * std::sin (2.0f * a + fmSpin * 3.0f)));
            const auto pt = centre + Point<float> (std::cos (a), std::sin (a)) * r;
            if (i == 0) ring.startNewSubPath (pt); else ring.lineTo (pt);
        }
        ring.closeSubPath();
        g.setColour (light.withAlpha (0.16f * fmFade));
        g.strokePath (ring, PathStrokeType (5.0f, PathStrokeType::curved));
        g.setColour (light.withAlpha (0.8f * fmFade));
        g.strokePath (ring, PathStrokeType (1.4f, PathStrokeType::curved));

        for (int j = 0; j < 3; ++j)                             // rings travelling outwards, fading as they go
        {
            const float u = std::fmod (fmSpin * 0.35f + (float) j / 3.0f, 1.0f);
            const float r = radius * (0.66f + 0.4f * u);
            g.setColour (light.withAlpha (0.45f * fmFade * (1.0f - u) * (state.on ? 1.0f : 0.4f)));
            g.drawEllipse (centre.x - r, centre.y - r, 2.0f * r, 2.0f * r, 1.2f);
        }
    }

    costMs += Time::getMillisecondCounterHiRes() - paintStart;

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
