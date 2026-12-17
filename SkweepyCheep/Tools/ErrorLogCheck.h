// The error log, checked inside a real plug-in (every check tool runs this, through checkLoudness() or directly): it opens with
// the plug-in's name, records prepareToPlay, records a project state that cannot be read, silences and records NaN output, and
// warns about blocks bigger than promised. While the checks run the logs go to a temporary folder, not the player's own.
#pragma once

#include <cstdlib>
#include <iostream>
#include <string>
#include <juce_audio_processors/juce_audio_processors.h>

#include "LoudnessControl.h"

namespace logcheck
{
// before main(): point SKWEEPY_LOG_DIR at a temporary folder (unless the caller already set one)
inline const bool logsToTemp = []
{
   #if defined (_WIN32)
    const char* t = std::getenv ("TEMP");
    const std::string d = std::string (t != nullptr ? t : ".") + "\\skweepy-check-logs";
    if (std::getenv ("SKWEEPY_LOG_DIR") == nullptr) _putenv_s ("SKWEEPY_LOG_DIR", d.c_str());
   #else
    const char* t = std::getenv ("TMPDIR");
    const std::string d = std::string (t != nullptr ? t : "/tmp") + "/skweepy-check-logs";
    setenv ("SKWEEPY_LOG_DIR", d.c_str(), 0);
   #endif
    return true;
}();

template <typename Check>
void checkErrorLog (juce::AudioProcessor& p, skweepy::LoudnessControl& loudness, Check&& check, double sr = 48000.0, int block = 512)
{
    using namespace juce;
    std::cout << "---- error log" << std::endl;
    auto& log = loudness.log;
    const auto file = log.getFile();
    p.setPlayConfigDetails (p.getTotalNumInputChannels(), 2, sr, block);
    p.prepareToPlay (sr, block);
    const auto text = [&file] { return file.loadFileAsString(); };
    std::cout << "      " << file.getFullPathName() << std::endl;
    check (log.isOpen() && file.existsAsFile() && file.getParentDirectory() == skweepy::ErrorLog::folder() && text().contains (p.getName() + " ")
               && text().contains ("opened in") && text().contains ("prepared: " + String (sr, 0) + " Hz"),
           "the error log opens with the plug-in's name, version, host and OS, and records prepareToPlay");

    const int before = log.errorCount();
    const char junk[] = "not a project at all, just some bytes";
    p.setStateInformation (junk, (int) sizeof (junk));
    check (log.errorCount() == before + 1 && text().contains ("could not read the saved project state"), "a project state that cannot be read is written to the log as an error");

    AudioBuffer<float> b (2, block);
    for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < block; ++i) b.setSample (ch, i, 0.1f * std::sin (0.05f * (float) i));
    b.setSample (1, block / 2, std::numeric_limits<float>::quiet_NaN());
    loudness.process (b);
    log.flushAudio();
    check (b.getMagnitude (0, block) < 1.0e-9f && log.errorCount() == before + 2 && text().contains ("NaN or infinite"),
           "NaN in the output is silenced at once and written to the log");

    AudioBuffer<float> big (2, block * 4);  big.clear();
    loudness.process (big);
    log.flushAudio();
    check (log.warningCount() >= 1 && text().contains ("bigger than it promised"), "a block bigger than the host promised is written to the log as a warning");
    p.releaseResources();
}
} // namespace logcheck
