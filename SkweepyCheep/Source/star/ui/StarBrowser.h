// Magpipes: the browse view. It takes the place of the top row, the strip and the lower editor (the macros, the pattern keys and
// the keyboard stay below it). At the left the categories: the families of the factory presets and the kinds in each. In the
// middle the list of presets, with a search box and filters on top: all, factory or yours, and starred only. At the right the
// sound that is loaded now: its name, its star, its macro names, and saving, renaming and deleting your own presets.
// A click on a row loads that preset. A click on a row's star keeps it in the starred list. The stars are kept in a small text
// file, Favourites.txt, in the folder where your presets go, so they are the same in every project and every copy of Magpipes.
// The list itself (PresetList) and what it is made of (PresetCatalog) are kept apart so the play view can show the list too.
#pragma once

#include "StarUiBase.h"

#include <set>

namespace skweepy::star::gui
{

// ---- one preset the browser can show ---------------------------------------------------------------------------------------------------
struct PresetEntry
{
    String name, category;                                 // a factory preset's category is "Family / Kind"; yours have "Yours"
    int factory = -1;                                      // its place in the factory bank; -1 for one of your presets (-2: neither)
    bool isUser() const                                    { return factory == -1; }
    String family() const                                  { return category.upToFirstOccurrenceOf ("/", false, false).trim(); }
    String kind() const                                    { return category.contains ("/") ? category.fromFirstOccurrenceOf ("/", false, false).trim() : String(); }
    String key() const                                     { return (isUser() ? "yours: " : "factory: ") + name; }   // how its star is written down
};

// ---- the presets, the stars and the filters ----------------------------------------------------------------------------------------------
class PresetCatalog
{
public:
    enum Source { allSources = 0, factoryOnly, userOnly };
    static String userCategory()                           { return "Yours"; }
    static String favouritesFileName()                     { return "Favourites.txt"; }

    explicit PresetCatalog (StarProcessor& p) : proc (p)    { rebuild(); }

    // reads the factory bank, your presets and the stars again
    void rebuild()
    {
        entries.clear();
        const auto& fp = proc.getFactoryPresets();
        for (int i = 0; i < (int) fp.size(); ++i) entries.push_back ({ String (fp[(size_t) i].name), String (fp[(size_t) i].category), i });
        userNames = proc.getUserPresetNames();
        for (const auto& n : userNames) entries.push_back ({ n, userCategory(), -1 });
        readStars();
        ++revision;
    }
    // your presets or the folder they are in changed since the last rebuild (a quick look at the folder)
    bool outOfDate() const                                 { return proc.getUserPresetNames() != userNames || favouritesFile() != starFile; }
    int getRevision() const                                { return revision; }
    const std::vector<PresetEntry>& all() const            { return entries; }

    // ---- the filters: every one of them must let a preset through
    String search;                                         // every word must be in the name or the category (any case)
    String category;                                       // empty: all; "Bass": the family; "Bass / Reese": one kind
    int source = allSources;
    bool starredOnly = false;

    bool passes (const PresetEntry& e) const
    {
        if (source == factoryOnly && e.isUser()) return false;
        if (source == userOnly && ! e.isUser()) return false;
        if (starredOnly && ! starred (e)) return false;
        if (category.isNotEmpty() && ! inCategory (e, category)) return false;
        for (const auto& word : StringArray::fromTokens (search, " ", "\""))
            if (word.isNotEmpty() && ! e.name.containsIgnoreCase (word) && ! e.category.containsIgnoreCase (word)) return false;
        return true;
    }
    static bool inCategory (const PresetEntry& e, const String& cat)
    {
        if (cat.contains ("/")) return e.category == cat;
        return e.family() == cat;
    }
    std::vector<int> shown() const
    {
        std::vector<int> out;
        for (int i = 0; i < (int) entries.size(); ++i) if (passes (entries[(size_t) i])) out.push_back (i);
        return out;
    }

    // ---- the categories: each family, and under it its kinds when it has more than one, in the bank's order
    struct Category { String key, label; int depth = 0; };
    std::vector<Category> categories() const
    {
        std::vector<Category> out { { {}, "All presets", 0 } };
        StringArray families, kinds;
        for (const auto& e : entries) if (! e.isUser()) { families.addIfNotAlreadyThere (e.family());  kinds.addIfNotAlreadyThere (e.category); }
        for (const auto& f : families)
        {
            out.push_back ({ f, f, 0 });
            StringArray in;
            for (const auto& k : kinds) if (k.upToFirstOccurrenceOf ("/", false, false).trim() == f) in.add (k);
            if (in.size() > 1 || (in.size() == 1 && in[0].fromFirstOccurrenceOf ("/", false, false).trim() != f))
                for (const auto& k : in) out.push_back ({ k, k.fromFirstOccurrenceOf ("/", false, false).trim(), 1 });
        }
        return out;
    }
    int countIn (const String& cat) const
    {
        int n = 0;
        for (const auto& e : entries) if (cat.isEmpty() || inCategory (e, cat)) ++n;
        return n;
    }

    // ---- the stars, in Favourites.txt beside your presets
    File favouritesFile() const                            { return proc.getUserPresetFolder().getChildFile (favouritesFileName()); }
    bool starred (const PresetEntry& e) const              { return stars.count (e.key()) > 0; }
    int starCount() const                                  { return (int) stars.size(); }
    // puts the star on or takes it off, and writes the file; false when the file could not be written
    bool setStarred (const PresetEntry& e, bool on)
    {
        if (on == starred (e)) return true;
        if (on) stars.insert (e.key()); else stars.erase (e.key());
        ++revision;
        return writeStars();
    }

    // ---- loading
    void load (int index)
    {
        if (! isPositiveAndBelow (index, (int) entries.size())) return;
        const auto& e = entries[(size_t) index];
        chosen = index;
        if (e.isUser()) proc.loadUserPreset (e.name);
        else proc.loadFactoryPreset (e.factory);
    }
    // the entry that is loaded now: the one chosen here last while its name is still the preset's, else the first of that name
    int current() const
    {
        const auto name = proc.getCurrentPresetName();
        if (isPositiveAndBelow (chosen, (int) entries.size()) && entries[(size_t) chosen].name == name) return chosen;
        for (int i = 0; i < (int) entries.size(); ++i) if (entries[(size_t) i].name == name) return i;
        return -1;
    }
    int find (const String& name, bool user) const
    {
        for (int i = 0; i < (int) entries.size(); ++i) if (entries[(size_t) i].name == name && entries[(size_t) i].isUser() == user) return i;
        return -1;
    }

    // ---- your presets
    // saves the sound as it is now under this name (the name then shows on the header)
    Result save (const String& name)
    {
        const auto res = proc.saveUserPreset (name);
        rebuild();
        if (res.wasOk()) chosen = find (proc.getCurrentPresetName(), true);
        return res;
    }
    // gives one of your presets a new name; its star goes with it. When it is the sound loaded now and nothing has been changed
    // since, it is loaded again under the new name so the header shows it.
    Result rename (const String& from, const String& toName)
    {
        const auto to = File::createLegalFileName (toName.trim());
        if (to.isEmpty()) return Result::fail ("Give the preset a name.");
        if (! userNames.contains (from)) return Result::fail ("There is no preset of yours called \"" + from + "\".");
        if (to == from) return Result::ok();
        if (userNames.contains (to)) return Result::fail ("You already have a preset called \"" + to + "\".");
        const auto folder = proc.getUserPresetFolder();
        File file;
        for (const auto& f : folder.findChildFiles (File::findFiles, false))
            if (f.getFileNameWithoutExtension() == from && f.getFileName() != favouritesFileName() && ! f.hasFileExtension ("txt")) { file = f;  break; }
        if (! file.existsAsFile() || ! file.moveFileTo (folder.getChildFile (to + file.getFileExtension())))
            return Result::fail ("Could not rename \"" + from + "\".");
        const bool wasStarred = stars.erase (PresetEntry { from, userCategory(), -1 }.key()) > 0;
        if (wasStarred) { stars.insert (PresetEntry { to, userCategory(), -1 }.key());  writeStars(); }
        const bool loadedNow = proc.getCurrentPresetName() == from && (current() < 0 || entries[(size_t) current()].isUser());
        rebuild();
        if (loadedNow && ! proc.isModified()) load (find (to, true));
        return Result::ok();
    }
    // deletes one of your presets and its star
    Result remove (const String& name)
    {
        if (! userNames.contains (name)) return Result::fail ("There is no preset of yours called \"" + name + "\".");
        if (! proc.deleteUserPreset (name)) { rebuild();  return Result::fail ("Could not delete \"" + name + "\"."); }
        if (stars.erase (PresetEntry { name, userCategory(), -1 }.key()) > 0) writeStars();
        rebuild();
        return Result::ok();
    }

private:
    void readStars()
    {
        stars.clear();
        starFile = favouritesFile();
        StringArray lines;
        if (starFile.existsAsFile()) starFile.readLines (lines);
        for (auto line : lines)
        {
            line = line.trim();
            if (line.isNotEmpty() && ! line.startsWithChar ('#')) stars.insert (line);
        }
    }
    bool writeStars()
    {
        starFile = favouritesFile();
        if (! starFile.getParentDirectory().createDirectory()) return false;
        String text ("# Magpipes: your starred presets, one on each line\n");
        for (const auto& s : stars) text << s << "\n";
        return starFile.replaceWithText (text);
    }

    StarProcessor& proc;
    std::vector<PresetEntry> entries;
    StringArray userNames;
    std::set<String> stars;
    File starFile;
    int chosen = -1, revision = 0;
};

// a small dot between two words
inline String dotted (const String& a, const String& b)    { return b.isEmpty() ? a : a + String::fromUTF8 ("  \xc2\xb7  ") + b; }

// ---- our own star: five points, filled when it is on ------------------------------------------------------------------------------------
inline void drawStar (Graphics& g, Rectangle<float> r, bool on, Colour lit, Colour unlit)
{
    Path p;
    const auto c = r.getCentre();
    const float outer = jmin (r.getWidth(), r.getHeight()) * 0.5f, inner = outer * 0.45f;
    for (int i = 0; i < 10; ++i)
    {
        const float a = MathConstants<float>::pi * (float) i / 5.0f;
        const float rad = (i % 2 == 0) ? outer : inner;
        const Point<float> pt (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    p.closeSubPath();
    if (on)
    {
        g.setColour (lit.withAlpha (0.25f));
        g.strokePath (p, PathStrokeType (3.0f, PathStrokeType::curved));
        g.setColour (lit);
        g.fillPath (p);
    }
    else
    {
        g.setColour (unlit);
        g.strokePath (p, PathStrokeType (1.1f, PathStrokeType::curved));
    }
}

// a round button with our star on it, lit when the preset has its star
class StarButton final : public Button
{
public:
    StarButton() : Button ("star")                         {}
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float d = jmin (r.getWidth(), r.getHeight());
        const auto disc = Rectangle<float> (d, d).withCentre (r.getCentre());
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillEllipse (disc);
        g.setColour ((getToggleState() ? runningLight() : pal.accent).withAlpha (isEnabled() ? (over ? 0.8f : 0.45f) : 0.15f));
        g.drawEllipse (disc.reduced (0.7f), 1.2f);
        drawStar (g, disc.reduced (d * 0.24f).translated (0.0f, down ? 0.6f : 0.0f), getToggleState(), runningLight(),
                  pal.label.withAlpha (isEnabled() ? 0.7f : 0.25f));
    }
};

// a card with a title on its head, as the sections of the top row have
class BrowseCard : public Component
{
public:
    static constexpr int headH = 24;
    explicit BrowseCard (const String& t) : title (t)      {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 11.5f));
        g.drawFittedText (title, getLocalBounds().removeFromTop (headH).withTrimmedLeft (10), Justification::centredLeft, 1, 0.7f);
    }
protected:
    static void word (Graphics& g, const Palette& pal, const String& text, Rectangle<int> r, Justification j = Justification::centredLeft, float alpha = 0.7f)
    {
        g.setColour (pal.label.withMultipliedAlpha (alpha));
        g.setFont (spaced (8.5f, 0.12f));
        g.drawFittedText (text, r, j, 1, 0.7f);
    }
    String title;
};

// ---- the categories at the left --------------------------------------------------------------------------------------------------------
class CategoryList final : public BrowseCard
{
public:
    static constexpr int rowH = 23;
    explicit CategoryList (PresetCatalog& c) : BrowseCard ("CATEGORIES"), catalog (c)  { refresh(); }
    std::function<void (const String&)> onPick;
    void refresh()                                         { rows = catalog.categories();  repaint(); }
    const std::vector<PresetCatalog::Category>& items() const   { return rows; }
    Rectangle<int> rowBounds (int i) const                 { return { 6, headH + 4 + i * rowH, getWidth() - 12, rowH - 1 }; }
    int rowAt (Point<int> p) const
    {
        for (int i = 0; i < (int) rows.size(); ++i) if (rowBounds (i).contains (p)) return i;
        return -1;
    }
    void mouseUp (const MouseEvent& e) override
    {
        const int i = rowAt (e.getPosition());
        if (i >= 0 && onPick) onPick (rows[(size_t) i].key);
    }
    void paint (Graphics& g) override
    {
        BrowseCard::paint (g);
        const auto& pal = palOf (*this);
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto& c = rows[(size_t) i];
            const auto r = rowBounds (i);
            if (r.getBottom() > getHeight() - 4) break;
            const bool on = c.key == catalog.category;
            if (on)
            {
                g.setColour (pal.accent.withAlpha (0.22f));
                g.fillRoundedRectangle (r.toFloat(), 5.0f);
                g.setColour (pal.accent);
                g.fillRoundedRectangle (r.withWidth (3).reduced (0, 4).toFloat(), 1.5f);
            }
            auto text = r.withTrimmedLeft (10 + c.depth * 14).withTrimmedRight (8);
            const auto count = text.removeFromRight (34);
            g.setColour (on ? Colours::white : (c.depth == 0 ? pal.title : pal.label.withMultipliedAlpha (0.85f)));
            g.setFont (c.depth == 0 ? spaced (12.5f, 0.08f) : thin (12.5f));
            g.drawFittedText (c.label, text, Justification::centredLeft, 1, 0.8f);
            g.setColour (pal.label.withMultipliedAlpha (0.45f));
            g.setFont (thin (10.5f));
            g.drawText (String (catalog.countIn (c.key)), count, Justification::centredRight);
        }
    }
private:
    PresetCatalog& catalog;
    std::vector<PresetCatalog::Category> rows;
};

// ---- the list of presets, with the search and the filters on top ------------------------------------------------------------------------
class PresetList final : public BrowseCard, private ListBoxModel
{
public:
    static constexpr int rowH = 24, starW = 30;
    explicit PresetList (PresetCatalog& c) : BrowseCard ("PRESETS"), catalog (c)
    {
        search.setTextToShowWhenEmpty ("Search names and categories", Colours::white.withAlpha (0.35f));
        search.setFont (thin (14.0f));
        search.setIndents (8, 5);
        search.setTooltip ("Type part of a name or a category, for example \"bass\" or \"reese\"");
        search.onTextChange = [this] { catalog.search = search.getText();  refresh(); };
        search.onEscapeKey = [this] { search.clear();  catalog.search = {};  refresh(); };
        addAndMakeVisible (search);
        const char* names[] = { "ALL", "FACTORY", "YOURS" };
        const char* tips[] = { "Factory presets and yours", "Only the presets that come with Magpipes", "Only the presets you saved" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = sourceButtons[(size_t) i];
            b.setButtonText (names[i]);
            b.setTooltip (tips[i]);
            b.setConnectedEdges ((i > 0 ? Button::ConnectedOnLeft : 0) | (i < 2 ? Button::ConnectedOnRight : 0));
            b.onClick = [this, i] { catalog.source = i;  refresh(); };
            addAndMakeVisible (b);
        }
        starredButton.setButtonText ("STARRED");
        starredButton.setTooltip ("Only the presets you gave a star");
        starredButton.onClick = [this] { catalog.starredOnly = ! catalog.starredOnly;  refresh(); };
        addAndMakeVisible (starredButton);
        list.setModel (this);
        list.setRowHeight (rowH);
        list.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
        list.setColour (ListBox::outlineColourId, Colours::transparentBlack);
        list.getVerticalScrollBar().setColour (ScrollBar::thumbColourId, Colour (0xff3dffb0).withAlpha (0.45f));
        list.setMultipleSelectionEnabled (false);
        addAndMakeVisible (list);
        refresh();
    }
    ~PresetList() override                                 { list.setModel (nullptr); }

    // shows the presets the filters let through, and marks the one loaded now
    void refresh()
    {
        shownRows = catalog.shown();
        list.updateContent();
        for (int i = 0; i < 3; ++i) sourceButtons[(size_t) i].setToggleState (catalog.source == i, dontSendNotification);
        starredButton.setToggleState (catalog.starredOnly, dontSendNotification);
        if (search.getText() != catalog.search) search.setText (catalog.search, dontSendNotification);
        markCurrent (false);
        list.repaint();
        repaint();
    }
    // keeps the loaded preset marked; `reveal` scrolls it into view when it changed
    void markCurrent (bool reveal)
    {
        const int cur = catalog.current();
        const int row = rowOf (cur);
        if (row >= 0) { if (! list.isRowSelected (row)) list.selectRow (row, ! reveal, true); }
        else list.deselectAllRows();
        if (reveal && row >= 0) list.scrollToEnsureRowIsOnscreen (row);
        shownCurrent = cur;
    }
    void tick()
    {
        if (catalog.current() != shownCurrent) { markCurrent (true);  list.repaint(); }
    }

    // for the check tool and the play view
    int rows() const                                       { return (int) shownRows.size(); }
    const PresetEntry& entry (int row) const               { return catalog.all()[(size_t) shownRows[(size_t) jlimit (0, jmax (0, rows() - 1), row)]]; }
    int rowOf (int index) const
    {
        for (int r = 0; r < rows(); ++r) if (shownRows[(size_t) r] == index) return r;
        return -1;
    }
    // as if it were typed (the box tells of typing a moment later; this does not wait for it)
    void setSearch (const String& text)                    { search.setText (text, dontSendNotification);  catalog.search = text;  refresh(); }
    Rectangle<int> rowArea (int row) const                 { return getLocalArea (&list, list.getRowPosition (row, true)); }
    // a click on a row: on its star, the star goes on or off; anywhere else, the preset is loaded
    void rowClicked (int row, bool onStar)
    {
        if (! isPositiveAndBelow (row, rows())) return;
        const int index = shownRows[(size_t) row];
        const auto& e = catalog.all()[(size_t) index];
        if (onStar)
        {
            catalog.setStarred (e, ! catalog.starred (e));
            if (catalog.starredOnly) refresh(); else list.repaintRow (row);
            if (onStarsChanged) onStarsChanged();
            return;
        }
        catalog.load (index);
        markCurrent (false);
        list.repaint();
        if (onLoaded) onLoaded();
    }
    std::function<void()> onLoaded, onStarsChanged;
    // narrow: the list in the play view (300 wide) leaves out the category column and draws its filters smaller
    void setCompact (bool narrow)                          { compact = narrow;  resized();  repaint(); }
    bool isCompact() const                                 { return compact; }

    TextEditor search;
    std::array<TextButton, 3> sourceButtons;
    TextButton starredButton;
    ListBox list { "presets" };

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 0).withTrimmedTop (headH + 2);
        auto line = r.removeFromTop (28);
        search.setBounds (line.withTrimmedRight (compact ? 44 : 110));
        r.removeFromTop (8);
        line = r.removeFromTop (22);
        const int sourceW = compact ? jmax (40, (line.getWidth() - 96) / 3) : 78;
        for (auto& b : sourceButtons) b.setBounds (line.removeFromLeft (sourceW));
        line.removeFromLeft (compact ? 6 : 12);
        starredButton.setBounds (line.removeFromLeft (compact ? jmin (70, line.getWidth() - 20) : 100));
        r.removeFromTop (6);
        header = r.removeFromTop (18);
        list.setBounds (r.withTrimmedBottom (8));
    }
    void paint (Graphics& g) override
    {
        BrowseCard::paint (g);
        const auto& pal = palOf (*this);
        drawScreen (g, pal, list.getBounds().expanded (2).toFloat(), 6.0f);
        // the count, right of the search box
        word (g, pal, String (rows()) + (compact ? String() : rows() == 1 ? " PRESET" : " PRESETS"), search.getBounds().withX (search.getRight() + 8).withWidth (getWidth() - search.getRight() - 18),
              Justification::centredRight, 0.85f);
        // a small star on the STARRED button
        const auto sb = starredButton.getBounds().toFloat();
        drawStar (g, Rectangle<float> (11.0f, 11.0f).withCentre ({ sb.getRight() + 12.0f, sb.getCentreY() }), catalog.starredOnly, runningLight(), pal.label.withAlpha (0.6f));
        // the heads of the columns
        word (g, pal, "NAME", header.withTrimmedLeft (starW + 4));
        if (! compact) word (g, pal, "CATEGORY", header.withTrimmedLeft (list.getVisibleRowWidth() - categoryW - 70).withWidth (categoryW));
    }
    void paintOverChildren (Graphics& g) override
    {
        if (rows() > 0) return;
        const auto& pal = palOf (*this);
        String text ("No preset matches.");
        if (catalog.source == PresetCatalog::userOnly && catalog.search.isEmpty() && catalog.category.isEmpty() && ! catalog.starredOnly)
            text = "You have no presets of your own yet. SAVE keeps the sound as it is now.";
        else if (catalog.starredOnly && catalog.starCount() == 0)
            text = "No preset has a star yet. Click the star at the left of a row.";
        g.setColour (pal.label.withMultipliedAlpha (0.6f));
        g.setFont (thin (13.5f));
        g.drawFittedText (text, list.getBounds().reduced (20).withHeight (60), Justification::centred, 2, 0.9f);
    }

private:
    static constexpr int categoryW = 220;
    int getNumRows() override                              { return rows(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, rows())) return;
        const auto& pal = palOf (*this);
        const auto& e = entry (row);
        auto r = Rectangle<int> (w, h);
        if (row % 2 == 1) { g.setColour (Colours::white.withAlpha (0.025f));  g.fillRect (r); }
        if (selected)
        {
            g.setColour (pal.accent.withAlpha (0.24f));
            g.fillRoundedRectangle (r.reduced (2, 1).toFloat(), 4.0f);
            g.setColour (pal.accent);
            g.fillRoundedRectangle (r.reduced (2, 5).withWidth (3).toFloat(), 1.5f);
        }
        drawStar (g, Rectangle<float> (13.0f, 13.0f).withCentre ({ (float) starW * 0.5f + 2.0f, (float) h * 0.5f }), catalog.starred (e), runningLight(), pal.label.withAlpha (0.3f));
        r.removeFromLeft (starW + 4);
        auto tag = r.removeFromRight (compact ? 58 : 70);
        auto cat = r.removeFromRight (compact ? 0 : categoryW);
        g.setColour (selected ? Colours::white : pal.line.withAlpha (0.92f));
        g.setFont (thin (14.0f));
        g.drawFittedText (e.name, r.withTrimmedRight (8), Justification::centredLeft, 1, 0.8f);
        g.setColour (pal.label.withMultipliedAlpha (0.6f));
        g.setFont (thin (12.0f));
        if (! compact) g.drawFittedText (e.isUser() ? String ("Your preset") : dotted (e.family(), e.kind()), cat, Justification::centredLeft, 1, 0.8f);
        if (e.isUser())
        {
            const auto pill = tag.reduced (8, 5).toFloat();
            g.setColour (runningLight().withAlpha (0.18f));
            g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
            g.setColour (runningLight());
            g.setFont (spaced (8.5f, 0.14f));
            g.drawText ("YOURS", pill, Justification::centred);
        }
    }
    void listBoxItemClicked (int row, const MouseEvent& e) override   { rowClicked (row, e.x < starW + 4); }
    void returnKeyPressed (int row) override               { rowClicked (row, false); }
    String getTooltipForRow (int row) override             { return isPositiveAndBelow (row, rows()) ? "Click to load \"" + entry (row).name + "\"; click the star to keep it in STARRED" : String(); }

    PresetCatalog& catalog;
    std::vector<int> shownRows;
    Rectangle<int> header;
    bool compact = false;
    int shownCurrent = -2;
};

// ---- the sound loaded now: its name, star and macro names; saving, renaming and deleting your presets ----------------------------------
class PresetDetails final : public BrowseCard
{
public:
    PresetDetails (StarProcessor& p, PresetCatalog& c) : BrowseCard ("THIS SOUND"), proc (p), catalog (c)
    {
        star.setTooltip ("Give this preset a star, or take it off");
        star.onClick = [this] { toggleStar(); };
        addAndMakeVisible (star);
        nameBox.setFont (thin (14.0f));
        nameBox.setIndents (8, 5);
        nameBox.setTextToShowWhenEmpty ("Name", Colours::white.withAlpha (0.35f));
        nameBox.setTooltip ("The name to save under, or the new name for RENAME");
        nameBox.onReturnKey = [this] { saveButton.onClick(); };
        addAndMakeVisible (nameBox);
        const auto setup = [this] (TextButton& b, const char* text, const char* tip, std::function<void()> f)
        {
            b.setButtonText (text);  b.setTooltip (tip);  b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setup (saveButton, "SAVE", "Save the sound as it is now as one of your presets, under the name above", [this] { saveNow(); });
        setup (renameButton, "RENAME", "Give the preset of yours that is loaded the name above", [this] { renameNow(); });
        setup (deleteButton, "DELETE", "Delete the preset of yours that is loaded (click twice)", [this] { deleteNow(); });
        refresh();
    }
    std::function<void()> onChanged;                       // your presets or the stars changed here

    // the name box follows the loaded sound, unless you are typing in it
    void refresh()
    {
        const int cur = catalog.current();
        loaded = cur >= 0 ? catalog.all()[(size_t) cur] : PresetEntry { proc.getCurrentPresetName(), {}, -2 };
        if (! nameBox.hasKeyboardFocus (true) && nameBox.getText() != loaded.name) nameBox.setText (loaded.name, dontSendNotification);
        const bool mine = cur >= 0 && loaded.isUser();
        renameButton.setEnabled (mine);
        deleteButton.setEnabled (mine);
        star.setEnabled (cur >= 0);
        star.setToggleState (cur >= 0 && catalog.starred (loaded), dontSendNotification);
        if (! mine) disarm();
        StringArray names;
        for (int i = 0; i < numMacro; ++i) names.add (proc.getMacroName (i));
        macroNames = names;
        wheelName = proc.getWheelName();
        repaint();
    }
    void tick()
    {
        if (deleteArmed && Time::getMillisecondCounter() - armedAt > 4000) disarm();
        const int cur = catalog.current();
        if (cur != lastCurrent || proc.getNamesRevision() != lastNames || proc.isModified() != lastModified)
        {
            if (cur != lastCurrent) said = {};             // what was said was about the sound before
            lastCurrent = cur;  lastNames = proc.getNamesRevision();  lastModified = proc.isModified();
            refresh();
        }
    }

    // what the buttons do (the check tool calls these too)
    Result saveAs (const String& name)
    {
        const auto res = catalog.save (name);
        tell (res, "Saved \"" + proc.getCurrentPresetName() + "\".");
        return res;
    }
    Result renameTo (const String& name)
    {
        const auto from = loaded.name;
        const auto res = loaded.isUser() ? catalog.rename (from, name) : Result::fail ("Only your own presets can be renamed.");
        tell (res, "Renamed \"" + from + "\" to \"" + File::createLegalFileName (name.trim()) + "\".");
        return res;
    }
    Result deleteLoaded()
    {
        const auto name = loaded.name;
        const auto res = loaded.isUser() ? catalog.remove (name) : Result::fail ("Only your own presets can be deleted.");
        tell (res, "Deleted \"" + name + "\". The sound stays as it is until you load another.");
        return res;
    }
    String message() const                                 { return said; }

    StarButton star;
    TextButton saveButton, renameButton, deleteButton;
    TextEditor nameBox;

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 0).withTrimmedTop (headH + 6);
        star.setBounds (r.getRight() - 34, r.getY() + 4, 34, 30);
        nameArea = r.removeFromTop (30).withTrimmedRight (40);
        categoryArea = r.removeFromTop (20);
        r.removeFromTop (14);
        macroArea = r.removeFromTop (20 + 8 * 22 + 26);
        r.removeFromTop (14);
        yoursHead = r.removeFromTop (18);
        r.removeFromTop (4);
        nameBox.setBounds (r.removeFromTop (28));
        r.removeFromTop (8);
        auto line = r.removeFromTop (24);
        const int w = (line.getWidth() - 12) / 3;
        saveButton.setBounds (line.removeFromLeft (w));  line.removeFromLeft (6);
        renameButton.setBounds (line.removeFromLeft (w));  line.removeFromLeft (6);
        deleteButton.setBounds (line);
        r.removeFromTop (8);
        messageArea = r.removeFromTop (40);
        hintArea = r.withTrimmedBottom (10);
    }
    void paint (Graphics& g) override
    {
        BrowseCard::paint (g);
        const auto& pal = palOf (*this);
        g.setColour (Colours::white);
        g.setFont (spaced (19.0f, 0.06f));
        g.drawFittedText (loaded.name + (proc.isModified() ? " *" : ""), nameArea, Justification::centredLeft, 1, 0.7f);
        const auto where = loaded.factory == -2 ? String ("Not in the list")
                         : loaded.isUser() ? String ("Your preset")
                         : dotted (dotted ("Factory", loaded.family()), loaded.kind());
        g.setColour (loaded.isUser() ? runningLight() : pal.label.withMultipliedAlpha (0.75f));
        g.setFont (thin (12.5f));
        g.drawFittedText (where, categoryArea, Justification::centredLeft, 1, 0.8f);

        // the macro names, two columns of eight, and the mod wheel's
        auto m = macroArea;
        divider (g, pal, m.getY() - 7);
        word (g, pal, "MACROS", m.removeFromTop (20));
        const int colW = m.getWidth() / 2;
        for (int i = 0; i < numMacro; ++i)
        {
            const auto cell = Rectangle<int> (m.getX() + (i / 8) * colW, m.getY() + (i % 8) * 22, colW - 6, 20);
            drawScreen (g, pal, cell.toFloat(), 4.0f);
            g.setColour (pal.accent.withAlpha (0.7f));
            g.setFont (thin (10.5f));
            g.drawText (String (i + 1), cell.withWidth (20), Justification::centred);
            const bool plain = macroNames[i] == StarProcessor::defaultMacroName (i);
            g.setColour (plain ? pal.line.withAlpha (0.35f) : pal.line);
            g.setFont (thin (12.5f));
            g.drawFittedText (macroNames[i], cell.withTrimmedLeft (22).withTrimmedRight (4), Justification::centredLeft, 1, 0.8f);
        }
        const auto wheel = Rectangle<int> (m.getX(), m.getY() + 8 * 22 + 4, m.getWidth() - 6, 20);
        word (g, pal, "MOD WHEEL", wheel.withWidth (80));
        g.setColour (pal.line);
        g.setFont (thin (12.5f));
        g.drawFittedText (wheelName, wheel.withTrimmedLeft (84), Justification::centredLeft, 1, 0.8f);

        divider (g, pal, yoursHead.getY() - 7);
        word (g, pal, "YOUR PRESETS", yoursHead);
        g.setColour (saidOk ? pal.line.withAlpha (0.85f) : Colour (0xffff7a6b));
        g.setFont (thin (12.5f));
        g.drawFittedText (said, messageArea, Justification::topLeft, 3, 0.85f);
        g.setColour (pal.label.withMultipliedAlpha (0.5f));
        g.setFont (thin (11.5f));
        g.drawFittedText ("Click a preset in the list to load it, and its star to keep it in STARRED. The stars are kept in "
                          + PresetCatalog::favouritesFileName() + ", in the folder where your presets go.",
                          hintArea, Justification::bottomLeft, 4, 0.9f);
    }

private:
    static void divider (Graphics& g, const Palette& pal, int y)
    {
        g.setColour (pal.accent.withAlpha (0.18f));
        g.fillRect (14.0f, (float) y, 308.0f, 1.0f);
    }
    void toggleStar()
    {
        const int cur = catalog.current();
        if (cur < 0) return;
        const auto& e = catalog.all()[(size_t) cur];
        if (! catalog.setStarred (e, ! catalog.starred (e))) tell (Result::fail ("Could not write " + catalog.favouritesFile().getFullPathName()), {});
        star.setToggleState (catalog.starred (e), dontSendNotification);
        repaint();
        if (onChanged) onChanged();
    }
    void saveNow()                                         { saveAs (nameBox.getText());  if (onChanged) onChanged(); }
    void renameNow()                                       { renameTo (nameBox.getText());  if (onChanged) onChanged(); }
    // a delete asks first: the button says SURE? for four seconds, and a second click deletes
    void deleteNow()
    {
        if (! deleteArmed)
        {
            deleteArmed = true;  armedAt = Time::getMillisecondCounter();
            deleteButton.setButtonText ("SURE?");
            deleteButton.setToggleState (true, dontSendNotification);
            return;
        }
        disarm();
        deleteLoaded();
        if (onChanged) onChanged();
    }
    void disarm()
    {
        deleteArmed = false;
        deleteButton.setButtonText ("DELETE");
        deleteButton.setToggleState (false, dontSendNotification);
    }
    void tell (const Result& r, const String& good)
    {
        saidOk = r.wasOk();
        said = saidOk ? good : r.getErrorMessage();
        refresh();
        lastCurrent = catalog.current();  lastNames = proc.getNamesRevision();  lastModified = proc.isModified();
    }

    StarProcessor& proc;
    PresetCatalog& catalog;
    PresetEntry loaded;
    StringArray macroNames;
    String wheelName, said;
    bool saidOk = true, deleteArmed = false, lastModified = false;
    uint32 armedAt = 0;
    int lastCurrent = -3, lastNames = -1;
    Rectangle<int> nameArea, categoryArea, macroArea, yoursHead, messageArea, hintArea;
};

// ---- the whole browse view ---------------------------------------------------------------------------------------------------------------
class PresetBrowser final : public Component
{
public:
    explicit PresetBrowser (StarProcessor& p) : proc (p), catalog (p), categories (catalog), list (catalog), details (p, catalog)
    {
        setInterceptsMouseClicks (false, true);
        categories.onPick = [this] (const String& key) { catalog.category = key;  categories.repaint();  list.refresh(); };
        list.onLoaded = [this] { details.refresh(); };
        list.onStarsChanged = [this] { details.refresh(); };
        details.onChanged = [this] { refreshAll(); };
        for (Component* c : { (Component*) &categories, (Component*) &list, (Component*) &details }) addAndMakeVisible (c);
    }

    // reads your presets and the stars again and shows them (when the view opens, and after a change here)
    void refreshAll()
    {
        if (catalog.outOfDate()) catalog.rebuild();
        categories.refresh();
        list.refresh();
        list.markCurrent (true);
        details.refresh();
    }
    // once a frame while the view is showing: the loaded preset's mark; once a second a look for presets saved elsewhere
    void tick()
    {
        if (++frames % 30 == 0 && catalog.outOfDate()) { catalog.rebuild();  categories.refresh();  list.refresh(); }
        list.tick();
        details.tick();
    }
    void resized() override
    {
        // at 1264 x 676: categories 220 wide, the list 700, the details 336, gaps of 4
        auto r = getLocalBounds();
        categories.setBounds (r.removeFromLeft (220));
        r.removeFromLeft (4);
        details.setBounds (r.removeFromRight (336));
        r.removeFromRight (4);
        list.setBounds (r);
    }

    StarProcessor& proc;
    PresetCatalog catalog;
    CategoryList categories;
    PresetList list;
    PresetDetails details;
private:
    int frames = 0;
};

} // namespace skweepy::star::gui
