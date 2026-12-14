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
   title bar to open the plug-in window.
2. Show the track's In/Out section: the small **I-O** button at the right edge of the Session view
   mixer, or In/Out in the **View** menu.
3. **MIDI From**: choose **NuRAD MIDI** (or **All Ins**). In the chooser under it, leave **All Channels**.
4. **Monitor**: **Auto** and **arm** the track (the round Arm button), or set **In** to hear the
   NuRAD whether or not the track is armed.
5. Blow. In the window's top-right corner the **MIDI** lamp flickers and the status reads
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
- **The face**: every control is on the celestial view. The **SOUND** button at the top right opens the sound page
  (below); press **CLOSE** to go back.
- **The tongue (oscillator 1) is a wavetable synth**: pick one of 16 tables under its square window. The window shows
  every frame of the table with the playing one lit; drag or scroll it (or turn **Position**) to choose the frame,
  double-click to go back to the start. Set one of its envelopes to **Position** (below) to move through the table on
  every note (the dotted line shows where the envelope's top takes it). **Voices** (1 to 4) stacks detuned copies,
  spread by **Detune**. **Level**, **Pitch** and **Fine** are as on the angels.
- **The angels (oscillators 2 and 3)**: each has an on/off light, wave gems (Sine, Triangle, Saw, Square, Custom), its
  own square wave window and **Level**, **Pitch**, **Fine** and **Spread** (a detuned twin, for width). Draw on the
  window to reshape the wave, or drop a recording on it (or use its load button) to play one steady cycle of it.
- **Shapes**: the **SHAPES** button under each window keeps a library of your waves. **Save as...** names and saves
  the wave (under the tongue, the frame that is playing), **Load** puts a saved shape into that angel (as its Custom
  wave), **Delete** removes one, and **Show shapes folder** opens it. Shapes are `.skshape` files in a **Shapes**
  folder inside your presets folder, shared by every project.
- **Envelopes**: every oscillator has its own filter and four envelopes, and all four run on every note. The grid under
  each oscillator shows one of them: pick which in the drop-down (it names what each moves, e.g. "Env 2 Pitch").
  - **What it moves**: the menu beside it: the oscillator's filter **Cutoff** (up to 6 octaves) or **Resonance**, its
    **Pitch** (up to 2 octaves), its **Level**, its **Growl**, or on the tongue the wavetable **Position**; **Off**
    turns it off. **Amount** (right of the grid) sets how far, negative turns it upside down.
  - **Drawing**: click the grid to add a point, drag points to move them (they snap to the grid; hold Shift to place
    them freely), drag the little diamond in the middle of a line up or down to bend it, double-click a point to remove
    it (double-click a diamond to straighten the line). The mouse wheel zooms the time.
  - **Sustain and loop**: right-click a point and choose **Sustain here**: a held note waits at that point (the dashed
    line) and plays the rest when you let go. Right-click an earlier point and choose **Loop from here**: the part from
    there to the sustain point repeats while you hold the note (shaded).
  - **SYNC**: the times become notes at Live's tempo (1/16, 1/8, a bar) instead of seconds, so loops stay in time.
  - **Ready-made shapes**: right-click an empty part of the grid, **Start over with**: Pluck, Swell, ADSR, Ramp Up,
    Ramp Down, Stutter 1/16, Wobble 1/8, Gate 1/8 T, Drop.
  - **LIBRARY**: **Save as...** names and saves the envelope on the grid, **Load** puts a saved one there, **Delete**
    removes one. They are `.skenv` files in an **Envelopes** folder inside your presets folder, shared by every project.
  - The dot on the grid shows where the newest note is in the envelope. Presets and projects keep all twelve envelopes;
    presets from before the grids get their filter envelope as envelope 1 of every oscillator (and their Wave Sweep as
    the tongue's envelope 2, to Position).
- **The sound page** (**SOUND** button):
  - **LFO**: on, retrigger, shape (Sine, Triangle, Saw Down, Saw Up, Square, Random), sync (Free, or 2 Bars to
    1/32 including triplets, locked to Live's tempo and bar), **Rate** (when Free), **Delay** (fades the LFO in after
    each note, like a player's vibrato), and how far it moves the **Cutoff** (wobble), **Pitch**, **Volume**,
    **Pulse W** and **Growl**.
  - **Mod Wheel**: how far the wheel brings in the LFO, opens the filter and adds Growl.
  - **Tone**: **Grit** (drive and wave-folding), **Growl** and **Ratio** (a sine at that ratio of the note that bends
    every oscillator's phase: snarls, talk and bark).
  - **Breath & MIDI**: which controller is the breath, what sets the loudness, MPE, the breath **Curve** (with its
    response drawn beside it), **Smooth** and **MPE Bend**; then **Poly** and the output scope.
- **Filter types**: Ladder 24 dB, Low-pass 12 dB, Band-pass, High-pass, Notch and **Vowel**, a talking filter whose
  formants move u-o-a-e-i as the cutoff rises: sweep it with breath, a Cutoff envelope or the LFO. Cutoff, Reso, Drive,
  Key Trk and Breath are shared; each oscillator's envelopes move its own filter from there.
- **Macros**: press **MAP** under a macro, click the knobs it should move (they light in the macro's colour; click
  again to unmap), then **DONE**. The count under each macro opens its targets: set how far each knob moves or
  unmap it.
- **Keyboard**: click or touch the keys at the bottom, or type on the computer keyboard while the
  plug-in window has focus ("A" is middle C, "W/E" etc. the black keys). Live's own **Computer MIDI
  Keyboard** (press **M** in Live) does the same from Live's window and is what you'd use to record.
  Keys have no breath, so they play by velocity.
- **Automation**: everything on the face and on the sound page can be automated. Because the plug-in has a lot of
  parameters, Live's own device panel starts empty: click the device's **Configure** button, then
  touch a knob in the plug-in window to add it.

### Loudness

The LUFS pill at the top right of the window shows how loud the synth is and opens the loudness panel: a LUFS
meter, AUTO LEVEL to a target, output trim and a true-peak limiter. See [the loudness guide](LOUDNESS.md).

## 9. MPE

Keep MPE **off** for the NuRAD: the port's MPE switch in step 4, and the device's MPE mode. Live
leaves MPE mode off for VST3 plug-ins unless you switch it on.

For an MPE controller (Roli, Linnstrument, Osmose and so on): turn on **MPE** for that controller's
port in Link, Tempo & MIDI. Then right-click the Skweepy Cheep device's title bar (or click its
"..." button) and choose **Enable MPE Mode**. The device header then shows "MPE", and the
**MPE** lamp at the top right lights. Per-note bend uses the **MPE Bend** range on the sound page (48
semitones, the MPE standard, which is also what Live's tuning systems assume). Per-note pressure
acts as breath, and slide brightens the filter. With **Poly** on every note has its own bend and pressure; with Poly off the newest note sounds.

**Chords and the mod wheel.** With **Poly** on (the sound page, the default), angel II and the tongue play every key
you hold, so a keyboard plays chords; angel III follows the newest note. A wind controller still plays one legato line,
and presets built on glides (808s, acid, leads) come with Poly off. The **MOD** wheel left of the on-screen keyboard
adds vibrato; on the sound page, its LFO, Cutoff and Growl amounts let it bring in the wobble, open the filter or add Growl.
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
| MIDI lamp lights but no sound | Status says **KEYS velocity** instead of **BREATH**: the breath isn't arriving. Check you didn't MIDI-map CC 2 in Live, and that Remote is Off. Also check an angel (oscillator 2 or 3) is lit, or the tongue is lit, Master isn't at the bottom, and the track isn't muted. |
| Breath meter moves but notes don't start, or cut out | The NuRAD decides when a note starts, from its own breath threshold. Recalibrate the breath sensor on the NuRAD (see its manual). **Curve** in Breath & MIDI only changes how the sound responds once a note is playing. |
| Bends or vibrato far too wide | **Bend** in the Pitch section should be **2 st**. Also check MPE mode is off (step 9). |
| Notes glide when you don't bite | **Glide** menu should be **Controller**. Legato and Always glide on every slur. |
| Crackles | Raise the buffer size one step (step 6). |
| Typing letters doesn't play the keyboard | Click on the on-screen keyboard first, so the window has keyboard focus. |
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
