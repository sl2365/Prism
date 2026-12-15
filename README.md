# Prism

<div align="center">

[![Release](https://img.shields.io/github/v/release/sl2365/Prism?style=for-the-badge-square&logo=github&logoColor=white&color=753632)](https://github.com/sl2365/Prism/releases/latest/download/Prism.rar)
[![Release Date](https://img.shields.io/github/release-date/sl2365/Prism?style=for-the-badge-square&logo=github&logoColor=white&color=yellow)](https://github.com/sl2365/Prism/releases)
[![Latest Asset Downloads](https://img.shields.io/github/downloads/sl2365/Prism/latest/Prism.rar?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-latest&displayAssetName=false&color=blue)](https://github.com/sl2365/Prism/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/sl2365/Prism/total?style=for-the-badge-square&logo=github&logoColor=white&label=downloads-total&color=blue)](https://github.com/sl2365/Prism/releases)

</div>

![Prism](Resources/Prism1.jpg)

![Prism](Resources/Prism2.jpg)

# Introduction

**Prism** is a Windows x64 VST3 creative EQ by Dead Channel Audio. It combines precise equalisation with rhythmic modulation, frequency-band Kill switches and performance controls.

- **16 EQ points** with nine filter types, individual channel modes and band monitoring.
- **Seven Kill switches** with full-spectrum Kill presets and an independent Invert control.
- **Three sequencers** with 32 steps and 16 targets each, plus an independent rhythmic Gate.
- **Dynamic EQ, transient/sustain processing, spectrum analysis and automatic gain compensation.**
- **MIDI Learn, portable presets, user sequences and customisable themes.**

Credits: Many thanks to Artvera for the logo and background graphics.

## Requirements

- Windows x64
- A 64-bit VST3 host
- A writable VST3 folder for portable data, if supported

## Usage

### Contents

| Section | What you can do |
| --- | --- |
| [Quick start](#quick-start) | Start shaping your sound |
| [Signal flow](#signal-flow) | Understand the audio path |
| [EQ and graph](#eq-and-graph) | Create, edit and monitor filters |
| [Global EQ shaping](#global-eq-shaping) | Group movement, bipolar gain scaling and multi-band monitoring |
| [Kill switches and Invert](#kill-switches-and-invert) | Perform rhythmic frequency cuts |
| [Kill filter and presets](#kill-filter-and-presets) | Reject complete frequency ranges |
| [Dynamic and transient EQ](#dynamic-and-transient-eq) | Shape the response to the input signal |
| [Sequencers](#sequencers) | Animate parameters and create patterns |
| [Gate](#gate) | Create rhythmic audio gating |
| [MIDI Learn](#midi-learn) | Control Prism from hardware |
| [Presets and portable data](#presets-and-portable-data) | Save and organise your sounds |
| [Appearance and zoom](#appearance-and-zoom) | Personalise the interface |
| [Build](#build) · [Testing](#testing) | Compile and check the plugin |

### Quick start

1. Load Prism in a VST3 host and route audio through it. With no EQ points, the default settings pass audio unchanged.
2. Double-click empty space on the EQ graph to create a point. Drag it horizontally for frequency and vertically for gain.
3. Click the point to select a filter type, adjust its controls or use the headphones button to audition its band.
4. For performance EQ, load a preset from **Kill EQ** and try the numbered Kill switches.
5. Click **SEQ** to reveal the sequencers. Drag an eligible `::` parameter heading into TARGETS, choose a waveform and adjust its depth.

> **Tip:** Hover over a control to read its description or current value in the information strip. Use **OUT** to compensate for large EQ boosts and monitor your output level.

#### Common controls

| Control | Function |
| --- | --- |
| Power LED | Enable or bypass Prism's processing |
| MIX | -100% dry, 0% equal blend, 100% wet (default) |
| OUT | Output trim; defaults to 0 dB |
| Mix Lock | Preserve MIX when loading presets |
| AGC | Automatically compensate for EQ level changes |
| SEQ text | Show or hide the sequencer panel |
| SEQ LED | Master power for the three modulation sequencers, not Gate |
| Randomise | Randomise existing EQ point frequency, gain and Q, and OUT; leave MIX and sequencer unchanged |

#### Editing gestures

| Gesture | Result |
| --- | --- |
| Drag knob or scroll | Adjust its value |
| Shift + drag/scroll | Five-times finer adjustment, where supported |
| Middle-click knob | Restore factory Init value |
| Double-click knob | Restore saved preset value, or Init if unavailable |
| Scroll dropdown | Step through its available choices |

Hold Shift **before** starting a drag. Discrete controls keep their minimum legal increment. Rotary input is limited to the visible ring; point-control numeric readouts can be edited separately. THEME resets to 50% with either reset gesture.

### Signal flow

```mermaid
flowchart TD
    A[Audio input] --> B[Gate: INPUT]
    B --> C[Ordinary EQ points]
    C --> D[Automatic gain compensation]
    D --> E[Kill range filters and full-range mute]
    E --> F[Band monitoring crossfade]
    B -. Audition source .-> F
    F --> G[Gate: EFFECT]
    G --> H[MIX]
    A -->|Dry signal| H
    H --> I[OUT]
    I --> J[Gate: OUTPUT]
    J --> K[Plugin bypass]
    A -->|Bypass signal| K
    K --> L[Audio output]
```

*Only the selected Gate position is active. Monitoring replaces the normal EQ/Kill wet path when engaged. MIX, OUT, gating and bypass still apply.*

The sequencers modulate assigned parameters rather than processing audio directly. Dynamic and transient detectors analyse the input; Dynamic EQ can optionally use an external sidechain. The spectrum analyser shows the actual input and final output.

### EQ and graph

#### Working with points

Prism supports up to 16 independent, numbered and colour-coded points.

| Graph gesture | Result |
| --- | --- |
| Double-click empty space | Add a point |
| Left-click a point | Open its floating controls |
| Drag horizontally | Change frequency (20 Hz–20 kHz) |
| Drag vertically | Change gain (-36 to +36 dB, where applicable) |
| Scroll over a point | Adjust Q, or width for a Kill point |
| Shift + drag/scroll | Fine adjustment |
| Middle-click a point | Monitoring Mode off: toggle bypass. On: toggle solo. Neither opens the popup. |
| Double-click a point | Reset its gain to 0 dB |
| Ctrl-click | Add or remove a point from a multi-selection |
| Right-click | Point or graph options only; does not open the point editor |

Frequency is logarithmic. Gain-independent filters sit on the 0 dB line and retain their stored gain even though the gain knob is disabled. Q normally ranges from 0.1 to 20.

#### Floating point controls

| Control | Function |
| --- | --- |
| Filter type | Select one of nine filter shapes |
| FREQ | Centre, pivot or cutoff frequency |
| GAIN | Boost or cut, where supported |
| Q | Width, resonance or transition shape, depending on type |
| SLOPE | Continuous nominal 6–96 dB/oct order/edge sharpness for ordinary filters; Soft/Sharp/Max for Kill |
| Point LED | Enable or bypass the point |
| K | Assign the point to a Kill switch |
| Headphones | Temporarily monitor the selected band |
| ST / LT / RT / MD / SD | Choose Stereo, Left, Right, Mid or Side |
| X | Close the panel without changing the point |
| Red bin | Delete the point and its point-specific assignments |

Drag the **POINT** title to reposition the floating panel anywhere inside the EQ area. Its position is retained while working with that point; closing it or selecting another point restores automatic placement. The panel temporarily hides during graph dragging, but stays stationary during knob edits.

The `::` headings for FREQ, GAIN, Q, SLOPE and TILT (where applicable) can be dragged into sequencer TARGETS. The point controls also support host automation and MIDI Learn, including filter type, slope and channel selection.

#### Filter types

| Type | Purpose |
| --- | --- |
| Bell | Boost or cut around a centre frequency |
| Low Shelf | Boost or cut the lower frequencies |
| High Shelf | Boost or cut the upper frequencies |
| Low Cut | Remove frequencies below the cutoff (high-pass) |
| High Cut | Remove frequencies above the cutoff (low-pass) |
| Notch | Reject a narrow or wide area around FREQ |
| Band Pass | Pass a band around FREQ at unity peak |
| Tilt | Apply opposing boosts and cuts around a pivot |
| Kill | Deeply reject the range between LOW and HIGH |

**SLOPE:** All eight conventional shapes have a rotary from 6 to 96 dB/oct (0.1 dB/oct resolution). The 12 dB/oct default retains the original sound. SLOPE supports normal/fine mouse gestures, numeric entry, reset, MIDI Learn, automation and drag-to-sequencer assignment. DYN stays separate for gain-capable filters.

- **Low/High Cut:** Progressively steeper rejection. At full 12 dB/oct order increments the cut uses Butterworth-derived orders; intermediate settings move pole/zero pairs to approximate the requested slope. At 6 dB/oct the cut is first-order and has no resonance. Above 12 dB/oct Q sets the gain at FREQ while SLOPE controls rejection and the concentration of the resonant edge.
- **Low/High Shelf and Tilt:** Higher orders sharpen the finite-gain transitions while preserving the shelf gain and pivot. Q controls edge resonance; a true first-order shelf at 6 dB/oct has no resonance. High Q may create an intentional peak or dip at the edge.
- **Bell, Notch and Band Pass:** A progressively higher-order band prototype sharpens both skirts in prewarped frequency, retaining the centre and the Q-controlled width. The 6–12 range softens the original shape. At 96 the band-pass has up to 48 dB/oct asymptotic rejection per skirt.
- **Intermediate settings:** A single stable, minimum-phase cascade is designed at each slope, using power-domain polynomial factorisation and continuous pole/zero movement instead of mixing different orders' complex outputs. This eliminates steady-state cancellation between orders. Fractional slopes and finite-gain edge sharpness are nominal rather than literal asymptotic rates. The graph uses the same settled transfer as the audio.
- **Kill:** retains the separate Soft/Sharp/Max elliptic boundary modes and existing LOW/HIGH audition behaviour. Ordinary headphone monitoring auditions the frequency/Q region using the effective SLOPE setting.

High-order paths use 20 ms whole-filter transitions for parameter changes and can ring or settle more slowly. During a moving control gesture these temporary transitions can differ from the graph of the settled target. Fast modulation and large Q/gain values can be demanding; use slower sweeps or gentler slopes where needed. Only audible or outgoing paths process audio; no additional plugin latency is reported.

**Tilt:** the additional TILT control ranges from -100% to 100%. At 100%, the original opposing-shelf shape is used; -100% reverses it. Intermediate settings move the two regions across one another, cancelling at the midpoint without changing the stored GAIN. FREQ sets the pivot, Q shapes the transitions and GAIN defines the end-to-end difference. TILT supports MIDI Learn, automation and sequencer assignment.

New points start as Bell with a stored 12 dB/octave slope. Changing type retains other stored point settings. The graph and audio use matching filter designs with 20 ms smoothed transitions. Bypassed and neutral-gain bell/shelf/tilt paths fade to identity and then stop processing; cut, notch and band-pass filters remain active at zero gain.

#### Channel modes

| Mode | Processes |
| --- | --- |
| ST — Stereo | Both channels |
| LT / RT — Left / Right | The selected channel only |
| MD — Mid | Shared L+R component |
| SD — Side | Difference L−R component |

In mono, Stereo, Left, Right and Mid process the mono signal; Side is inactive.

#### Multi-point editing and note snapping

Ctrl-click to select multiple points. An outer ring marks the selection. Drag any selected point to move the group together, preserving relative frequency spacing and stopping at shared limits. Gain changes apply to gain-capable points. Scrolling adjusts applicable selected points' Q proportionally, or Kill range widths.

The popup edits the primary point only. Individual bypass, gain reset and deletion affect only that point. Click an unselected point to select it alone, or click empty space/close the popup to clear the selection.

Enable **Snap to Note** from the graph context menu to snap new points and horizontal graph movement to equal-tempered notes (A4 = 440 Hz). Group dragging snaps the primary point when the group limits permit. Vertical-only dragging, knobs, automation, MIDI and modulation remain continuous. The setting is retained for the live instance, not saved in presets or projects.

#### Band monitoring (Solo)

Click the headphones button or choose **Solo band** in the point menu.

- Ordinary points audition a unity-peak band-pass following effective FREQ, Q, SLOPE and channel mode, including modulation. It isolates the selected region rather than reproducing the normal EQ filter shape or gain; switch monitoring off to compare the actual EQ effect.
- Kill points audition their LOW–HIGH range using the selected Soft, Sharp or Max slope.
- Monitoring works regardless of the point's gain, bypass or Kill switch state, even when other Kill points mute the entire spectrum.
- In Left/Right mode only that channel is heard; Mid/Side isolate the selected component.

Use **MIX = 100%** for an isolated audition. The normal EQ keeps processing in parallel and monitoring crossfades in/out over 20 ms without altering any settings. The graph shows SOLO P# and a coloured audition response overlay; the spectrum shows the actual audio.

By default, only one point can be monitored. Click headphones again, select another point, or dismiss the popup to stop the current audition.

For several bands, switch on the toolbar **Monitoring Mode** (headphones). Middle-click any desired point directly on the graph, or use the headphones in its popup. Middle-click again to remove that point from monitoring. This does not open its popup or change its bypass state.

Active headphone icons and outer rings highlight, with a coloured audition overlay for each monitored point. You can select other points or close their popups without cancelling the latched auditions. Turn Monitoring Mode off to clear all auditions and restore normal EQ processing, including any pre-existing point bypass states. With the mode off, middle-click returns to normal bypass switching. The individual headphones remain available for single-point auditions.

The audition branches are combined in parallel and level-normalised by the number of active bands. Overlapping bands can interact in phase; this is an audition mix, not a mathematically exact union of frequency ranges. A single audition retains the existing level. The normal EQ/Kill chain keeps running underneath. Hiding or closing the editor, opening the browser or loading a preset/project clears audition selections. Solo and its latch are temporary, not saved or automatable.

#### Reading the graph

The numbered handle represents a point's editable base position. A coloured line and endpoint show its current modulated position, while Q changes the response shape without moving the handle.

```mermaid
flowchart LR
    A[Editable base point] -->|Sequencer, AMOUNT or Dynamic EQ| B[Effective point response]
    B --> C[Combined EQ curve]
    B --> D[Piano note highlight]
```

The embedded piano keyboard highlights the nearest note for every point, using its colour. Selected points are brighter, bypassed points are dimmed, and points sharing a note split its highlight.

- **Left scale:** EQ gain in dB, limited visually to ±36 dB. The response represents wet EQ before MIX, OUT and gating.
- **Right scale:** actual spectrum level in dBFS, independent of EQ gain.
- **L/R and M/S traces:** show channel-specific total stereo response, accounting for phase and cascade order.
- **Shaded high-frequency region:** unavailable at the current sample rate; DSP clamps frequency below Nyquist.

#### Graph display and spectrum

Right-click the graph or a point and open **Graph display**. Toggle the keyboard, IN/OUT spectra, individual/combined response curves, frequency/gain grid, point numbers or solo overlay. The essential displacement guide remains visible when a point is modulated. Reset display options restores defaults.

The subdued IN and coloured OUT spectra show actual stereo mean-power levels, without phase cancellation. Analysis uses sample-rate-adaptive Hann-windowed FFTs (8,192–32,768 samples) and updates at the editor's 30 Hz cadence.

Choose **Freeze spectrum** after a valid trace has been captured to hold both traces for comparison. EQ and audio continue normally. Unfreeze to resume live analysis. Freeze clears on editor closure or sample-rate changes; unfrozen traces fade when audio stops.

Display options are saved per DAW instance, not in sound presets. Hiding both spectra, freezing them or closing the editor stops unnecessary analyser work. If either trace is visible, both input and output taps are analysed.

### Global EQ shaping

The toolbar and the existing MIX/OUT sidebar keep all controls outside the EQ display.

| Control | Use |
| --- | --- |
| Move All (four arrows, immediately left of Monitoring Mode) | Switch on, then drag any point to move all created points together. |
| AMOUNT (sidebar) | Bipolar rotary: -100% to 100%, default 100%. |
| Monitoring Mode (headphones) | Off: middle-click toggles bypass. On: middle-click toggles individual auditions. Turning off clears all auditions. |

**Move All:** horizontal movement preserves relative logarithmic frequency spacing, including Kill LOW/HIGH widths. Vertical movement offsets the gain of bell, shelf and tilt points together; cut, notch, band-pass and Kill points have no vertical gain adjustment. The entire group stops at a shared limit to avoid squeezing its shape. If the ranges cover the full frequency span, horizontal group movement is limited until the ranges are narrowed. The gesture edits the stored point parameters, not the audio pitch. It does not add a SHIFT parameter. The toggle is temporary and is not saved.

**AMOUNT:** 100% is the original gain; 50% halves it in dB; 0% removes gain-based boosts and cuts; -100% reverses their sign. For example, +6 dB becomes -6 dB at -100%. The dynamic maximum RANGE is scaled and reversed too. Cut, notch, band-pass and Kill rejection, MIX, OUT and Gate remain independent. The response and guides show the effective gains. The original point settings are unchanged. This mirrors gain settings; it is not an exact mathematical inverse of a nonlinear or dynamic processor.

AMOUNT supports MIDI Learn, host automation and drag-to-sequencer assignment. Double-click or middle-click to reset to 100%; the usual saved-state reset remains available.

### Kill switches and Invert

The seven compact K1–K7 header switches are assignable to any EQ point. The assignment number uses its point colour; **red indicates active Kill**.

Assign a point using **K** in its popup, the point's right-click menu, or the switch's assignment menu (right-click an assigned switch or click an empty one). Choose **Clear** in the switch menu to remove its assignment.

#### Two ways to reject frequencies

| Assigned point type | When Kill is active | When Kill is inactive |
| --- | --- | --- |
| Ordinary EQ filter | Deep second-order notch at effective FREQ and Q | Restores the original filter |
| Dedicated Kill filter | Rejects the entire LOW–HIGH range | Transparent |

A notch is not complete band removal: lower Q widens it. Use the dedicated Kill type for deep range rejection. Point bypass always takes precedence. Multiple switches assigned to one point act together as OR, rather than cascading duplicate filters.

Deleting a point clears its switch assignments and turns those switches off. MIDI and sequencer mappings attached to the switches remain available for reuse.

#### Momentary and Toggle modes

The round M/T LED beside Kill 1 controls all seven Kill switches. INV has its own separate LED inside its button.

| Mode | LED | Behaviour |
| --- | --- | --- |
| M — Momentary | Unlit | Hold to activate; release to restore |
| T — Toggle | Lit | Press to latch; press again to release |

The Kill group defaults to Toggle; INV defaults to Momentary. Click either LED to change its own mode. Switching to M clears existing latched states for that control. Mouse holds clear on release, plugin editor hide/close or state load and do not overwrite saved switch parameters.

#### INV — invert the selection

INV reverses the effective states of **assigned** Kill switches after individual sequencer modulation. It never rewrites the underlying selection or patterns. Unassigned switches are unaffected.

Example using a three-band preset:

| | Kill 1: Low | Kill 2: Mid | Kill 3: High |
| --- | --- | --- | --- |
| Normal selection | Pass | **Kill** | Pass |
| INV active | **Kill** | Pass | **Kill** |
| INV released (M mode) | Pass | **Kill** | Pass |

```mermaid
flowchart LR
    A[Base Kill states] --> B[Individual sequencer modulation]
    B --> C{INV active?}
    C -->|No| D[Effective Kill states]
    C -->|Yes| E[Reverse assigned states]
    E --> D
    D --> F[EQ response and switch colours]
```

Drag the `::` handle on a Kill switch or INV to TARGETS. Switch modulation is binary: at least 50% of full directional movement after target depth changes the state. Unipolar + can turn a base-off switch on; Unipolar - can turn a base-on switch off; Bipolar can override in either direction. Smaller or neutral movement retains the base state. Disabling modulation restores the underlying state.

Kill states and assignments are saved and host-automatable. The global Kill M/T preference is saved in DAW instance state only. INV and its mode are saved parameters, host-automatable and MIDI-learnable; MIDI CC controls their values directly. Point bypass and band monitoring retain precedence.

### Kill filter and presets

Select **Kill** in a point's filter-type dropdown to create a visible frequency rejection range.

| Control | Function |
| --- | --- |
| LOW | Lower boundary |
| HIGH | Upper boundary |
| SLOPE | Soft, Sharp or Max boundary steepness |
| Horizontal drag | Move both boundaries, retaining width |
| Scroll up / down | Narrow / widen around the geometric centre |
| Shift + scroll | Fine width adjustment |

LOW and HIGH remain independently adjustable. Scroll stops at the frequency limits and does not move the centre. Crossed boundaries are ordered internally. LOW at 20 Hz extends to DC; HIGH at 20 kHz extends to Nyquist.

The graph shows both boundaries, a coloured region and a numbered handle even when the assigned switch is off. An unassigned enabled Kill point rejects its range continuously; assigning it to a switch makes that switch control its rejection. The region, boundaries and point highlight stay bright when unassigned or assigned with the switch released. An effective Kill switch dims its point and region until released (including INV and sequencer changes). Bypassed points remain dim.

#### Width versus slope

```text
        LOW                 HIGH
         |                    |
PASS ────┐                    ┌──── PASS
         │    KILLED RANGE    │
         └────────────────────┘
         <------ WIDTH ------->
```

*Conceptual response, not a measured curve. Real boundaries have a transition region.*

Changing width moves LOW and HIGH. Changing slope controls the steepness of the transitions, not the width. Soft has a wider transition; Sharp is steeper; Max has the narrowest transition and longest settling/ringing.

The filters use double-precision elliptic IIR sections, with nominal 112 dB stopband rejection and approximately 0.1 dB passband ripple per filter. All three slopes target the same stopband rejection. These are causal filters, not ideal brick walls: steep settings can ring and do not instantly remove all transient energy. No extra plugin latency is reported. The graph displays the steady-state response within its ±36 dB scale.

LOW, HIGH and SLOPE support automation and MIDI Learn. Drag LOW or HIGH into a sequencer to animate either boundary independently, or sequence the assigned Kill switch to rhythmically enable rejection. The graph, monitoring and coverage detection follow the effective boundaries. Fast motion changes the filter using its existing 20 ms crossfades; ringing and settling remain audible at steep settings, particularly at low frequencies. For smoother sweeps use slower modulation, gentler slopes or smaller Depth. Dynamic EQ and signal-part weighting are not supported for this filter type. Other stored point settings remain available when changing types.

#### Factory Kill EQ presets

Open the preset browser and choose **Kill EQ**.

| Preset | Active assignments | Unassigned switches |
| --- | --- | --- |
| 3-Band Kill | 1–3 | 4–7 |
| 4-Band Kill | 1–4 | 5–7 |
| 5-Band Kill | 1–5 | 6–7 |
| 6-Band Kill | 1–6 | 7 |
| 7-Band Kill | 1–7 | None |

Each preset creates real numbered points with logarithmically spaced, editable ranges using Max slope. All switches start off.

```text
LOW FREQUENCIES                                  HIGH FREQUENCIES
3-Band    [       1       ][       2       ][       3       ]
4-Band    [     1     ][     2     ][     3     ][     4     ]
5-Band    [    1    ][    2    ][    3    ][    4    ][    5    ]
6-Band    [   1   ][   2   ][   3   ][   4   ][   5   ][   6   ]
7-Band    [  1  ][  2  ][  3  ][  4  ][  5  ][  6  ][  7  ]
```

*Illustrative assignment layouts on a logarithmic frequency axis.*

With MIX fully wet and bypass off, activating every assigned switch in a factory preset reaches exact wet silence after a 20 ms ramp. Releasing all switches restores the signal. This full-range mute applies when active Stereo (or effective mono) ranges cover DC–Nyquist; channel-specific or incomplete ranges do not necessarily mute both channels.

The five factory presets are created on first launch if absent. Existing files are never overwritten. See [preset compatibility](#preset-compatibility) if upgrading from an older development build.

### Dynamic and transient EQ

#### Dynamic EQ

For a Bell, Low Shelf, High Shelf or Tilt point, click **DYN OFF** in the floating panel to enable Dynamic EQ. Further clicks cycle through **DYN INT** (main input), **DYN EXT** (external sidechain) and **DYN OFF**. The active mode is highlighted; the four dynamics controls appear in either active mode. The original right-click commands are still available.

| Mode | Detector |
| --- | --- |
| OFF | Static EQ |
| INT | Main input |
| EXT | External sidechain |

The expanded panel contains four controls:

| Control | Range | Init | Purpose |
| --- | --- | --- | --- |
| THRESH | -80 to 0 dBFS | -24 dBFS | Level above which dynamic gain changes |
| RANGE | -24 to +24 dB | -6 dB | Maximum cut or boost; zero disables detection |
| ATTACK | 0.1–200 ms | 10 ms | Detector rise time |
| RELEASE | 5–2,000 ms | 150 ms | Detector fall time |

One dB of detector level above threshold produces one dB of gain movement, capped by RANGE and the point's ±36 dB gain limits. Negative RANGE cuts; positive RANGE boosts.

```mermaid
flowchart LR
    A[Main input or external sidechain] --> B[Detector tuned by FREQ and Q]
    B --> C[Threshold, attack and release]
    C --> D[Range-limited gain change]
    E[Base point gain] --> F[Effective EQ gain]
    D --> F
```

The detector respects the selected channel mode. Stereo links channels using the larger detected amplitude. Attack/Release describe the detector; the EQ itself follows the smoothed gain target. The original graph point remains editable while the response follows the current dynamic target. Kill and point bypass take precedence.

Dynamic EQ varies the gain of a filter in response to the detected signal level; it does not vary slope. Low Cut, High Cut, Notch, Band Pass and Kill do not have an adjustable gain in Prism, so they do not support this detector-driven gain change. Dynamics settings are retained when switching to an unsupported filter type. FREQ/GAIN/Q sequencing continues to work. The four dynamics knobs support MIDI Learn and automation, but are not separate sequencer targets. All points start static.

#### External sidechain

Select **DYN EXT** in the point popup, or right-click a dynamic point and select **Dynamic EQ detector → External sidechain**. Internal is the default. To use External, route audio to Prism's optional mono/stereo sidechain input in your host.

The sidechain is used only for detection and is never mixed into the audio output. A mono sidechain is duplicated for detection (so Side detects silence). If the sidechain bus is disabled or silent, dynamic gain returns toward neutral rather than falling back to the main input. The source is saved and automatable; monitoring and spectrum still use the main signal.

#### Transient and sustain EQ

Click the point popup’s **ALL → TRANSIENT → SUSTAIN** button to cycle Signal Part directly. The two selective modes are highlighted. The original right-click **Signal part** submenu remains available. The button supports MIDI Learn and is hidden for Kill points; the stored choice is retained if you change filter type.

| Mode | Behaviour |
| --- | --- |
| All | Normal EQ |
| Transient | Weights the correction toward rising attacks |
| Sustain | Weights the correction toward the remaining signal |

Fast and slow envelopes estimate attack activity, with complementary smooth weights for Transient and Sustain. This is adaptive EQ, not exact source separation or look-ahead processing. Detection follows the point's frequency, Q and channel mode and always uses the main input, even if Dynamic EQ uses a sidechain.

Works with the original eight filter types, independently of Dynamic EQ and modulation. Kill overrides weighting, and point bypass takes precedence. The graph displays the approximate weighted wet response; the base handle stays fixed. The mode is saved and automatable, introduces no extra latency, and unused detectors sleep.

#### Automatic gain compensation (AGC)

Click **AGC** beneath OUT to gradually match the wet EQ signal's RMS level to its input. The live correction appears below the button. OUT remains an independent trim.

- Stereo-linked correction from -12 to +12 dB, with 100 ms measurement windows, approximately 400 ms power averaging and 750 ms gain smoothing.
- Correction holds during Kill, solo, very quiet input or near-total rejection; INPUT gating pauses measurement during attenuated samples.
- Disabling AGC or removing all active filters returns its correction to unity over 20 ms. Bypass/state resets clear learned levels.

AGC is off by default, saved, automatable and MIDI-learnable. It does not modify point settings or the EQ curve and is not a sequencer target. It performs RMS matching, not perceptual loudness matching or limiting; large boosts can still clip.

### Sequencers

Prism has three independently enabled modulation sequencers. Each has its own 32 steps, timing settings and 16 target slots. All three can operate simultaneously.

#### Power and selection

```mermaid
flowchart TD
    A[Master SEQ LED] --> B[SEQ 1 power]
    A --> C[SEQ 2 power]
    A --> D[SEQ 3 power]
    B --> E[SEQ 1 modulation]
    C --> F[SEQ 2 modulation]
    D --> G[SEQ 3 modulation]
    H[SEQ 1 timing settings] --> E
    H --> I[Independent Gate]
    J[Gate Mode] --> I
    K[SEQ 2 timing settings] --> F
    L[SEQ 3 timing settings] --> G
```

- Click the header SEQ text to open or close the panel; its LED controls modulation power.
- SEQ 1/2/3 radio buttons select which bank you are editing. Their adjacent green LEDs control each bank independently.
- Init: master and SEQ 1 enabled, SEQ 2/3 disabled; all three use Sine.
- Gate shares SEQ 1's timing but has its own independent power (see [Gate](#gate)).

#### Assigning targets

1. Select the desired sequencer bank.
2. Drag an eligible `::` parameter heading or switch handle into TARGETS.
3. Adjust the left dial for **Depth** and the right dial for **Phase**.
4. Enable the target and the bank, then start playback or trigger it with MIDI as appropriate.

| Target control | Function |
| --- | --- |
| Enable | Activate or bypass this assignment |
| Depth (left) | Amount of modulation |
| Phase (right) | Offset through the playback cycle, 0–360° (default 0°) |

Phase shifts a target through the complete playback cycle, not through each oscillation of a multi-cycle waveform. 0° and 360° are equivalent. In Once mode, an offset can reach and hold the last step early but cannot extend or retrigger the phrase. Gate timing is not phase-shifted by targets.

Both dials support the standard drag, scroll, Shift and reset gestures. Hover or edit them to see their values in the information strip. Depth, Phase and target enable support MIDI Learn and host automation.

**One parameter, one owner:** an assigned parameter belongs to only one target slot across all three banks, even if disabled. Drag it to another bank and choose **Move** or **Keep**. Move retains Depth, Phase and enabled state; Keep leaves the original unchanged. Dropping onto its own bank is a no-op. A full destination cannot remove the original assignment. Target randomisation also respects exclusive ownership.

Target-choice IDs are saved but are not host-automatable or MIDI-learnable; presets and DAW states with invalid or duplicate assignments are rejected. The target parameter's own normal automation remains available.

Available targets include FREQ, GAIN, Q, TILT, LOW and HIGH for each of the 16 EQ points, seven Kill switches, INV, AMOUNT and shared sequencer/output controls (127 choices in total). Only applicable controls are available for each point. Direct right-click sequencer assignment is not implemented; use the drag handles.

#### Timing and shape controls

| Control | Function |
| --- | --- |
| RATE | Step timing / note division |
| HOST SYNC | Follow host tempo and musical position |
| START / END | Define the playback range; LINK connects range adjustment |
| DIRECTION | Choose how the range is played |
| Polarity | Unipolar +, Bipolar or Unipolar - |
| SQ ATT / SQ REL | Smooth rising and falling modulation |
| DEPTH | Shape the overall strength of the stored pattern |
| OFFSET | Apply an overall offset to the pattern |
| WAVEFORM | Generate a modulation shape |
| USER | Load a saved sequence |
| ANIMATE | Control sequencer animation |
| STEPS arrows | Rotate the step values around the 32-cell pattern |

| Direction | Playback |
| --- | --- |
| Forward | Loop from START to END |
| Reverse | Loop in the opposite direction |
| Bounce | Travel back and forth through the range |
| Random | Randomised order |
| Played | Restart the forward pattern on the first held MIDI note |
| Once | Play the selected range once on MIDI note-on, then release |

For **Once**, route MIDI note events to Prism in your host. When HOST SYNC is enabled, Once follows host tempo rather than transport position. On completion, modulation returns to the unmodulated values and Gate releases if driven by SEQ 1's Once timing.

With ordinary HOST SYNC playback, matching rates, ranges and directions produce matching clock positions. Different settings can intentionally create polyrhythms. All four position markers (three sequencers and Gate) use the same audio-block endpoint for their display; modulation remains block-rate and Gate sample-level.

#### Editing the pattern

Drag or scroll over a step to change its value. Scroll up moves the visible bar edge up, and scroll down moves it down, even in Unipolar - mode. Hover or edit to read its step number and percentage. Shift provides fine adjustment.

DEPTH and OFFSET are bipolar and display one decimal place. Negative DEPTH contracts the steps toward neutral; positive DEPTH expands them toward full scale. At 100% DEPTH and zero OFFSET, unipolar steps reach full magnitude and bipolar steps retain their original signs (an exactly neutral step moves positive). Return DEPTH to 0% to recover the original pattern. Stored steps are not rewritten.

Scroll WAVEFORM or USER to step through adjacent choices or saved sequences. The current choice remains selected; choose another item before reapplying the same one. User sequence files save the step/gate pattern, not target assignments. Loading a file containing Gate data in any bank can replace the shared Gate pattern.

#### Example: oval EQ movement

1. Select Sine, Bipolar, Forward and START 1 / END 32.
2. Assign one point's FREQ and GAIN to two different target slots in the same bank.
3. Set the right-hand Phase dials to 0° for FREQ and 90° for GAIN.
4. Adjust their left-hand Depth dials independently. Use SQ ATT / SQ REL to smooth the movement.

```text
                       Gain +
                         ↑
                     .-------.
                  .-'         '-.
     FREQ low ←  (   Base point  )  → FREQ high
                  '-.         .-'
                     '-------'
                         ↓
                       Gain -
```

The base handle remains editable while the response and coloured displacement guide follow the modulation. The shape above is illustrative; actual movement depends on depth, smoothing and the chosen waveform.

### Gate

Gate is a rhythmic audio processor that can operate even when **all three modulation sequencers and the master SEQ LED are off**. It uses one shared 32-step pattern and SEQ 1's timing controls; the Gate Mode radio buttons determine whether and where it runs.

#### Gate routing

| Mode | Signal affected |
| --- | --- |
| INPUT | Signal entering the EQ/effects; the dry MIX path is unaffected |
| EFFECT | Processed wet signal before MIX |
| OUTPUT | Complete processed output after MIX and OUT |
| OFF | No gating |

#### Gate steps

| State | What happens during a step |
| --- | --- |
| Off | Gate closed |
| Short | Gate open for the initial SHORT length |
| Long | Gate open for the initial LONG length |
| Rest | Gate open throughout |

```text
             One step (time →)
Off          _____________________
Short        ─────┐_______________
Long         ───────────────┐_____
Rest         ─────────────────────
```

*High line = passing audio; low line = gating. Actual transitions are smoothed.*

SHORT adjusts the opening duration from 10–60% of a step; LONG from 65–95%. GT ATT and GT REL control the opening and closing envelope independently (1–100 ms per-stage time constants, default 2 ms). A two-stage S-shaped envelope softens the initial gain change and preserves continuity when a pulse is interrupted. Switching Gate OFF smoothly restores full gain using GT ATT. The new envelope takes longer to settle than the original one-pole; longer settings can overlap subsequent steps. Very short settings may still sound sharp on bass-heavy material. Drag their headings onto a sequencer target or use MIDI Learn and automation. The two times are also saved with user sequences. Use the GATE arrows to rotate the Gate pattern without changing modulation step values. Randomisation is also available. Gate controls and the step grid remain editable when Gate Mode is OFF.

#### Shared timing and dimming

SEQ 1's RATE, HOST SYNC, START, LINK, END and DIRECTION remain available whenever either SEQ 1 modulation or Gate is active.

| SEQ 1 modulation | Gate | Shared timing controls |
| --- | --- | --- |
| On | On | Lit |
| On | Off | Lit |
| Off | On | Lit |
| Off | Off | Dimmed and disabled |

Here, SEQ 1 modulation is on only when both the master and bank LEDs are enabled. SEQ 2/3 timing follows only their own modulation power.

Gate step colours follow the SEQ 1 theme colour regardless of which bank is selected. Other Gate controls retain their normal theme colours. The Gate row, arrows and SHORT/LONG/GT ATT/GT REL controls dim only when Gate Mode is OFF; its mode options remain fully visible. Its active-step marker follows its own active state, using the same clock as SEQ 1. Inactive modulation paths are skipped; SEQ 1's shared clock runs whenever either engine requires it.

### MIDI Learn

Use hardware MIDI CC controls for performance or automation. Your host must route MIDI CC messages to Prism.

1. Click the MIDI socket icon beside Randomise to enter Learn mode.
2. Left-click an outlined control to arm it.
3. Move a hardware control that sends MIDI CC.
4. Confirm that the CC badge appears, then click the MIDI icon again to leave Learn mode.

Right-click an outlined control to clear its assignment. Mappings work with the editor closed and are stored per DAW instance, separately from sound presets. New instances start unassigned. The former global `MidiLearn.ini` is not used.

The master SEQ LED and all three bank power LEDs have separate mappings. Bank selector radios only choose the edited bank. WAVEFORM and USER can also be learned; CC values select entries across the available list (USER ignores an empty file list).

#### Pattern nudging with MIDI

With SEQ and MIDI Learn enabled, arm the STEPS or GATE arrow pair and move an **absolute** MIDI CC controller (0–127).

- Each increase of one CC unit rotates the pattern one cell right; each decrease rotates left.
- Larger changes rotate by the exact signed difference, wrapping across all 32 cells.
- STEPS affects modulation values only; GATE affects the shared Gate states only.
- Learning establishes a starting position without rotating. Restored mappings use the first received value as their starting position.

Each arrow pair has its own mapping. Relative encoder modes are not supported for this action; configure the hardware or host to send absolute CC values.

MIDI Learn and mappings remain available when Prism's own Power is off, provided MIDI reaches the plugin. Native host bypass is separate: some hosts stop processing or forwarding MIDI while bypassed, in which case Prism cannot respond.

### Presets and portable data

#### Preset browser

Browse folders and favourites, step through presets, or copy/paste settings. The seven Kill switches, their M/T LED and INV remain available while the browser is open, so you can audition presets without closing it. Use SAVE to update the associated file and SAVE AS to create a new one. Overwriting an existing file requires confirmation; Cancel or Escape leaves it unchanged.

Right-click a preset (including one in Favourites) and choose Delete to move it to the Recycle Bin after confirmation. Deleting the loaded preset leaves the current sound intact but clears its file association.

#### Return to a clean starting point

Open **Default → INIT** to restore the factory parameter settings: no EQ points, no assigned Kill switches or sequencer targets, INV off, MIX fully wet and OUT at 0 dB. The sequencer patterns and power return to their original defaults. Gate starts in INPUT mode with every step set to Rest (audio passes through).

INIT is created automatically on launch if missing, using Prism's actual current factory parameter state. Existing files are never overwritten. To regenerate an edited INIT file, move it out of the Presets folder and reload the plugin. Instance settings such as MIDI mappings, zoom, theme and the Kill group M/T mode remain unchanged. Turn off Mix Lock if you also want to reset MIX.

#### Folder structure

Prism creates its data directory beside the VST3 file or bundle when it runs, not during compilation.

```text
Prism.vst3
Prism_Data/
├── Settings/
│   ├── Theme.xml
│   └── ZoomDefault.txt
├── Presets/
│   ├── Default/
│   │   └── INIT.prismpreset
│   └── Kill EQ/
│       ├── 3-Band Kill.prismpreset
│       ├── 4-Band Kill.prismpreset
│       ├── 5-Band Kill.prismpreset
│       ├── 6-Band Kill.prismpreset
│       └── 7-Band Kill.prismpreset
├── Sequences/
└── Themes/
```

*Key folders and factory presets; additional files and user subfolders may be present.*

| File | Purpose |
| --- | --- |
| `.prismpreset` | Sound and parameter settings, including target assignments |
| `.prismseq` | Modulation step/gate pattern, without target assignments |
| `.xml` in Themes | Shareable component colour palette |

Back up `Prism_Data` with the plugin. If the portable Settings folder cannot be created or written to, the component-theme system uses `%APPDATA%/Dead Channel Audio/Prism_Data/Settings` and its sibling Themes folder as a fallback. This does not change the storage policy for other settings.

#### Preset compatibility

The current development state schema is **21**. Older development presets and host states are incompatible; Prism does not migrate them. When upgrading from a schema earlier than 21, move the older factory `Default/INIT.prismpreset` and `Kill EQ` presets outside `Presets` so the current versions can be generated. Do not discard your custom presets. The current factory folder is **Kill EQ**, not Kill or Kill Points.

### Appearance and zoom

#### GUI zoom

Click the visible logo to open the zoom menu. Choose 75–300% in 25% increments, or resize the window from its corner. The menu shows the current zoom and ticks an exact listed match. **Set as Default** saves zoom for new instances; each DAW instance saves its own zoom separately from effect presets.

#### THEME knob

| Position | Appearance |
| --- | --- |
| 0% | Background artwork |
| 50% | Centre gradient (charcoal by default) |
| 100% | Effect-colour gradient (#753632 upper endpoint by default) |

The knob blends continuously between these positions. The main and sequencer surrounds share a vertical gradient but remain visually separate. The colour bar and target Depth/Phase accents use the right gradient's top colour, independently of the bar's opacity.

#### Theme Editor

Click the gear to open the floating colour editor, centred over Prism. Drag its title strip to move it around the desktop. It scales with GUI zoom and stays above the plugin during editing.

- Select a component swatch and adjust it with the colour picker.
- Click the full-width preview to type or paste a six-digit RGB hex code, with or without `#`. Valid values apply immediately; invalid or incomplete entries restore the current colour on Enter or focus loss.
- Right-click a swatch to Copy or Paste; use Reset colour or Reset all for factory colours.
- Load browses `.xml` themes and their subfolders. Save updates the current file after confirmation; Save As chooses a new destination and confirms overwrites.
- **Set as Default** saves the palette for new plugin instances.

| Theme role | Affects |
| --- | --- |
| Centre gradient top / bottom | Background at THEME 50% |
| Right gradient top / colour bar | Upper background at 100%, colour bar and target dials |
| Right gradient bottom | Lower background at 100% |
| Effect accent / popup borders | Floating panel borders |
| Main / sequencer panel backgrounds | Independent inset backgrounds |
| EQ spectrum IN / OUT | Spectrum traces, fills and legend |
| Sequencer 1 / 2 / 3 | Individual modulation banks; SEQ 1 also colours Gate steps |

The edited palette stays with the live instance even after its editor closes, but is not part of DAW state or effect presets. Sequencer colours are global palette roles, not preset HSL parameters. There is no separate Gate step colour swatch. The current XML theme format requires all **45 component colours**; older development palettes are rejected. Reapply and save desired colours using the current editor.

## Build

For building from source, place Prism beside the shared tools folder:

```text
_Projects/
├── _Tools/
│   ├── cmake/_4.5.1/bin/cmake.exe
│   └── JUCE/_9.0.4/
└── Prism/
    ├── - Build.bat
    ├── source/
    └── Resources/
        ├── logo.png
        └── background.jpg
```

Visual Studio Community 2026 x64 is also required. Keep your existing Resources folder; source updates exclude it. Use the final Artvera logo artwork and rebuild after replacing artwork. The logo is fitted into the 207 × 43 px header area; optional background artwork is 910 × 520 px. Missing or invalid background artwork falls back to the surround gradient.

1. **Save your PHI session first.** The build script forcibly closes running `PolyHostInterface.exe` instances. Unsaved changes may be lost. Close any other VST3 host normally before building.
2. Double-click `- Build.bat` in the Prism project folder.
3. Find the portable binary in `dist/Prism.vst3`. The build does not install the plugin or create the data directory.

If the build fails, send `Results.log`.

## Testing

Use this checklist after compiling or updating Prism:

| Area | What to verify |
| --- | --- |
| Build | No errors or warnings; host reports the expected version |
| Audio | Default transparency, normal EQ, MIX/OUT, bypass, mono/stereo and safe output levels |
| Kill | Each factory layout, individual rejection, full wet silence, restoration, independent M/T and INV, monitoring; test both modes with the preset browser open |
| Monitoring | Middle-click bypass with mode off; middle-click solo with mode on; multiple auditions, popup headphones, and restoration of existing bypass states when mode is switched off |
| Sequencers | Target assignment/transfer, independent bank power, matched HOST SYNC timing, Depth/Phase and reset gestures |
| Gate | Works with all modulation off; correct routing and timing-control dimming |
| MIDI | Learn, clear, nudge, persistence, host automation and editor-closed operation |
| Files | Default/INIT creation and loading, preset/sequence save and load, overwrite confirmation, current-format validation |
| Appearance | Zoom, palette editing and default persistence, copy/paste/reset, Save/Save As/Load, target dial colour, theme endpoints |
| Host shutdown | Reopen the editor, test multiple instances, cancel dialogs and close the host normally with theme editor open |

For development history, see [Changelog.md](Changelog.md). For the feature roadmap, see [PROJECT_PLAN.md](PROJECT_PLAN.md).
