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
}

ShapeTool::~ShapeTool()
{
    if (dialog != nullptr)
        dialog->exitModalState (0);
}

void ShapeTool::showMenu()
{
    const auto names = context.host.getShapeNames();
    PopupMenu menu, load, remove;

    if (getShape != nullptr)
        menu.addItem (saveTitle + "...", [this] { askForName(); });

    for (const auto& name : names)
    {
        if (onLoad != nullptr)
            load.addItem (name, [this, name]
            {
                EditorHost::WaveShape shape {};
                if (context.host.loadShape (name, shape))
                    onLoad (shape);
                else
                    tell ("Could not load", "The shape \"" + name + "\" could not be read.");
            });

        remove.addItem (name, [this, name] { confirmDelete (name); });
    }

    if (onLoad != nullptr)
        menu.addSubMenu ("Load", load, ! names.isEmpty());

    menu.addSubMenu ("Delete", remove, ! names.isEmpty());

    if (names.isEmpty())
        menu.addItem ("(no saved shapes yet)", false, false, nullptr);

    menu.addSeparator();
    menu.addItem ("Show shapes folder", [this]
    {
        const auto folder = context.host.getShapeFolder();
        folder.createDirectory();
        folder.revealToUser();
    });

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()));
}

Result ShapeTool::saveAs (const String& name)
{
    if (getShape == nullptr)
        return Result::fail ("Nothing to save.");

    return context.host.saveShape (name, getShape());
}

void ShapeTool::askForName()
{
    const auto existing = context.host.getShapeNames();
    String suggestion = "My Shape";
    for (int n = 2; existing.contains (suggestion); ++n)
        suggestion = "My Shape " + String (n);

    dialog = std::make_unique<AlertWindow> (saveTitle, "Name your shape:", MessageBoxIconType::NoIcon, getTopLevelComponent());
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

        if (! safe->context.host.getShapeNames().contains (name))
        {
            save();
            return;
        }

        safe->messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::QuestionIcon, "Replace shape?",
                                                                                                 "You already have a shape called \"" + name + "\". Replace it?",
                                                                                                 "Replace", "Cancel", safe->getTopLevelComponent())
                                                             .withParentComponent (safe->getTopLevelComponent()),
                                                         [save] (int answer) { if (answer == 1) save(); });
    }), false);
}

void ShapeTool::confirmDelete (const String& name)
{
    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon, "Delete shape?",
                                                                                       "Delete your shape \"" + name + "\"? This cannot be undone. "
                                                                                       "Oscillators already playing it keep their wave.",
                                                                                       "Delete", "Cancel", getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               [safe = SafePointer<ShapeTool> (this), name] (int answer)
                                               {
                                                   if (safe != nullptr && answer == 1 && ! safe->context.host.deleteShape (name))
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
