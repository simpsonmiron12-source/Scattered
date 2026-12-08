# Scattered

Scattered is three effects in one plugin: **Nebula** turns sound into grains, **Corona** heats it in three parallel distortion stages, and **Pulsar** moves it in time. You choose the order, blend them with the Gravity Well, and modulate almost anything.

## Pages

| Page | What it is for |
|---|---|
| **Perform** | The Gravity Well, plus each section's two macros and dry/wet. Start here. |
| **Nebula** | The granular section: Stretch, then the Granulator, then the Grain delay and Output, then FX 1 and FX 2. Envelopes and macros are along the bottom. |
| **Corona** | Three distortion stages side by side, then Tone + output, FX A and FX B. Envelopes and macros are along the bottom. |
| **Pulsar** | Engine A and Engine B (four FX each), with four rhythms and the XY pad below. |
| **Mod** | Every modulation assignment in one list, with depth sliders. |

The bottom bar is always visible. It holds the chain order, the section on/off switches, the Gravity Well switch, Shatter, and the master Input, Output and Dry/Wet.

## Nebula

- **Stretch** slows the buffer playhead (Speed), and **Retrigger** snaps it back to "now" on each division.
- **Density** sets how often grains start. **Size** sets how long each grain lasts. **Count** sets how many grains start together, and **Offset** spreads their start points.
- **Ratio locks** tie Size and Offset to the Density, so the cloud stays in time.
- **Pitch** moves in steps of the chosen **Scale**. In a chord, one step is the next chord tone.
- The **Random** knobs vary density, size, pitch and pan for each grain.
- **Shape** sets the grain envelope, from square to bell.
- **Grain delay** feeds the cloud back into itself through its HP and LP filters. You hear it on the dry side, so lower **Grains** to hear the echoes.

## Corona

- Each stage has its own **Low** and **High** filter. Turn on **Split** to keep the stage inside that band, and turn on **Refilter** to remove the harmonics the stage adds outside it.
- Pick one of 19 distortion algorithms. **Drive** pushes the stage, **Shape** sharpens the curve and **Clip** removes the quiet part of the waveform.
- **Depth** and **Freq** add amplitude modulation, from tremolo up to ring-mod tones.
- **Feedback**, **Time** and **Follow** set up a feedback loop through the stage. With Follow on, louder input gives more feedback.
- **Auto** keeps the stage's level matched to its input. **Sides** and **Width** set the stereo spread.

## Pulsar

- Both engines receive the same input, and their outputs are summed. Engine B starts muted.
- Rhythms 1 and 2 move Engine A, and rhythms 3 and 4 move Engine B.
- Each rhythm is an **LFO**, a **Step** sequencer or a **Sidechain** follower.
- **Flux** lets one rhythm in a pair speed up or slow down its partner.

## Modulation

Every modulation source has a coloured **+ chip**:
- **Env 1** and **Env 2** sit next to each envelope.
- **Macro 1** and **Macro 2** sit under each XY pad.
- **Rhythm 1–4** and the **XY axes** are in the Pulsar engine headers.

**Assigning a source**
- Drag a chip onto a knob in the same section. A coloured dot appears beside the knob, and a ring around it shows the range.
- You can also right-click any knob and use the menu.

**Adjusting an assignment with its dot**
- Drag the dot up or down to set the depth.
- Shift-drag the dot to move its zero point.
- Double-click the dot to reset it.
- Right-click the dot to choose unipolar or bipolar, invert, reset the zero point, or remove it.

Macros work the same way. The depth on a macro dot is that control's range on the macro, so one XY move can sweep many controls by different amounts.

**Envelopes**
- Click to add a point and drag to move it.
- Double-click a point to remove it.
- Drag a line up or down to bend it.
- **Shapes** includes the built-in shapes and your own saved shapes, and **Save this shape...** adds yours. Saving a shape doesn't save the envelope's rate or humanize settings.

## Section pages

Each section page follows the same plan:

- **Main area:** the section's controls.
- **Bottom left:** two envelope panels. Each has a source chip, a power switch, Rate, Humanize, Sync, and the drawable envelope.
- **Bottom right:** an **XY / FX / OUTPUT** tab area.
- **Right sidebar:**
  - Macro 1 and Macro 2 with their chips. On Pulsar, the XY pad takes their place.
  - **Amount** and **Dry/Wet**.
  - The **global sources**.
  - A readout and the In/Out meters.

**Nebula**
- Stretch column: Stretch on/off, Speed, Sync and Retrigger.
- The grain grid. **Grain trigger** chooses when grains start:
  - Free: on the Density timer.
  - Transient: on hits in the input.
  - Steps: on Pulsar's step sequencer.
- Grain Delay column.

**Corona**
- A live spectrum with the three stage bands drawn over it. Drag a band's edges to set that stage's Low and High, or click a band to edit that stage.
- Stage tabs **01 / 02 / 03**, the distortion panel (with < > to step through the 19 types), and a **WIDTH / FX** panel for the selected stage.

**Pulsar**
- Each engine shows its two rhythms as orbs and a four-slot FX chain.
  - Click an orb to edit that rhythm in the centre panel.
  - Drag the number on an orb onto a knob to modulate it.
  - Click an FX slot to edit its controls in the bottom panel.
- Every rhythm, FX slot and envelope has its own power switch.

## Global sources and routing (Phase 2)

There are four global sources, and each can be dragged onto any knob in any section:
- **Follower:** the input level.
- **Transient:** fires on hits in the input. Set its sensitivity on the Perform page.
- **Scatter:** the master knob.
- **Grains:** how many grains are playing.

**Classic routing** is on the Perform page and is on by default.
- **On:** each source stays in its own section, and Pulsar rhythms stay in their own engine.
- **Off:** any source can move any knob. For example, Rhythm 1 can switch Corona stages, or Nebula's Env 1 can move Pulsar filters.

**Amount knobs and Scatter**
- Each section's **Amount** brings the whole section in and out.
- **Scatter** scales all three Amounts at once. It is also a modulation source, so one knob can bring the effect in and move any controls you've assigned to it.

## Dice

Each section has a **Dice** button. It rolls new settings near the current ones and keeps drive, feedback and gain inside safe ranges. It leaves levels, dry/wet, macros and envelope rates alone, so a roll never jumps in volume.
- In Pulsar, Dice also writes new step patterns.
- In Nebula and Corona, Dice also draws new envelope shapes.

## Presets

Scattered ships with **400 factory presets**: 14 hand-made, plus 386 built from category recipes. They're sorted into Ambient, Grains, Heat, Bass, Drums, Vocals, Rhythm, Glitch, Lo-fi, Hybrid and Templates, and every one is tagged.

Most presets come with Macro 1 and Macro 2 already mapped to the controls that matter for that sound, plus envelopes and step patterns where they fit. Every factory preset passes an automated check: no silence, no clipping, no unstable output.


Click the preset name to open the browser.
- Filter by category: Grains, Heat, Rhythm, Hybrid, Templates or User.
- Search by name or tag.
- Click the star column to mark a favourite.
- Click a preset to load it, or double-click to load it and close the browser.
- The **Template** presets turn on a single section, as a clean starting point.

The **Perform** page shows a readout of whatever control you're touching, plus a large Dry/Wet slider.

## Gravity Well

Turn on **Gravity Well** in the bottom bar, then drag the planet. Each section's dry/wet is scaled by how close the planet is to that section's star.

## DEV MODE (developer builds)

Open it from the builder (**Build + open DEV MODE**) or press Ctrl+Shift+D in a developer build.

- Click any control to select it, then drag to move it or drag its corner to resize it.
- Arrow keys nudge the selection by 1 px. Hold Shift to nudge by 10 px, or hold Alt to resize instead.
- Ctrl+Z undoes. You can also type exact X, Y, W and H values in the dev bar.
- **SAVE** writes `Source/gui/Layout.json`. The next normal build bakes that layout into the plugin.
