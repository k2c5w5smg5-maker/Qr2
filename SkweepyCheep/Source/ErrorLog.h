// The error log every Skweepy plug-in keeps, for finding out what went wrong. One text file per plug-in:
//
//   macOS     ~/Library/Logs/Skweepy/<Plug-in>.log
//   Windows   %APPDATA%\Skweepy\Logs\<Plug-in>.log
//   Linux     ~/.config/Skweepy/Logs/<Plug-in>.log          (SKWEEPY_LOG_DIR overrides the folder, for tests)
//
// What goes in: when an instance opens and closes (with the plug-in's version and format, the host, the OS and the CPU), each
// prepareToPlay (sample rate, block size, channels), every error the player is shown (a file that would not load, a preset
// that would not save), projects or presets that could not be read, and trouble in the audio itself: output that was not a
// number (NaN or infinity, which is silenced at once to protect ears and speakers) and blocks bigger than the host promised.
// The standalone apps also write a crash report (with a stack trace) here.
//
// Every instance writes to its plug-in's one file, each line tagged with the instance number. When the file passes 512 kB
// it is moved to <Plug-in>.old.log and a new one is started.
//
// Threads: write(), info(), warning() and error() lock and touch the disk, so they are for the message thread or a background
// thread, never the audio thread. The audio thread only calls checkAudio(), which counts problems in atomics; a timer (or
// flushAudio()) turns the counts into lines.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace skweepy
{

class ErrorLog final : private juce::Timer
{
public:
    enum class Level { info, warning, error };

    ErrorLog() = default;
    ~ErrorLog() override
    {
        stopTimer();
        if (! opened) return;
        flushAudio();
        info ("closed (" + juce::String (errors.load()) + " errors, " + juce::String (warnings.load()) + " warnings this session)");
    }

    static juce::File folder()
    {
        using juce::File;
        if (const auto e = juce::SystemStats::getEnvironmentVariable ("SKWEEPY_LOG_DIR", {}); e.isNotEmpty()) return File (e);
       #if JUCE_MAC
        return File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Logs/Skweepy");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Logs");
       #endif
    }

    // once, from the processor's constructor (LoudnessControl::attach does it)
    void open (const juce::String& pluginName, juce::AudioProcessor* p = nullptr)
    {
        using namespace juce;
        name = pluginName.isNotEmpty() ? pluginName : String ("Skweepy");
        file = folder().getChildFile (File::createLegalFileName (name) + ".log");
        instance = ++instanceCounter();
        opened = true;
        {
            const ScopedLock sl (fileLock());
            if (file.getSize() > 512 * 1024)
            {
                const auto old = file.getSiblingFile (file.getFileNameWithoutExtension() + ".old.log");
                old.deleteFile();
                file.moveFileTo (old);
            }
        }
        String format = "unknown format";
        if (p != nullptr) format = AudioProcessor::getWrapperTypeDescription (p->wrapperType);
        String version = "?";
       #ifdef JucePlugin_VersionString
        version = JucePlugin_VersionString;
       #endif
        info ("---- " + name + " " + version + " (" + format + ", built " + String (__DATE__) + ") opened in " + PluginHostType().getHostDescription()
              + " on " + SystemStats::getOperatingSystemName() + ", " + SystemStats::getCpuModel().trim() + ", " + String (SystemStats::getNumCpus()) + " cores");
        if (MessageManager::getInstanceWithoutCreating() != nullptr) startTimer (1000);
        if (p != nullptr && p->wrapperType == AudioProcessor::wrapperType_Standalone) installCrashHandler (file);
    }
    bool isOpen() const                        { return opened; }

    void info (const juce::String& m)          { write (Level::info, m); }
    void warning (const juce::String& m)       { write (Level::warning, m); }
    void error (const juce::String& m)         { write (Level::error, m); }

    void write (Level level, const juce::String& message)
    {
        using namespace juce;
        if (level == Level::error) errors.fetch_add (1);
        if (level == Level::warning) warnings.fetch_add (1);
        const String line = Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S") + "." + String (Time::getCurrentTime().getMilliseconds()).paddedLeft ('0', 3)
                          + (level == Level::error ? " ERROR " : level == Level::warning ? " WARN  " : " info  ") + "#" + String (instance) + "  "
                          + message.replace ("\n", " / ");
        {
            const ScopedLock sl (recentLock);
            recentLines.add (line);
            if (recentLines.size() > 200) recentLines.removeRange (0, recentLines.size() - 200);
        }
        if (! opened) return;
        const ScopedLock sl (fileLock());
        if (! file.getParentDirectory().createDirectory()) return;
        FileOutputStream out (file);                   // appends
        if (out.openedOk()) { out.writeText (line + "\n", false, false, nullptr);  out.flush(); }
    }

    // ---- the audio thread: no locks, no disk -------------------------------------------------------------------------------
    void setExpectedBlock (int maxBlock)       { expectedBlock.store (maxBlock); }
    void checkAudio (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        if (const int e = expectedBlock.load (std::memory_order_relaxed); e > 0 && n > e) oversize.fetch_add (1, std::memory_order_relaxed);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            bool bad = false;
            for (int i = 0; i < n && ! bad; ++i)                             // exponent bits all set: NaN or infinity (safe under fast-math)
            {
                uint32_t bits;  std::memcpy (&bits, d + i, sizeof bits);
                bad = (bits & 0x7f800000u) == 0x7f800000u;
            }
            if (bad)
            {
                buffer.clear();                                              // silence it: a NaN would otherwise spread and blast
                badBlocks.fetch_add (1, std::memory_order_relaxed);
                return;
            }
        }
    }

    // turns the audio thread's counts into lines (the timer does this every second; checks and the destructor call it too)
    void flushAudio()
    {
        if (const int b = badBlocks.exchange (0); b > 0)
            error ("the audio output had NaN or infinite samples in " + juce::String (b) + " block" + (b == 1 ? "" : "s") + "; those blocks were silenced");
        if (const int o = oversize.exchange (0); o > 0)
            warning ("the host sent " + juce::String (o) + " block" + (o == 1 ? "" : "s") + " bigger than it promised in prepareToPlay ("
                     + juce::String (expectedBlock.load()) + " samples)");
    }

    // an error the player is shown: it goes in the log too
    void showError (const juce::String& title, const juce::String& message)
    {
        error (title + ": " + message);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, message);
    }

    juce::File getFile() const                 { return file; }
    juce::StringArray recent() const           { const juce::ScopedLock sl (recentLock); return recentLines; }
    int errorCount() const                     { return errors.load(); }
    int warningCount() const                   { return warnings.load(); }

private:
    void timerCallback() override              { flushAudio(); }

    static juce::CriticalSection& fileLock()   { static juce::CriticalSection c; return c; }
    static int& instanceCounter()              { static int n = 0; return n; }

    // the standalone app only (a plug-in must leave the host's crash handling alone)
    static juce::File& crashFile()             { static juce::File f; return f; }
    static void installCrashHandler (const juce::File& f)
    {
        crashFile() = f;
        juce::SystemStats::setApplicationCrashHandler ([] (void*)
        {
            juce::FileOutputStream out (crashFile());
            if (out.openedOk())
                out.writeText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S") + " CRASH  the app crashed. Stack:\n"
                               + juce::SystemStats::getStackBacktrace() + "\n", false, false, nullptr);
        });
    }

    juce::String name;
    juce::File file;
    int instance = 0;
    bool opened = false;
    std::atomic<int> errors { 0 }, warnings { 0 }, badBlocks { 0 }, oversize { 0 }, expectedBlock { 0 };
    juce::CriticalSection recentLock;
    juce::StringArray recentLines;
};

} // namespace skweepy
