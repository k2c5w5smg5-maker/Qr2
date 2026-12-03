#include "ShapeTool.h"

using namespace juce;

namespace skweepy::ui
{

ShapeTool::ShapeTool (UiContext& c) : TextButton ("SHAPES"), context (c)
{
    setTooltip ("Your shape library: save this wave as a named shape, load one you saved, or delete one. "
                "Saved shapes are shared by every oscillator and every project.");
    makeUnfocusable (*this);
    setMouseCursor (MouseCursor::NormalCursor);
    onClick = [this] { showMenu(); };

    library.noun = "shape";
    library.names = [this] { return context.host.getShapeNames(); };
    library.save = [this] (const String& name)
    {
        return getShape != nullptr ? context.host.saveShape (name, getShape()) : Result::fail ("Nothing to save.");
    };
    library.load = [this] (const String& name)
    {
        EditorHost::WaveShape shape {};
        if (onLoad == nullptr || ! context.host.loadShape (name, shape))
            return false;
        onLoad (shape);
        return true;
    };
    library.remove = [this] (const String& name) { return context.host.deleteShape (name); };
    library.folder = [this] { return context.host.getShapeFolder(); };
}

void ShapeTool::useLibrary (Library l)
{
    library = std::move (l);
}

ShapeTool::~ShapeTool()
{
    if (dialog != nullptr)
        dialog->exitModalState (0);
}

void ShapeTool::showMenu()
{
    const auto names = library.names();
    PopupMenu menu, load, remove;

    const bool shapes = library.noun == "shape";
    const bool canLoad = ! shapes || onLoad != nullptr;
    if (! shapes || getShape != nullptr)
        menu.addItem (saveTitle + "...", [this] { askForName(); });

    for (const auto& name : names)
    {
        if (canLoad)
            load.addItem (name, [this, name]
            {
                if (! library.load (name))
                    tell ("Could not load", "The " + library.noun + " \"" + name + "\" could not be read.");
            });

        remove.addItem (name, [this, name] { confirmDelete (name); });
    }

    if (canLoad)
        menu.addSubMenu ("Load", load, ! names.isEmpty());

    menu.addSubMenu ("Delete", remove, ! names.isEmpty());

    if (names.isEmpty())
        menu.addItem ("(no saved " + library.noun + "s yet)", false, false, nullptr);

    menu.addSeparator();
    menu.addItem ("Show " + library.noun + "s folder", [this]
    {
        const auto folder = library.folder();
        folder.createDirectory();
        folder.revealToUser();
    });

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()));
}

Result ShapeTool::saveAs (const String& name)
{
    return library.save (name);
}

void ShapeTool::askForName()
{
    const auto existing = library.names();
    const auto base = "My " + library.noun.substring (0, 1).toUpperCase() + library.noun.substring (1);
    String suggestion = base;
    for (int n = 2; existing.contains (suggestion); ++n)
        suggestion = base + " " + String (n);

    dialog = std::make_unique<AlertWindow> (saveTitle, "Name your " + library.noun + ":", MessageBoxIconType::NoIcon, getTopLevelComponent());
    dialog->setLookAndFeel (&getLookAndFeel());
    dialog->addTextEditor ("name", suggestion);
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    auto safe = SafePointer<ShapeTool> (this);

    dialog->enterModalState (true, ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr)
            return;

        const auto name = File::createLegalFileName (safe->dialog->getTextEditorContents ("name").trim());
        safe->dialog->setVisible (false);

        if (result != 1 || name.isEmpty())
            return;

        auto save = [safe, name]
        {
            if (safe == nullptr)
                return;
            const auto saved = safe->saveAs (name);
            if (saved.failed())
                safe->tell ("Could not save", saved.getErrorMessage());
        };

        if (! safe->library.names().contains (name))
        {
            save();
            return;
        }

        safe->messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::QuestionIcon, "Replace " + safe->library.noun + "?",
                                                                                                 "You already have a " + safe->library.noun + " called \"" + name + "\". Replace it?",
                                                                                                 "Replace", "Cancel", safe->getTopLevelComponent())
                                                             .withParentComponent (safe->getTopLevelComponent()),
                                                         [save] (int answer) { if (answer == 1) save(); });
    }), false);
}

void ShapeTool::confirmDelete (const String& name)
{
    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon, "Delete " + library.noun + "?",
                                                                                       "Delete your " + library.noun + " \"" + name + "\"? This cannot be undone. "
                                                                                       "Sounds already using it keep it.",
                                                                                       "Delete", "Cancel", getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               [safe = SafePointer<ShapeTool> (this), name] (int answer)
                                               {
                                                   if (safe != nullptr && answer == 1 && ! safe->library.remove (name))
                                                       safe->tell ("Could not delete", "The file for \"" + name + "\" could not be removed.");
                                               });
}

void ShapeTool::tell (const String& title, const String& message)
{
    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, title, message, "OK", getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               nullptr);
}

} // namespace skweepy::ui
