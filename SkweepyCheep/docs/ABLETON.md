# Skweepy Cheep in Ableton Live (Mac)

A step-by-step guide from download to playing and recording with the NuRAD. Written for Live 12,
with the Live 11 names given where they differ. Windows notes are at the end.

**You need:** Ableton Live 11.1 or newer, any edition (Lite, Intro, Standard or Suite can all load
VST3 plug-ins); a Mac with Apple silicon or Intel running macOS 11 or newer; the NuRAD and a
USB cable.

---

## 1. Download

1. Open the project on GitHub and click the **Actions** tab.
2. Click **Skweepy Cheep** in the list on the left, then the newest run with a green tick.
3. At the bottom of the run page, under **Artifacts**, click **SkweepyCheep-macOS.zip**. You have to
   be signed in to GitHub. Builds stay downloadable for 90 days; each new push makes a fresh one.
4. Double-click the zip in Downloads. You get a folder called **Skweepy Cheep** containing:
   - `Skweepy Cheep.vst3`: the plug-in. It runs natively on both Apple silicon and Intel.
   - `Skweepy Cheep.app`: the same synth as a standalone app, handy for a first test.
   - `Install Skweepy Cheep.command`: the installer.
   - `READ-ME-FIRST.txt`

## 2. Install

Double-click **Install Skweepy Cheep.command**. A Terminal window opens and asks for your Mac
login password (nothing appears while you type; press Return). It:

- copies the plug-in to **/Library/Audio/Plug-Ins/VST3**, the folder Live scans for VST3s;
- copies the app to **/Applications**;
- clears macOS's "downloaded from the internet" flag. Without that, Live silently skips the
  plug-in, because it is not notarised by Apple.

**If macOS refuses to open the installer** (a message that Apple could not verify it):
open **System Settings > Privacy & Security**, scroll to the Security section, click **Open
Anyway** next to the message about the installer, and double-click it again.

**Or install by hand.** Open **Terminal** (Applications > Utilities) and paste these two lines.
This assumes the unzipped folder is in Downloads.

```sh
sudo cp -R ~/Downloads/"Skweepy Cheep"/"Skweepy Cheep.vst3" /Library/Audio/Plug-Ins/VST3/
sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/"Skweepy Cheep.vst3"
```

**Optional first test, outside Live:** plug in the NuRAD and open **Skweepy Cheep** from
Applications. The standalone app opens every MIDI input on its own, so just blow and play. Its
**Options** button sets the audio output. If you get sound here, the synth and the NuRAD are fine,
and anything that goes wrong later is a Live setting. Quit the app before starting Live.

## 3. Let Live find the plug-in

Live 12: **Live menu > Settings > Plug-Ins**. Live 11: **Live menu > Preferences > Plug-Ins**.
Both open with **Cmd + ,**.

1. Under **Plug-In Sources**, turn **Use VST3 Plug-In System Folders** **On**. Leave
   "Use VST3 Plug-In Custom Folder" Off.
2. **Hold Option and click Rescan.** Option makes it a clean rescan, so Live forgets any earlier
   failed attempt.
3. The plug-in appears under **Plug-Ins** in Live's browser, from manufacturer **Skweepy**. In Live 12
   you can narrow the list with the Format filter (VST3). In Live 11 look in Plug-Ins > VST3 >
   Skweepy. Scanning runs in the background, so give it a few seconds.

## 4. Tell Live about the NuRAD

Plug the NuRAD in with USB first. It appears to the Mac as **NuRAD MIDI**; some firmware builds
call it **NuEVI MIDI**. No driver is needed.

Live 12: **Settings > Link, Tempo & MIDI**. Live 11: **Preferences > Link/Tempo/MIDI**.

In the **MIDI Ports** list, on the **In: NuRAD MIDI** row (the input):

| Switch | Set to | Why |
|---|---|---|
| **Track** | **On** | Lets notes, breath and the other controllers reach tracks. |
| Sync | Off | Clock only; the NuRAD doesn't send clock. |
| Remote | Off | With Remote on, any controller you MIDI-map in Live is taken away from the track, so the synth would stop hearing it. |
| **MPE** | **Off** | The NuRAD isn't an MPE controller. |

## 5. Make a Skweepy Cheep track

1. Drag **Skweepy Cheep** from the browser into the empty area of the Session or Arrangement view.
   This creates a MIDI track with the synth on it. Click the wrench/window icon in the device's
   title bar to open the trailer window.
2. Show the track's In/Out section: the small **I-O** button at the right edge of the Session view
   mixer, or In/Out in the **View** menu.
3. **MIDI From**: choose **NuRAD MIDI** (or **All Ins**). In the chooser under it, leave **All Channels**.
4. **Monitor**: **Auto** and **arm** the track (the round Arm button), or set **In** to hear the
   NuRAD whether or not the track is armed.
5. Blow. In the trailer's top-right corner the **MIDI** lamp flickers and the status reads
   **BREATH CC2**, and the breath meter follows your air.

There is nothing to map. Breath, the bend pads, the vibrato lever, bite-sensor glide and the lip
sensor all work with the NuRAD's factory settings. [NURAD.md](NURAD.md) explains what each one
does.

## 6. Audio settings for playing live

Live 12: **Settings > Audio**. Live 11: **Preferences > Audio**.

- **Driver Type**: CoreAudio.
- **Audio Input Device**: **No Device**, unless you are also recording audio. Ableton notes this
  lowers the overall latency.
- **Sample Rate**: 44100 or 48000.
- **Buffer Size**: start at **128** samples; try **64** on a fast Mac. Go back up to 256 only if you
  hear crackles. Low latency matters more for a wind controller than for keys.
- If other tracks add latency (some effects do), **Options > Reduced Latency When Monitoring** keeps
  the track you're playing undelayed. Skweepy Cheep itself adds no latency.

## 7. Recording

Arm the track and press Record (Arrangement) or a clip slot's record button (Session). Live
records the notes **and** the breath, bend, glide and lip data, so playback sounds exactly as you
played it.

To see or edit the breath afterwards, open the clip and go to **Envelopes**. In the first chooser
pick **MIDI Ctrl**, then **Breath** (controller 2). Pitch bend is listed there too.

The NuRAD sends breath up to every 6 ms. Use **Live 12.3 or newer**, or **11.3.30 or newer** on
Live 11: older versions could hang while recording very dense controller data. If you must use an
older Live, raising **BR INTERV** on the NuRAD (SETUP BR menu) to 10-15 ms thins the stream out.

## 8. Using the synth

- **Presets**: the arrows at the top step through them; click the name for the full menu (Init,
  Factory, your presets, Save, Save As, Delete, Show preset folder). Your presets are files in
  `~/Library/Audio/Presets/Skweepy/Skweepy Cheep/`. Each one contains everything, including drawn
  waves and macro mappings. **Bassist** is the classic three-oscillator ladder-filter bass.
  **Init** is a plain sine.
- **A / B**: compare two sounds. Press **B** to start editing a copy, then switch back and forth.
  **A > B** (or **B > A**) copies the one you're on to the other.
- **Two faces**: the celestial view opens by default. The **TRAILER** button at the top right shows the trailer
  view (every control in plain sight, handy for setting up and troubleshooting); it becomes **CELESTIAL** to go back.
  The **FM LFO** button beside it opens the sound-design page (below) on either face; press **CLOSE** to go back.
- **The tongue (oscillator 1) is the sampler**: drop a recording (WAV, AIFF, FLAC, OGG or MP3; up to the first
  minute) on the tongue or on its sample window, or use the window's load button. The whole recording is drawn
  with a **start** and an **end** marker: drag them to choose the part that plays, at any time, also while a note
  sounds; drag the lit part to slide both, hold Shift for fine moves, double-click for the whole recording.
  **Loop** repeats that part, otherwise it plays once. **Root** is the note at which the recording sounds at its
  original pitch. The recording is saved inside your Live set and in presets (large recordings make large projects).
  Turn on **Grains** on the sound-design page and the sampler plays a cloud of short grains instead: **Size**,
  **Density**, **Spray** (random start positions in the marked part), **Pitch** (random pitch spread) and **Scan**
  (how fast it travels through the part; 0 freezes it into a drone).
- **The angels (oscillators 2 and 3)**: each has an on/off light, wave buttons (Sine, Triangle, Saw, Square,
  Custom) and its own wave window. Draw on the window to reshape the wave; drop a recording on it and Skweepy Cheep
  finds one steady cycle of it and plays that as the wave. Each angel also has an **FM** switch: in FM mode it plays
  its pair of FM operators instead (A and B for the left angel, C and D for the right) and wears a ring of light.
  You can switch while you play.
- **The sound-design page** (**FM LFO** button):
  - **LFO**: on, retrigger, shape (Sine, Triangle, Saw Down, Saw Up, Square, Random), sync (Free, or 2 Bars to
    1/32 including triplets, locked to Live's tempo and bar), **Rate** (when Free), **Delay** (fades the LFO in after
    each note, like a player's vibrato), and how far it moves the **Cutoff** (wobble), **Pitch**, **Volume**,
    **Pulse W** and **FM**.
  - **Tone**: **Grit** (drive and wave-folding), **FM** and **Ratio** (a sine that bends every oscillator's phase),
    **Spread II / III** (a detuned twin of each angel, for width).
  - **FM operators** A-D: **Ratio** (times the note; 0 = fixed frequency), **Offset** (Hz), **Output** (how loud it
    is heard; leave modulators at 0), its own **Attack/Decay/Sustain/Release**, **Breath** (blowing harder raises
    it: on a modulator, a brighter tone) and **Key** (level change per octave). The **matrix** sets how strongly each
    operator (row) modulates each other one (column); the diagonal is **Feedback** (from a sine toward a sawtooth).
  - **Grains**: the sampler's granular mode (see above).
- **Filter types**: Ladder 24 dB, Low-pass 12 dB, Band-pass, High-pass, Notch and **Vowel**, a talking filter whose
  formants move u-o-a-e-i as the cutoff rises: sweep it with breath, the filter envelope or the LFO.
- **Macros**: press **Map** under a macro, click the knobs it should move (click again to unmap),
  then **Done**. Each macro lists its targets under its knob; click the list to set how far each
  knob moves or to unmap it. Mapped knobs also carry a coloured badge; clicking the badge unmaps it.
- **Keyboard**: click or touch the keys at the bottom, or type on the computer keyboard while the
  plug-in window has focus ("A" is middle C, "W/E" etc. the black keys). Live's own **Computer MIDI
  Keyboard** (press **M** in Live) does the same from Live's window and is what you'd use to record.
  Keys have no breath, so they play by velocity.
- **Automation**: everything on both faces and on the sound-design page can be automated. Because the plug-in has a lot of
  parameters, Live's own device panel starts empty: click the device's **Configure** button, then
  touch a knob in the trailer to add it.

## 9. MPE

Keep MPE **off** for the NuRAD: the port's MPE switch in step 4, and the device's MPE mode. Live
leaves MPE mode off for VST3 plug-ins unless you switch it on.

For an MPE controller (Roli, Linnstrument, Osmose and so on): turn on **MPE** for that controller's
port in Link, Tempo & MIDI. Then right-click the Skweepy Cheep device's title bar (or click its
"..." button) and choose **Enable MPE Mode**. The device header then shows "MPE", and the
**MPE** lamp in the trailer lights. Per-note bend uses the trailer's **MPE Bend** range (48
semitones, the MPE standard, which is also what Live's tuning systems assume). Per-note pressure
acts as breath, and slide brightens the filter. With MPE the synth plays one line: the newest note sounds.

**Chords and the mod wheel.** With **Poly** on (the sound page, the default), angel II and the tongue play every key
you hold, so a keyboard plays chords; angel III follows the newest note. A wind controller still plays one legato line,
and presets built on glides (808s, acid, leads) come with Poly off. The **MOD** wheel left of the on-screen keyboard
adds vibrato; on the sound page, its LFO, Cutoff and FM amounts let it bring in the wobble, open the filter or add FM.
A hardware mod wheel (CC1) does the same, and the on-screen wheel shows where it is.

**Response time.** The plug-in adds no latency. A key press is heard within 1.3 ms and breath within 2.5 ms
(measured to half level; the automated tests fail above 3 ms). What you feel beyond that is Live's audio buffer: in
Settings, Audio, set **Buffer Size** to 128 samples or less (128 samples at 48 kHz is 2.7 ms) and keep the track's monitoring
on In or Auto. Sounds that swell in on purpose (strings, pads, some winds) have longer attacks: shorten **Attack** in the amp
envelope to make them speak at once. Raise **Smooth** in Breath & MIDI if a breath controller sounds steppy.

## 10. Troubleshooting

| Symptom | Fix |
|---|---|
| Not in Live's browser | Check **Use VST3 Plug-In System Folders** is On, then **Option-click Rescan**. Check the file is in /Library/Audio/Plug-Ins/VST3. If it is but Live still skips it, run the `xattr` line from step 2 and rescan. |
| "Damaged" or "can't be opened" message | Run the `xattr` line from step 2. If it still says damaged, also run `sudo codesign --force --deep --sign - /Library/Audio/Plug-Ins/VST3/"Skweepy Cheep.vst3"` and rescan. |
| Live says the plug-in is the wrong architecture | Download a fresh build. CI builds are universal; one you built yourself must be built universal too. |
| MIDI lamp never lights | **Track** switch for the NuRAD input (step 4); **MIDI From** on the track (step 5); track armed or Monitor **In**. Watch Live's MIDI indicator at the top right: if it flickers but the lamp doesn't, the routing is wrong. |
| MIDI lamp lights but no sound | Status says **KEYS velocity** instead of **BREATH**: the breath isn't arriving. Check you didn't MIDI-map CC 2 in Live, and that Remote is Off. Also check an angel (oscillator 2 or 3) is lit, or the tongue has a recording, Master isn't at the bottom, and the track isn't muted. |
| Breath meter moves but notes don't start, or cut out | The NuRAD decides when a note starts, from its own breath threshold. Recalibrate the breath sensor on the NuRAD (see its manual). **Curve** in Breath & MIDI only changes how the sound responds once a note is playing. |
| Bends or vibrato far too wide | **Bend** in the Pitch section should be **2 st**. Also check MPE mode is off (step 9). |
| Notes glide when you don't bite | **Glide** menu should be **Controller**. Legato and Always glide on every slur. |
| Crackles | Raise the buffer size one step (step 6). |
| Typing letters doesn't play the trailer's keyboard | Click on the trailer's keyboard first, so the window has keyboard focus. |
| Two Skweepy Cheeps in the browser | An older AU copy is installed. Delete `Skweepy Cheep.component` from /Library/Audio/Plug-Ins/Components and ~/Library/Audio/Plug-Ins/Components, then rescan. |

## Windows

Download **SkweepyCheep-Windows.zip** from the same Actions run and unzip it. Copy the whole
**Skweepy Cheep.vst3** folder into `C:\Program Files\Common Files\VST3` (Windows asks for
administrator permission). In Live: **Options > Settings** (Live 11: **Options > Preferences**) >
**Plug-Ins**, turn **Use VST3 Plug-In System Folders** On, and Alt-click **Rescan**. The NuRAD,
track and MIDI steps are the same as above. Under **Audio**, use the **ASIO** driver for your
interface, or ASIO4ALL if it has none.

The Windows build isn't code-signed. Windows 11's **Smart App Control**, if it is turned on, can
block unsigned plug-ins, and there is no per-file exception. In that case Live won't list
Skweepy Cheep.

Presets on Windows live in `Documents\VST3 Presets\Skweepy\Skweepy Cheep\`.
