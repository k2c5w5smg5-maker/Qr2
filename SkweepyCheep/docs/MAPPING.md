# MAP

Every plug-in in the set has a **MAP** button in its top bar. It connects a controller or a modulator to any knob, slider, menu or
button on the screen. The number on the button is how many connections are in use.

## A knob on your controller onto a control

1. Press **MAP**. The panel opens.
2. Click the control on the screen you want to move. Its name appears in the panel.
3. Move the knob, slider, pedal or aftertouch on your controller. That is the connection.

From then on the controller moves the control, and you see it move. Songbird takes no MIDI in, so it has no controller routes.

## A modulator onto a control

1. Press **MAP**.
2. Drag a modulator from the panel onto any control, or click the control first and then click the modulator.
3. Set how far it moves the control with the route's slider: from -100 % to +100 % of the control's whole travel. A new route starts
   at 25 %.

A modulator is added to where the knob stands. The knob itself stays put, so you can still set the centre by hand.

## The modulators

Every plug-in has **LFO A** and **LFO B** in the panel: rate 0.02 to 20 Hz, or locked to the tempo (4 bars down to 1/8 triplet);
shapes Sine, Triangle, Saw Up, Saw Down, Square and Random. Each plug-in also offers its own:

| Plug-in | Its own modulators |
|---|---|
| **Skweepy Cheep** | LFO, Vibrato, Amp Env and the envelopes of the three oscillators |
| **Bittern** | Wobble, LFO, Amp Envelope, Filter Envelope and the twelve drawn envelopes (Pitch Impact, Core Gain, Colour, Bottom...) |
| **Kiwibird** | Env 1 to 4, LFO 1 to 4 |
| **Mockingbird** | Over Time, Vibrato, Amp Curve, Pitch Curve |
| **Magpipes** | Amp Env, Mod 1 to 8, Performer 1 to 3, Tracker 1 to 4 |
| **Nightjar** | LFO 1, LFO 2, Mod Envelope, Pitch Envelope |
| **Woodpecker**, **Lyrebird** | Input Level (how loud the sound coming in is), and a wind controller's Breath, Lip, Bite and Bend (see [NURAD.md](NURAD.md)) |
| **Songbird** | LFO A and LFO B only |

## The routes

The list at the bottom of the panel shows every connection: where it comes from, what it moves, how far, and an **x** to remove it.
**CLEAR ALL** removes them all. There can be 32 at once.

Routes are saved with the project, not with presets. Changing preset keeps them, so a pedal you connected to a filter stays
connected as you step through sounds.

## Good to know

- While the panel is open, a click on a control picks it and does not change it. Close the panel to play.
- Modulation is worked out once per block of sound, not per sample. It is smooth for sweeps and wobbles; it is not for audio-rate
  effects.
- A menu or a switch can be a target. It steps from one setting to the next as the modulator moves.
- A controller you connect still does whatever the plug-in already did with it (the mod wheel still adds vibrato, for example).
- Drawn shapes (wave windows, envelope grids) are not targets; their knobs are.
- In a small window the panel covers a lot of the screen. Drag it by its top edge to move it out of the way.
