# The error log

Every Skweepy plug-in keeps an error log: a plain text file that records what happened, for finding out what went wrong.
All nine have one: Skweepy Cheep, Kiwibird, Bittern, Mockingbird, Woodpecker, Magpipes, Songbird, Lyrebird and Nightjar.

## Opening it

Click the **LUFS** pill in the plug-in's top bar. The bottom row of the loudness panel is **ERROR LOG**:

- It says how many errors and warnings there have been this session ("no problems this session" when there are none). Errors show in red.
- **OPEN** opens the log in your text editor.
- **FOLDER** shows the file in Finder or Explorer, so you can attach it to a message.

## Where it is

| System | Folder |
|---|---|
| macOS | `~/Library/Logs/Skweepy/` (also listed in the Console app under Log Reports) |
| Windows | `%APPDATA%\Skweepy\Logs\` |
| Linux | `~/.config/Skweepy/Logs/` |

Each plug-in has its own file: `Bittern.log`, `Mockingbird.log` and so on. Every copy of a plug-in in a project writes to the same
file, and each line has a tag, `#1`, `#2` and so on, that says which copy wrote it. When a file reaches 512 kB it is renamed
`<name>.old.log` and a new one is started, so the logs never grow without end.

## What goes in it

Each line has the date and time, its level (`info`, `WARN` or `ERROR`) and the copy's number:

```
2026-12-17 02:14:20.101 info  #3  ---- Mockingbird 1.0.0 (VST3, built Dec 17 2026) opened in Ableton Live 12 on Mac OSX 15.2, Apple M1, 8 cores
2026-12-17 02:14:20.112 info  #3  prepared: 48000 Hz, blocks up to 512 samples, 2 channels
2026-12-17 02:15:02.480 ERROR #3  sound B: nothing in "click" could be cut into cycles; the sound before it stays
2026-12-17 02:20:41.003 info  #3  closed (1 errors, 0 warnings this session)
```

- **Opening and closing:** the plug-in's version and format (VST3, AU or standalone), the host, the operating system and the CPU.
- **Each time the host starts playback:** the sample rate, the largest block size and the number of channels.
- **Every error you are shown:** a file that would not load, a wavetable that could not be read, a preset or MIDI file that
  could not be saved.
- **Errors found with no window open**, such as a sound Mockingbird could not analyse in the background.
- **Projects and presets that could not be read:** when a saved project is damaged or belongs to another plug-in, the settings
  stay as they were and the log says why.
- **Audio problems:**
  - Output that is not a number (NaN or infinity) is silenced at once, to protect your ears and speakers, and logged as an error.
    It means a bug, so please send the log.
  - If the host sends a block bigger than it said it would, that is logged as a warning (usually a host setting).
- **Crashes of the standalone apps:** a crash report with a stack trace. Plug-ins leave crash reports to the host, because a
  plug-in must not take over the host's own crash handling.

## Sending it

When something goes wrong, click **FOLDER**, attach the `.log` file (and the `.old.log` one, if it is there) to your message,
and say roughly what time it happened. The log holds no audio and nothing personal: only what is listed above.
