// Magpipes: the plug-in (VST3 / Standalone). Polyphonic MIDI in (MPE and a wind controller's breath too), stereo audio out.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/PolyMidi.h"
#include "StarAnimator.h"
#include "StarEngine.h"
#include "StarFromAudioTools.h"
#include "StarMatch.h"
#include "StarMutate.h"
#include "StarParameters.h"
#include "StarPresets.h"

namespace skweepy::star
{

class StarProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    StarProcessor();
    ~StarProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Magpipes"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 10.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::UndoManager undoManager;                     // the editor's UNDO and REDO (declared before the state, which uses it)
    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    juce::MidiKeyboardState keyboardState;

    struct Status
    {
        int voices = 0;
        float level = 0.0f, breath = 0.0f;
        bool wind = false;
        std::array<int, numPerf> step {}, pattern {};
        std::array<float, numMod> mod {};
        std::array<float, numMacro> macro {};              // each macro's own value (the knob)
        // What the player's hands are doing, as the engine hears it. Read-only.
        float bend = 0.0f;                                 // the pitch wheel, -1..+1
        float wheel = 0.0f, aftertouch = 0.0f;             // the mod wheel and the pressure, 0..1
        float velocity = 0.0f;                             // the newest sounding note's velocity, 0..1 (0: nothing sounds)
        int key = -1;                                      // the newest sounding note, as a MIDI note (-1: nothing sounds)
        // The newest sounding voice's matrix sums, one per destination (index: Dest in StarTypes.h), in the units the
        // engine adds them in: destScale() says which. All zero when nothing sounds.
        std::array<float, numDests> dest {};
        std::array<float, numMacro> macroHeard {};         // each macro as the last block used it: its own value with the MAP added
                                                           // (and, for a macro linked to the pad, the pad's blend in place of the knob)
        // The pad as the last block used it: where it stood (the animator's point while it runs, else xy_x and xy_y).
        float padX = 0.0f, padY = 0.0f;
        bool animating = false;                            // the animator was on
    };
    Status getStatus() const;
    float getDestNow (int dest) const;                 // one entry of Status::dest, without reading the rest
    float getMacroHeard (int macro) const;             // one entry of Status::macroHeard

    // ---- the pad and the animator (StarAnimator.h) ----
    // Four corners, each a snapshot of the sixteen macros, and a link per macro. A linked macro is heard at the blend of its
    // corner values for the pad's position (plus whatever the MAP adds to it); an unlinked macro is heard at its knob. The macro
    // parameters are never written. Corners and links belong to the sound: saved with user presets and the project. A factory
    // preset brings its own (the pads and leads link two macros; the rest bring none) and Init clears them. They are not in the undo history (like the performers' patterns). Message thread; the audio
    // thread only reads them.
    // Corner c is 0..3 (corner 1 is at (0, 0), 2 at (1, 0), 3 at (0, 1), 4 at (1, 1)); macro m is 0..15.
    float getPadCorner (int corner, int macro) const;
    void setPadCorner (int corner, int macro, float value);
    void storePadCorner (int corner);                  // the "store" button: the sixteen macro knobs as they stand go into that corner
    void randomPadCorner (int corner, juce::Random&);  // the die: random values for the LINKED macros in that corner (the rest stay)
    bool isPadLinked (int macro) const;
    void setPadLinked (int macro, bool linked);
    juce::uint32 getPadLinks() const                          { return padLinks.load(); }   // bit m: macro m is linked
    void clearPad();                                   // no links, every corner at 0 (what Init and most factory presets get)
    int getPadRevision() const                                { return padRevision.load(); }   // goes up whenever a corner or a link changes
    anim::Point getPadPosition() const                 // Status::padX / padY without the rest
        { return { statusPadX.load (std::memory_order_relaxed), statusPadY.load (std::memory_order_relaxed) }; }
    static bool isAnimatorId (const juce::String& id)        { return id.startsWith ("anim_"); }   // what the Lock keeps

    // ---- Vary: variations of the sound and the six character moves (StarMutate.h) ----
    // Message thread. Loading a preset, Init or a project drops the four variations and puts the character amounts back to 0.
    // The pad's corners and links, the performers' patterns, the MAP routes and the names are never touched.
    mutate::Sound getSound() const;                    // every parameter as it stands
    // writes the parameters that differ from `sound`. With a name, the whole change is one step of UNDO under that name.
    // alsoInStep (owned): done in the same step of UNDO, and undone with it (the user wavetables and airs a change brings)
    void setSound (const mutate::Sound& sound, const juce::String& undoName = {}, juce::UndoableAction* alsoInStep = nullptr);
    // "New variations": the sound as it stands becomes the original, and four variations of it are made (StarMutate.h says how
    // amount 0..1, diversity 0..1 and the groups work). Nothing is heard until one is auditioned.
    void makeVariations (juce::uint32 seed, float amount, float diversity, int groups = mutate::allGroups);
    bool hasVariations() const;
    mutate::Values getVariation (int k) const;         // what variation k (0..3) changes: (id, value) where it differs from the original
    // a variant button: variation k (0..3) is heard, or the original with k = -1. Each audition is one step of UNDO.
    // Only what the variations move is written, so a knob the variations never touch keeps what you did to it.
    bool auditionVariation (int k);
    int getAuditioned() const;                         // which one the sound is now: 0..3, -1 the original, -2 neither (or none made)
    void keepVariation();                              // the sound as it stands is kept: the four are dropped, the next ones start from it
    // the six character knobs, -1..+1 (mutate::Character: Brightness, Thin, Haze, Wobble, Bloom, Complexity). Each knob moves the
    // sound from where it was when the knobs were last at rest: after any other change (a knob, UNDO) the next move starts
    // from the sound as it then is, with the knobs where they stand, so nothing jumps. Not an UNDO step by itself (the editor
    // makes one per drag, as for any knob).
    float getCharacter (int which) const;
    void setCharacter (int which, float amount);
    void resetCharacter();                             // all six back to 0, without changing the sound
    int getVaryRevision() const                               { return varyRevision.load(); }   // goes up when the variations or the knobs change

    // ---- From Audio: four sounds made from a recording (StarMatch.h) ----
    // Message thread. makeFromAudio() hands the job to a background worker and returns at once (a job already running is
    // cancelled and this one follows); nothing here waits for the worker, and the worker never touches the audio thread or the
    // parameters. Poll getFromAudioRevision(): it goes up when a job ends, made or not (getFromAudioResult().message says why).
    // start and end are seconds into the file; match::limitRange() keeps them inside it and at most match::maxSeconds apart.
    void makeFromAudio (const juce::File& file, double start, double end, const match::Settings& settings);
    void cancelFromAudio();
    bool isMakingFromAudio() const;
    float getFromAudioProgress() const;                // 0..1 while it works
    int getFromAudioRevision() const;
    match::Result getFromAudioResult() const;          // the last job's outcome: ok, message, note, nearest presets, four variants
    // a variant button: sound k (0..3) of the last result is heard. One step of UNDO ("Sound from audio k"). The master level,
    // the voices, the macros, the wind settings, the bend range, the loudness controls, the pad and the animator are never
    // written (match::keeps). The MAP routes, the performers' drawn patterns and the user's wavetables stay as they are.
    // The character knobs go back to 0. False when there is no such sound.
    // When a wavetable was made from the same file and is still in its oscillator's user slot, and "keep my wavetable" is on
    // (it is at first), the sound keeps it: match::applyLayer puts the table back on that oscillator, tuned to the sound's key,
    // with its Position sweep, its air and its vibrato where the sound leaves room (isWavetableKept says whether it applies).
    bool auditionFromAudio (int k);
    int getFromAudioAuditioned() const;                // which one the sound is now: 0..3, or -1
    // saved with the project (the <View> setting "keepWavetable", 0 when off; nothing when on), never with a preset. The made
    // wavetable's settings are saved with the project too, so a made sound keeps it after the project is opened again.
    void setKeepWavetable (bool keep);
    bool getKeepWavetable() const                             { return keepWavetable.load(); }
    bool isWavetableKept() const;                      // a made sound loaded now would keep the made wavetable
    int getKeptWavetableOsc() const;                   // the oscillator it is in (-1: none)
    mutate::Sound madeSoundFor (int k, match::Placed* placed = nullptr) const;   // sound k as auditionFromAudio would write it (the keeps() part from now)
    // the air noise k plays when its type is Recorded (MAKE WAVETABLE, Full, puts the recording's air there): nullptr when none.
    // It travels with the sound (projects and user presets) like the user wavetables, and UNDO brings back the one before.
    std::shared_ptr<const dsp::AirSample> getUserAir (int k) const   { return juce::isPositiveAndBelow (k, numNoise) ? userAirs[(size_t) k].air : nullptr; }
    // the noise that plays the air From Audio made (the recording's own air, or the noise kind Full chose), or -1: what the From
    // Audio tab's AIR and LOW AIR knobs turn
    int getMadeAirNoise() const;
    const match::Layer& getMadeLayer() const                  { return madeTable.layer; }   // what MAKE WAVETABLE made last (for the check tool)
    juce::Thread::ThreadID getFromAudioThreadId() const;   // the worker's thread (nullptr before the first job), for the check tool

    // ---- From Audio: a wavetable from the recording, and the preview (StarFromAudioTools.h) ----
    // Message thread. Each job runs on a background worker of its own and returns at once; nothing waits for it. A finished
    // job is taken in by collectFromAudioTools(), which the screen calls as it ticks and a timer of the processor's own calls
    // too (so a table still arrives with the editor closed). `part` is match::Part: the whole chosen part, its tone or its hits.
    // makeWavetableFromAudio: a wavetable from the chosen part goes into oscillator `osc` (0..numWt-1) as its user wavetable,
    // and that oscillator's Wavetable is set to the user slot. It is saved with the project and with user presets like any
    // user wavetable. Material without a steady pitch, or too short, gives a message and changes nothing.
    // `detail` is match::Detail. Clean: only the table and that oscillator's Wavetable change. Full (the default): a whole sound
    // is built around the table (StarFullTable.h): the oscillator, a noise for the air, envelopes and an LFO in the modulators
    // and matrix, the amp envelope and the unison; everything else is Init's, and match::keeps() is left alone. It is one step
    // of UNDO ("Make wavetable"), and the message says what it set up. The table itself is not in UNDO, like every user table.
    void makeWavetableFromAudio (const juce::File& file, double start, double end, int osc, int part = match::partWhole, int detail = match::detailFull);
    bool isMakingWavetable() const;
    int getWavetableFromAudioRevision() const                 { return tableRevision.load(); }   // goes up when a table job has been taken in
    juce::String getWavetableFromAudioMessage() const;        // what the last table job said (made, or why not)
    bool wasWavetableFromAudioMade() const                    { return tableMade.load(); }
    // previewFromAudio: the chosen part (or its tone or hits) is read in the background, resampled to the host's rate,
    // matched to the loudness target (lufs_target; match::levelPreview, peaks under -1 dBFS), and then plays once through the
    // plug-in's own output, added after the master and the loudness stage, so the auto level, trim and limiter act on the
    // synth alone. The LUFS meter reads the sum. When it starts while the synth is sounding (its short-term loudness over the
    // last 3 s above -50 LUFS, read from the loudness stage's input meter), it is matched to the synth's loudness instead of
    // the target, and keeps that level to its end. Where the synth and the preview together would pass the output ceiling (the
    // limiter's while it is on, else -1 dBFS) only the preview is turned down: at once, and back up over 150 ms. The synth's
    // signal is never touched. It stops at its end, at stopPreview(), when the host's transport starts or stops, and when a
    // preset, Init or a project is loaded. It is never saved.
    void previewFromAudio (const juce::File& file, double start, double end, int part = match::partWhole);
    void stopPreview();
    bool isPreviewPlaying() const;
    bool isPreviewPending() const;                            // still being read
    double getPreviewSeconds() const;                         // how far it has played, in seconds of the part
    juce::String getPreviewMessage() const;                   // why the last preview could not play (empty when it could)
    // hands a prepared buffer to the audio thread and plays it (message thread; previewFromAudio ends here)
    void playPreviewBuffer (std::unique_ptr<match::PreviewAudio> audio);
    // the preview's level knob: dB on top of the matched level (-24..+6, 0: matched). Message thread. Kept with the project
    // (the <View> setting "previewLevel", in tenths of a dB; at 0 nothing is saved), never with a preset. A peak never passes
    // -1 dBFS, so above 0 it only goes as far as the part's peaks allow. A change glides across one block.
    static constexpr float previewLevelMin = -24.0f, previewLevelMax = 6.0f;
    void setPreviewLevelDb (float db);
    float getPreviewLevelDb() const                           { return previewLevelDb.load(); }
    // what the matching did to the preview playing now (dB; 0 when none): the target against the part's own loudness
    float getPreviewMatchDb() const;
    // what the preview playing now is matched to (LUFS), and whether that is the synth's loudness (false: the target)
    float getPreviewMatchLufs() const                         { return previewMatchLufs.load (std::memory_order_relaxed); }
    bool isPreviewMatchedToSynth() const                      { return previewMatchedToSynth.load (std::memory_order_relaxed); }
    // the most the preview was turned down in the last block so the sum stays under the ceiling (dB, 0 or less)
    float getPreviewDuckDb() const                            { return previewDuckDb.load (std::memory_order_relaxed); }
    void collectFromAudioTools();

    // presets
    const std::vector<StarPreset>& getFactoryPresets() const  { return factory; }
    void loadFactoryPreset (int index);
    void initPatch();
    void loadAdjacentPreset (int delta);
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    juce::Result saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String getCurrentPresetName() const                 { const juce::ScopedLock sl (lock); return presetName; }
    bool isModified() const                                   { return modified.load(); }
    juce::File getUserPresetFolder() const;
    void setUserPresetFolder (const juce::File& f)           { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()           { return presetBroadcaster; }

    // ---- what the screen showed: the open view, the oscillators' view, the tab, the play view's macro page ----
    // Kept with the project (a <View> element in the plug-in's state) and nowhere else: never in a preset, never in UNDO, never
    // heard. Loading a preset or Init leaves it alone; loading a project brings the project's (none saved: none). The editor
    // writes a setting when the player changes it (a setting at its default is taken out, so an editor nobody touched saves
    // nothing) and reads them when it opens. Any thread (guarded by the lock). A setting that is not there reads as `fallback`.
    int getViewSetting (const juce::String& key, int fallback) const;
    void setViewSetting (const juce::String& key, int value);
    void removeViewSetting (const juce::String& key);
    juce::StringArray getViewSettingNames() const;         // the settings there are now (for the check tool)
    int getViewRevision() const                               { return viewRevision.load(); }   // goes up when a project brings its settings

    // The names the screen shows under the sixteen macros and the mod wheel. They belong to the sound: saved with user presets and
    // the project. A factory preset brings the names written in the bank; a preset saved without names (and any macro the bank
    // leaves unnamed) gets names from what its macros and wheel move.
    // Plain text, one line, at most maxNameLength characters; an empty name gives the default ("Macro 5", "Mod Wheel").
    // Message thread.
    static constexpr int maxNameLength = 16;
    juce::String getMacroName (int macro) const;
    void setMacroName (int macro, const juce::String& name);
    juce::String getWheelName() const;
    void setWheelName (const juce::String& name);
    int getNamesRevision() const                              { return namesRevision.load(); }   // goes up whenever a name changes
    static juce::String defaultMacroName (int macro)          { return "Macro " + juce::String (macro + 1); }
    static juce::String defaultWheelName()                    { return "Mod Wheel"; }

    // the performers' drawn patterns
    float getPerfValue (int perf, int pattern, int step) const;
    float getPerfSlope (int perf, int pattern, int step) const;
    void setPerfStep (int perf, int pattern, int step, float value, float slope);
    void resetPerformerPatterns();

    // the user's own wavetables, one per wavetable oscillator
    juce::Result loadUserWavetable (int osc, const juce::File& wavFile);
    void clearUserWavetable (int osc);
    juce::String getUserWavetableName (int osc) const;
    const Table* getDisplayTable (int osc) const;
    juce::ChangeBroadcaster& getWavetableBroadcaster()        { return wavetableBroadcaster; }

private:
    void parameterChanged (const juce::String&, float) override   { if (! loading.load()) modified.store (true); }
    // a factory preset also brings its names and its pad (`from`); Init and the others bring none (the names come from the sound)
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name, const StarPreset* from = nullptr);
    void handleMidi (const juce::MidiMessage&);
    void updateWind();                                  // is a wind controller's line playing, and its bite and lip
    void playWindLine();                                // the line's notes, to the engine
    // What a preset or a project carries besides its parameters: the user's wavetables and the performers' patterns (applied
    // while reading), and the sound's modulator routes and names (handed back, applied once the parameters are in place).
    struct SoundRoute { juce::String from, to;  float amount = 0.0f; };
    struct Names { std::array<juce::String, numMacro> macro;  juce::String wheel; };
    struct SoundExtras { std::vector<SoundRoute> routes;  Names names;  std::array<bool, numMacro> hasMacro {};  bool hasWheel = false; };
    void writeExtras (juce::XmlElement&) const;
    SoundExtras readExtras (juce::XmlElement&);
    // the map's routes from Magpipes' own modulators (not the controller routes, not LFO A and LFO B)
    void removeSoundRoutes();
    void addSoundRoutes (const std::vector<SoundRoute>&);
    // names: the ones a file carries, the rest from what the sound's macros and wheel move
    void applyNames (const SoundExtras*);
    Names namesFromSound() const;
    static juce::String cleanName (const juce::String&);

    std::unique_ptr<Engine> engine;                     // large: on the heap
    Binding binding;
    std::vector<StarPreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;
    Names soundNames;                                   // guarded by lock (the host may save from another thread)
    juce::NamedValueSet viewSettings;                   // what the screen showed (getViewSetting): guarded by lock
    std::atomic<int> viewRevision { 0 };
    std::atomic<int> namesRevision { 0 };

    std::array<std::atomic<float>, perfCells> perfValue, perfSlope;

    struct UserTable { std::shared_ptr<Table> table; juce::String name; juce::MemoryBlock data; int serial = 0; };   // serial: new for every table set
    int tableSerials = 0;
    std::array<UserTable, numWt> userTables;
    std::vector<std::pair<std::shared_ptr<Table>, juce::uint32>> retiredTables;   // with the block count when retired: freed by dropRetired()
    juce::ChangeBroadcaster wavetableBroadcaster;
    void setUserTableFrames (int osc, const juce::String& name, const juce::MemoryBlock& frames, int frameCount);
    void putUserTable (int osc, const UserTable& u);    // as it was, its serial too (UNDO)
    struct UserAir { std::shared_ptr<const dsp::AirSample> air; int serial = 0; };
    std::array<UserAir, numNoise> userAirs;
    std::vector<std::pair<std::shared_ptr<const dsp::AirSample>, juce::uint32>> retiredAirs;
    void setUserAir (int k, std::shared_ptr<const dsp::AirSample> air, int serial = 0);   // serial 0: a new one
    struct ExtrasSwap;
    std::atomic<int> madeAirNoise { -1 };                      // the noise the last Full or made sound put the air on                                  // an UNDO step for a user wavetable and an air

    skweepy::PolyMidi polyMidi;
    std::vector<float> monoScratch;
    std::atomic<float> statusLevel { 0.0f }, statusBreath { 0.0f };
    std::atomic<int> statusVoices { 0 };
    std::atomic<bool> statusWind { false };
    std::array<std::atomic<int>, numPerf> statusStep {}, statusPattern {};
    std::array<std::atomic<float>, numMod> statusMod {};
    std::atomic<float> statusBend { 0.0f }, statusWheel { 0.0f }, statusAftertouch { 0.0f }, statusVelocity { 0.0f };
    std::atomic<int> statusKey { -1 };
    std::array<std::atomic<float>, numDests> statusDest {};
    std::array<std::atomic<float>, numMacro> statusMacro {};
    void publishMacros (const Params&);                 // the macros as the engine has them, for the screen

    // the pad: corners and links written on the message thread, read on the audio thread (each value is its own atomic)
    std::array<std::atomic<float>, anim::numCorners * numMacro> padCorner {};
    std::atomic<juce::uint32> padLinks { 0 };
    std::atomic<int> padRevision { 0 };
    std::array<std::atomic<float>*, numMacro> macroKnob {};       // each macro's own value (the knob, without the MAP)
    anim::Animator animator;                            // audio thread only
    std::atomic<float> statusPadX { 0.0f }, statusPadY { 0.0f };
    std::atomic<bool> statusAnimating { false };
    // where the pad is for this block, and the blend into the linked macros. Audio thread (and prepareToPlay).
    void applyPad (Params&, int samples, double bpm, double ppq, int firstNote, int lastNote);
    void padChanged()                                   { padRevision.fetch_add (1);  if (! loading.load()) modified.store (true); }
    // Lock: while anim_lock is on, loading a preset leaves the animator's settings as they were
    class KeepAnimator
    {
    public:
        explicit KeepAnimator (StarProcessor&);
        ~KeepAnimator();
    private:
        std::vector<std::pair<juce::AudioProcessorParameter*, float>> saved;
    };

    // Vary: each parameter in paramDefs() order, and what the variations and the character knobs remember (message thread)
    std::vector<juce::RangedAudioParameter*> soundParam;
    std::vector<std::atomic<float>*> soundValue;
    std::atomic<bool> soundReplaced { false };          // a preset, Init or a project came in: the variations and the knobs start again
    std::atomic<int> varyRevision { 0 };
    struct Variations
    {
        bool made = false;
        mutate::Sound original;
        std::array<mutate::Sound, mutate::numVariations> variant;
        std::vector<int> moved;                         // the parameters any of the four changes
    } vary;
    struct CharacterState
    {
        std::array<float, mutate::numCharacters> amount {}, rest {};     // the knobs, and where they stood when `base` was taken
        bool valid = false;
        mutate::Sound base, written;                    // the sound they move from, and what they last wrote
    } character;
    void dropReplaced();                                // forget the variations and the knobs if a new sound came in
    bool soundIs (const mutate::Sound&, const std::vector<int>* only = nullptr) const;

    // From Audio: the worker (made at the first job; destroyed first, as it reads `factory`)
    std::unique_ptr<match::Worker> fromAudio;

    // From Audio's wavetable and preview: their workers (each thread starts at its first job), and what the screen reads back
    match::ToolWorker tableWorker, previewWorker;
    std::atomic<int> tableRevision { 0 };
    std::atomic<bool> tableMade { false };
    // the wavetable MAKE WAVETABLE made last, for the made sounds to keep (message thread)
    struct MadeTableInfo { match::Layer layer;  juce::File file;  int serial = -1; } madeTable;
    juce::File tableJobFile, soundsJobFile;             // the files of the last wavetable job and the last MAKE SOUNDS job
    std::atomic<bool> keepWavetable { true };
    juce::uint32 mapBusyMods() const;                   // bit m: Mod m+1 is the source of a route in the MAP
    juce::String tableMessage, previewMessage;          // guarded by lock
    struct ToolTimer final : juce::Timer
    {
        explicit ToolTimer (StarProcessor& p) : owner (p) {}
        void timerCallback() override             { owner.collectFromAudioTools(); }
        StarProcessor& owner;
    } toolTimer { *this };
    // the preview: the buffer the audio thread plays (handed over by pointer, kept alive here until the audio thread has
    // finished a block after it was replaced). The audio thread only reads it. Each flag names the buffer it is about, so a
    // late word about an old buffer never stops a new one.
    std::unique_ptr<match::PreviewAudio> previewHeld;   // message thread
    std::vector<std::pair<std::unique_ptr<match::PreviewAudio>, juce::uint32>> retiredPreviews;
    std::atomic<match::PreviewAudio*> previewLive { nullptr };     // what to play (null: nothing)
    std::atomic<match::PreviewAudio*> previewEnded { nullptr };    // set by the audio thread: this one has ended (or stopped)
    std::atomic<match::PreviewAudio*> previewStopFor { nullptr };  // a stop asked for this one
    std::atomic<double> previewPos { 0.0 };             // how far it has played, in the buffer's samples (for the screen)
    const match::PreviewAudio* audioPreview = nullptr;  // audio thread: the buffer it plays, and where
    double audioPreviewPos = 0.0;
    float audioPreviewGain = 1.0f;                      // audio thread: the gain the last block ended on (the level knob glides)
    float audioPreviewDuck = 1.0f;                      // audio thread: the preview's own turn-down under the ceiling (1: none)
    float audioPreviewRef = -14.0f;                     // audio thread: the synth's loudness the preview started at (when matched to it)
    bool audioPreviewRefSynth = false;
    std::atomic<float> previewLevelDb { 0.0f };         // the level knob
    std::atomic<float> previewMatchLufs { -14.0f }, previewDuckDb { 0.0f };
    std::atomic<bool> previewMatchedToSynth { false };
    int hostWasPlaying = -1;                            // audio thread: the transport as the last block saw it (-1: not yet)
    std::atomic<juce::uint32> audioBlocks { 0 };        // goes up at the end of every processBlock: what was retired before can go
    void mixPreview (juce::AudioBuffer<float>&, bool stopNow);    // audio thread
    void dropRetired();                                 // message thread: frees retired tables and previews the audio thread is done with

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StarProcessor)
};

} // namespace skweepy::star
