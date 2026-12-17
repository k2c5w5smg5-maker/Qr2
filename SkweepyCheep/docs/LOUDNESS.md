# Loudness (LUFS) controls

Every Skweepy plug-in — Skweepy Cheep, Kiwibird, Bittern, Mockingbird, Woodpecker, Magpipes and Songbird — has the same
loudness controls at the very end of its sound. The pill in the top bar shows the short-term loudness in LUFS
(for example `LUFS -14.2`) with a small bar that moves with the sound. A dot on the pill means AUTO LEVEL or the
LIMITER is on. Click the pill to open the loudness panel; click it again, or the ×, to close it.

![The LUFS panel open in all seven plug-ins](screens/lufs-panels.png)

## What the panel shows

- **The big number:** short-term loudness (the last 3 seconds), the reading streaming services and mastering use.
- **Momentary:** the last 0.4 seconds.
- **Integrated:** the loudness of everything since you pressed play or RESET, gated the same way as EBU R128.
- **True peak max:** the highest peak reached, including peaks between samples (4× oversampled).
- **Gain:** how much AUTO LEVEL and OUTPUT TRIM are changing the level right now.
- **Limiting:** how much the limiter is turning the loudest moments down.
- **The bar:** −48 to 0 LUFS, with a notch at the AUTO LEVEL target.

The meter follows ITU-R BS.1770-4 / EBU R128 (K-weighting, 400 ms momentary, 3 s short-term, −70 LUFS and
−10 LU gates), at any sample rate.

## The controls

| Control | Range | Default | What it does |
|---|---|---|---|
| AUTO LEVEL | on / off | off | Slowly turns the plug-in up or down so its short-term loudness sits at the target. |
| Target | −36 to −6 LUFS | −14 | The loudness AUTO LEVEL aims for. −14 is the streaming level; around −8 to −10 is a loud club master. |
| Speed | Slow, Medium, Fast | Medium | How quickly AUTO LEVEL turns down (1, 3 or 8 dB a second). It turns up at no more than 3 dB a second, so quiet passages are not pumped. |
| MOST BOOST | 0 to 24 dB | 12 | The most AUTO LEVEL will ever turn up. Turning down is allowed up to 36 dB. |
| OUTPUT TRIM | −24 to +24 dB | 0 | A plain level change after AUTO LEVEL. |
| LIMITER | on / off | off | A true-peak look-ahead limiter that keeps the output under the ceiling. |
| Ceiling | −12 to 0 dBTP | −1 | The highest the output may reach, peaks between samples included. |
| RESET | — | — | Clears the integrated reading, the true peak max and the limiting max. |

AUTO LEVEL holds still while a sound is dying away and does not lift silence or reverb tails, so a held note or a
stop is not pulled back up. When everything is off, the sound passes through bit for bit unchanged.

## Notes

- **They belong to you, not the preset.** Loading a preset keeps your loudness settings. They are saved with your
  project, so the session comes back exactly as you left it.
- **Latency.** With the LIMITER off there is no delay. With it on, the plug-in reports about 1.6 ms (78 samples at
  48 kHz) to the host, which Ableton and other DAWs make up for automatically.
- **Automation.** All seven controls can be automated and mapped like any other parameter (`lufs_auto`,
  `lufs_target`, `lufs_speed`, `lufs_boost`, `lufs_trim`, `lufs_limit`, `lufs_ceiling`).
- **Woodpecker** measures and levels its processed output, after the stutters.
- **Songbird** levels its own guide sound; the MIDI it sends is not affected.

The bottom row of the loudness panel opens the plug-in's error log: see [the error log](ERROR-LOG.md).
