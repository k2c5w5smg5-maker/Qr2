// The celestial view's palette, fonts and image plumbing: colourways for the beings, a resampler for the
// pre-rendered sprites, and the loader that decodes the artwork on background threads.
#pragma once

#include "../Controls.h"

namespace skweepy::ui::celestial
{

namespace colour
{
    inline const juce::Colour gold      { 0xffe9c87e };   // labels, rules
    inline const juce::Colour goldLight { 0xfffde9b8 };   // highlights, lit text
    inline const juce::Colour goldDeep  { 0xffb3863a };   // engraved lines
    inline const juce::Colour goldDark  { 0xff4a3412 };
    inline const juce::Colour ivory     { 0xfff8f1e0 };   // values
    inline const juce::Colour ivoryDim  { 0xffc7bdb0 };
    inline const juce::Colour night     { 0xff0b0918 };   // glass
}

juce::Font serif (float height, bool bold = false);         // a book serif (Palatino where there is one)
juce::Font caps (float height, float spacing = 0.14f);      // letter-spaced serif capitals for names and titles

// The colourway of each wave: Sine gold (the art as rendered), Triangle emerald, Saw crimson, Square sapphire,
// Custom amethyst, Sample pearl. Indices follow samplerWaveNames().
namespace wave { enum { sine = 0, triangle, saw, square, custom, sample, count }; }
juce::Colour waveColour (int wave);
juce::String waveName (int wave);

// The colourway an oscillator is drawn in. The left angel (oscillator 2, the Ophan) is always gold, whatever it plays:
// the wave shows in its halo pattern and on its wave buttons.
inline int colourwayOf (int oscillator, int wave) noexcept   { return oscillator == 1 ? wave::sine : wave; }

//==============================================================================
// Which parts of a being keep their own colours when it takes a wave's colourway (the rest follows the wave).
// The switch for each being is keepRuleFor() in CelestialArt.cpp.
enum class KeepRule
{
    none,           // everything follows the colourway (or the being is always gold anyway: the ophan)
    centre,         // the tongue: whatever sits inside the ring keeps its natural colours, unless it is gold metal;
                    // the ring, the triangle and the glow follow the colourway
    allButGold      // the seraph: every colour of its feathers, linings and eyes stays; only its gold follows the colourway
};
KeepRule keepRuleFor (int being);

// One frame's mask: 0..255 for how far each pixel keeps its own colour, stored only over `area` (in frame pixels).
struct KeepMask
{
    juce::Rectangle<int> area;
    std::vector<juce::uint8> values;
};

//==============================================================================
// A colour transform for premultiplied pixels: rgb' = m * rgb, alpha' = alpha * a. It is linear, so blending two
// transforms gives exactly the crossfade of what they produce.
struct ColourMatrix
{
    std::array<float, 9> m { 1.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f,  0.0f, 0.0f, 1.0f };
    float alpha = 1.0f;
    float keep = 1.0f;                                      // how far marked pixels keep their own colour (0 for the ghost)

    static ColourMatrix forWave (int wave);                 // Sine: the identity
    static ColourMatrix ghost();                            // a switched-off oscillator: moonlit, faint
    ColourMatrix blendedWith (const ColourMatrix& other, float amountOfOther) const;
    ColourMatrix scaled (float brightness, float alphaScale) const;
    bool isIdentity() const noexcept;
    bool operator== (const ColourMatrix&) const noexcept;
    bool operator!= (const ColourMatrix& o) const noexcept  { return ! operator== (o); }
};

//==============================================================================
// Pixel helpers. Thread-safe: they only use Image::BitmapData, never a Graphics context.

// Resamples sourceArea of an ARGB or RGB image into a new width x height ARGB image (or RGB when `opaque`):
// bilinear when enlarging, area-averaging when shrinking, so sprites stay crisp and calm at any size.
// Pixels outside sourceLimit count as transparent.
juce::Image resample (const juce::Image& source, juce::Rectangle<float> sourceArea, juce::Rectangle<int> sourceLimit,
                      int width, int height, const juce::ImageType& type, bool opaque = false);

// The smallest rectangle of `area` holding every pixel with any alpha.
juce::Rectangle<int> opaqueBounds (const juce::Image&, juce::Rectangle<int> area);

// dest = matrix * mix (a, b, t), with a and b placed at their offsets inside dest (outside them = transparent),
// laid over a glow: `glowColour` (premultiplied ARGB) shaped by `glowMask` (one byte per dest pixel), if given.
// keepA / keepB (one byte per pixel of a / b, or null) mark pixels that keep their own colour instead of the
// colourway, as far as the matrix's `keep` allows.
struct Layer
{
    const juce::Image* image = nullptr;
    juce::Point<int> offset;
    const KeepMask* keep = nullptr;
};
// `under` (premultiplied ARGB, the size of dest, or null) is laid under everything (the halo); only `region` of
// dest is written (empty: all of it).
void composite (juce::Image& dest, Layer a, Layer b, float t, const ColourMatrix&,
                const juce::uint8* glowMask = nullptr, juce::uint32 glowColour = 0,
                const juce::Image* under = nullptr, juce::Rectangle<int> region = {});

// Which pixels keep their own colour when the image is recoloured, built for one frame of a being.
// `centre` is the middle of the being in the frame's pixels, `radius` the inner edge of its ring.
KeepMask colourKeepMask (const juce::Image& frame, KeepRule, juce::Point<float> centre, float radius);

//==============================================================================
// Decodes the artwork and builds the per-size images on background threads, so opening the editor and
// resizing it never stall the message thread for long. Results are picked up by collect() on the message thread.
class ArtLoader
{
public:
    ArtLoader();
    ~ArtLoader();                                           // cancels what is still running and waits for it

    enum Being { eye = 0, ophan, seraph, numBeings };      // "eye": oscillator 1, drawn as the tongue (from eye.png)

    // the 36 frames of a being at one size, each cropped to its visible pixels
    struct BeingFrames
    {
        int cell = 0;                                       // frame size in pixels
        int nativeCell = 0;                                 // frame size in the artwork
        juce::Rectangle<int> area;                          // union of the frames' visible pixels, inside the cell
        std::vector<juce::Image> frames;                    // software images
        std::vector<juce::Point<int>> offsets;              // of each frame inside `area`
        std::vector<KeepMask> keep;                         // per frame (or empty): where pixels keep their own colour
        size_t bytes() const;
    };
    using FramesPtr = std::shared_ptr<const BeingFrames>;

    struct Sky
    {
        juce::Image image;                                  // native image, ready to draw
        float scale = 0.0f;                                 // pixels per design unit
    };

    // the background: the sky scaled to the view, with `decorate` drawn over it (soft shapes only: it runs on a
    // background thread with a software renderer, so it must not use fonts or touch any component)
    using Decorator = std::function<void (juce::Graphics&)>;

    void requestSprites();
    void requestBeing (int being, int cellPixels);
    void requestSky (float scale, Decorator decorate);

    int nativeCell (int being) const;                       // 0 until the being's sheet has been read once

    bool collect();                                         // message thread: adopts finished work; true if anything changed
    void waitForPending (int timeoutMs);                    // blocks until the requested work is done (first paint)
    bool isBusy() const;

    const juce::Image& knobSheet() const noexcept           { return knob; }
    const juce::Image& orbSheet() const noexcept            { return orb; }
    const juce::Image& faderCap() const noexcept            { return cap; }
    FramesPtr frames (int being) const                      { return beings[(size_t) being]; }
    const Sky& sky() const noexcept                         { return currentSky; }

    size_t bytesInUse() const;                              // decoded and cached images held now

    static constexpr int knobColumns = 10, knobFrames = 101;

    // The beings' loops: square cells, left to right, top to bottom. The number of columns of each sheet is set in
    // loopColumns() (CelestialArt.cpp); the frame size and the number of frames come from the sheet itself (the frames
    // are the cells up to the first empty one). defaultLoopFrames is only used before a sheet has been read.
    static int loopColumns (int being);
    static constexpr int defaultLoopFrames = 36;

private:
    struct Shared;
    std::shared_ptr<Shared> shared;
    std::unique_ptr<juce::ThreadPool> pool;

    juce::Image knob, orb, cap;
    std::array<FramesPtr, numBeings> beings;
    std::array<int, numBeings> requestedCell {};
    Sky currentSky;
    float requestedSkyScale = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArtLoader)
};

//==============================================================================
// A small cache of one sprite cell scaled to the exact pixel size it is drawn at (crisp, no resampling at paint).
class SpriteCache
{
public:
    // draws cell `index` of a sheet with `columns` columns into `area`, at the physical scale of `g`
    void draw (juce::Graphics&, const juce::Image& sheet, int columns, int index, juce::Rectangle<float> area, float opacity = 1.0f);
    void reset()                                            { image = {}; }

private:
    juce::Image image;
    const void* sheetId = nullptr;
    int shownIndex = -1, shownW = 0, shownH = 0;
};

//==============================================================================
// Drawing helpers shared by the celestial components.
void drawGlass (juce::Graphics&, juce::Rectangle<float>, float corner, float strength = 1.0f);   // dark glass with a gold rim
void drawCaption (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification = juce::Justification::centred,
                  float size = 11.0f, bool rules = true);                                         // "--- FILTER ---"
void drawSparkle (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour);       // four-point star
void drawShadowedText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                       const juce::Font&, juce::Colour, float shadowAlpha = 0.75f);
void drawGlyph (juce::Graphics&, const juce::String& glyph, juce::Rectangle<float> area, juce::Colour, float thickness = 1.6f);  // prev, next, close, load, smooth

} // namespace skweepy::ui::celestial
