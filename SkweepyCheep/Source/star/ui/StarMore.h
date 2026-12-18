// Magpipes: the MORE panel. A parameter that no page has a control for gets one here, made from a table: a knob for a value, a
// menu for a list of choices, a switch for on/off. So a new parameter can be played, mapped and checked on the day it is added,
// before its own place on the screen is built. Fifty controls fit on a sheet; more parameters make more sheets.
// When every parameter has its place there is no sheet and no MORE button: nothing of this is on the screen.
#pragma once

#include <set>

#include "StarUiBase.h"

namespace skweepy::star::gui
{

enum class MoreKind { knob, menu, toggle };

// one row of the table: a parameter, the name under its control, and the kind of control it gets
struct MoreRow
{
    String id, label;
    MoreKind kind = MoreKind::knob;
};

// The parameters that no page claims, in the plug-in's own order. `claimed` is every id the pages say they hold.
inline StringArray unclaimedParameters (const AudioProcessor& proc, const StringArray& claimed)
{
    std::set<String> held;
    for (const auto& id : claimed) held.insert (id);
    StringArray open;
    for (auto* p : proc.getParameters())
        if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (p); w != nullptr && held.count (w->paramID) == 0)
            open.add (w->paramID);
    return open;
}

// The table: one row for each of those parameters. A list of choices gets a menu, an on/off gets a switch, and everything else
// (a value, a whole number) gets a knob. An id that is not a parameter gets no row.
inline std::vector<MoreRow> moreRows (APVTS& state, const StringArray& ids)
{
    std::vector<MoreRow> rows;
    for (const auto& id : ids)
        if (auto* p = state.getParameter (id))
        {
            MoreRow r;
            r.id = id;
            r.label = p->getName (40).toLowerCase();
            r.kind = dynamic_cast<AudioParameterChoice*> (p) != nullptr ? MoreKind::menu
                   : dynamic_cast<AudioParameterBool*> (p) != nullptr   ? MoreKind::toggle
                                                                        : MoreKind::knob;
            rows.push_back (r);
        }
    return rows;
}

// one sheet of the table: its controls in rows of ten
class MorePanel final : public Sheet
{
public:
    static constexpr int across = 10, down = 5, perSheet = across * down;
    static constexpr int cellW = 120, cellH = 100, turnH = 30;

    static int sheetsFor (int rows)                        { return (rows + perSheet - 1) / perSheet; }

    // sheet `index` of `count`: it takes its fifty rows (or what is left) out of the whole table
    MorePanel (APVTS& s, const std::vector<MoreRow>& table, int index, int count) : Sheet (s), sheet (index), sheets (count)
    {
        const int first = index * perSheet, end = jmin ((int) table.size(), first + perSheet);
        for (int i = first; i < end; ++i)
        {
            const auto& r = table[(size_t) i];
            const String tip = r.label + " (" + r.id + "): it has no place of its own on the screen yet";
            Component* c = nullptr;
            if (r.kind == MoreKind::menu)        { auto& m = choice (*this, r.id, r.label);  m.box.setTooltip (tip);  c = &m; }
            else if (r.kind == MoreKind::toggle) { auto& b = button (*this, r.id, r.label.toUpperCase());  b.setTooltip (tip);  c = &b; }
            else                                 { auto& k = knob (*this, r.id, r.label, tip);  c = &k; }
            cells.push_back ({ c, r.kind });
        }
        if (sheets > 1)                                    // a way to the other sheets
        {
            const auto turn = [this] (const char* text, const char* tip, int step)
            {
                auto* b = own (new TextButton (text));
                b->setTooltip (tip);
                b->setEnabled (sheet + step >= 0 && sheet + step < sheets);
                b->onClick = [this, step] { if (onTurn) onTurn (sheet + step); };
                addAndMakeVisible (b);
                return b;
            };
            prev = turn ("<", "The sheet before this one", -1);
            next = turn (">", "The next sheet", 1);
            where = own (new Title ("SHEET " + String (sheet + 1) + " OF " + String (sheets), 11.0f, Justification::centred));
            addAndMakeVisible (where);
        }
    }

    String name() const                                    { return sheets > 1 ? "MORE  " + String (sheet + 1) + " / " + String (sheets) : String ("MORE"); }
    int numCells() const                                   { return (int) cells.size(); }
    MoreKind kindOf (int i) const                          { return cells[(size_t) i].kind; }
    Component* control (int i) const                       { return cells[(size_t) i].control; }
    std::function<void (int)> onTurn;                      // asked to show another sheet

    // the room the sheet asks for (the card around it adds its own frame)
    Rectangle<int> wanted() const
    {
        const int n = numCells(), cols = jlimit (3, (int) across, n), rows = jmax (1, (n + across - 1) / across);
        return { cols * cellW, rows * cellH + (sheets > 1 ? turnH : 0) };
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (sheets > 1)
        {
            auto top = r.removeFromTop (turnH).withTrimmedBottom (6);
            prev->setBounds (top.removeFromLeft (44));
            next->setBounds (top.removeFromRight (44));
            where->setBounds (top);
        }
        for (int i = 0; i < numCells(); ++i)
        {
            auto cell = Rectangle<int> (r.getX() + (i % across) * cellW, r.getY() + (i / across) * cellH, cellW, cellH).reduced (4, 4);
            const auto kind = kindOf (i);
            if (kind == MoreKind::menu)        cell = cell.withSizeKeepingCentre (cell.getWidth(), 54);
            else if (kind == MoreKind::toggle) cell = cell.withSizeKeepingCentre (cell.getWidth(), 30);
            control (i)->setBounds (cell);
        }
    }

private:
    struct Cell { Component* control = nullptr;  MoreKind kind = MoreKind::knob; };
    std::vector<Cell> cells;
    int sheet, sheets;
    TextButton *prev = nullptr, *next = nullptr;
    Title* where = nullptr;
};

} // namespace skweepy::star::gui
