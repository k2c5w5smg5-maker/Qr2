#include "PresetManager.h"

using namespace juce;

namespace skweepy
{

namespace
{
    const Identifier sessionType ("SESSION"), kindId ("kind"), nameId ("name"), modifiedId ("modified"),
                     slotId ("slot"), otherType ("OTHER"), presetType ("SKWEEPYPRESET"), versionId ("version");
}

PresetManager::PresetManager (SoundIO soundIO, StringArray names)
    : io (std::move (soundIO)), factoryNames (std::move (names)), userFolder (defaultUserPresetFolder())
{
}

File PresetManager::defaultUserPresetFolder()
{
   #if JUCE_MAC
    return File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Skweepy/Skweepy Cheep");
   #elif JUCE_WINDOWS
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Skweepy Cheep");    // Steinberg's convention
   #else
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Skweepy Cheep/Presets");
   #endif
}

String PresetManager::legalName (const String& name)
{
    return File::createLegalFileName (name.trim()).trim();
}

File PresetManager::fileFor (const String& name) const
{
    // a preset the user renamed or was sent may have characters a new name would not get
    const auto exact = userFolder.getChildFile (name + fileExtension);
    if (name.isNotEmpty() && exact.existsAsFile() && exact.getParentDirectory() == userFolder)
        return exact;
    return userFolder.getChildFile (legalName (name) + fileExtension);
}

StringArray PresetManager::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : userFolder.findChildFiles (File::findFiles, false, String ("*") + fileExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::userPresetExists (const String& name) const
{
    return name.trim().isNotEmpty() && fileFor (name).existsAsFile();
}

void PresetManager::setIdentity (const Identity& id)
{
    const ScopedLock sl (lock);
    currentKind = id.kind;
    currentName = id.name;
    modified.store (id.modified, std::memory_order_relaxed);
}

void PresetManager::applySound (const ValueTree& sound, Kind kind, const String& name)
{
    const ScopedLock sl (lock);
    io.apply (sound);
    setIdentity ({ kind, name, false });     // applying edits every parameter, which is not a user edit
    if (io.changed) io.changed();
}

void PresetManager::initPatch()
{
    applySound (io.factory (-1), Kind::init, "Init");
}

void PresetManager::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, factoryNames.size()))
        applySound (io.factory (index), Kind::factory, factoryNames[index]);
}

bool PresetManager::loadUserPreset (const String& name)
{
    const auto xml = parseXML (fileFor (name));
    if (xml == nullptr)
        return false;

    const auto file = ValueTree::fromXml (*xml);
    if (! file.hasType (presetType) || file.getNumChildren() == 0)
        return false;

    applySound (file.getChild (0), Kind::user, fileFor (name).getFileNameWithoutExtension());
    return true;
}

// Order: Init, the factory presets, then the user's presets alphabetically.
void PresetManager::loadAdjacentPreset (int delta)
{
    const auto user = getUserPresetNames();
    const int total = 1 + factoryNames.size() + user.size();

    int current = 0;
    if (currentKind == Kind::factory)    current = 1 + jmax (0, factoryNames.indexOf (currentName));
    else if (currentKind == Kind::user)  current = 1 + factoryNames.size() + jmax (0, user.indexOf (currentName));

    // step past any user preset that fails to load (damaged file), so the arrows never get stuck
    for (int tries = 0; tries < total; ++tries)
    {
        current = ((current + (delta >= 0 ? 1 : -1)) % total + total) % total;
        if (current == 0)                           { initPatch(); return; }
        if (current <= factoryNames.size())         { loadFactoryPreset (current - 1); return; }
        if (loadUserPreset (user[current - 1 - factoryNames.size()]))
            return;
    }
}

Result PresetManager::saveUserPreset (const String& name)
{
    const auto legal = legalName (name);
    if (legal.isEmpty())
        return Result::fail ("Please give the preset a name.");

    if (! userFolder.isDirectory())
    {
        const auto made = userFolder.createDirectory();
        if (made.failed())
            return Result::fail ("Could not create the preset folder:\n" + userFolder.getFullPathName() + "\n" + made.getErrorMessage());
    }

    ValueTree file (presetType);
    file.setProperty (versionId, 1, nullptr);
    file.setProperty (nameId, legal, nullptr);
    file.appendChild (io.capture(), nullptr);

    const auto xml = file.createXml();
    if (xml == nullptr || ! xml->writeTo (fileFor (legal)))
        return Result::fail ("Could not write the preset file:\n" + fileFor (legal).getFullPathName());

    setIdentity ({ Kind::user, legal, false });
    if (io.changed) io.changed();
    return Result::ok();
}

bool PresetManager::deleteUserPreset (const String& name)
{
    const auto file = fileFor (name);
    if (! file.existsAsFile() || ! file.deleteFile())
        return false;

    if (currentKind == Kind::user && currentName == file.getFileNameWithoutExtension())
        modified.store (true, std::memory_order_relaxed);      // the sound stays, but it is no longer on disk

    if (io.changed) io.changed();
    return true;
}

void PresetManager::revealUserPresetFolder()
{
    userFolder.createDirectory();
    userFolder.revealToUser();
}

// ---- A/B ------------------------------------------------------------------------
void PresetManager::setActiveSlot (int slot)
{
    const ScopedLock sl (lock);
    slot = jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;

    const auto leavingSound = io.capture();
    const auto leavingIdentity = identity();
    activeSlot = slot;

    if (otherSlotSound.isValid())
    {
        io.apply (otherSlotSound);
        setIdentity (otherSlotIdentity);
    }
    // else: first visit to this slot - it starts as a copy of the sound we came from

    otherSlotSound = leavingSound;
    otherSlotIdentity = leavingIdentity;
    if (io.changed) io.changed();
}

void PresetManager::copyActiveSlotToOther()
{
    const ScopedLock sl (lock);
    otherSlotSound = io.capture();
    otherSlotIdentity = identity();
    if (io.changed) io.changed();
}

// ---- session ----------------------------------------------------------------------
ValueTree PresetManager::saveSession()
{
    const ScopedLock sl (lock);
    ValueTree session (sessionType);
    session.setProperty (kindId, (int) currentKind, nullptr);
    session.setProperty (nameId, currentName, nullptr);
    session.setProperty (modifiedId, isModified(), nullptr);
    session.setProperty (slotId, activeSlot, nullptr);

    if (otherSlotSound.isValid())
    {
        ValueTree other (otherType);
        other.setProperty (kindId, (int) otherSlotIdentity.kind, nullptr);
        other.setProperty (nameId, otherSlotIdentity.name, nullptr);
        other.setProperty (modifiedId, otherSlotIdentity.modified, nullptr);
        other.appendChild (otherSlotSound.createCopy(), nullptr);
        session.appendChild (other, nullptr);
    }
    return session;
}

void PresetManager::restoreSession (const ValueTree& session)
{
    const ScopedLock sl (lock);
    if (! session.hasType (sessionType))
        return;

    const auto toKind = [] (const var& v) { return (Kind) jlimit (0, 2, (int) v); };
    setIdentity ({ toKind (session[kindId]), session.getProperty (nameId, "Init").toString(), (bool) session[modifiedId] });
    activeSlot = jlimit (0, 1, (int) session[slotId]);

    otherSlotSound = {};
    otherSlotIdentity = {};
    const auto other = session.getChildWithName (otherType);
    if (other.isValid() && other.getNumChildren() > 0)
    {
        otherSlotSound = other.getChild (0).createCopy();
        otherSlotIdentity = { toKind (other[kindId]), other.getProperty (nameId, "Init").toString(), (bool) other[modifiedId] };
    }
    if (io.changed) io.changed();
}

} // namespace skweepy
