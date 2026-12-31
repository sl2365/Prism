## v1.24.2 — Template v0.1.91 sequencer, envelope follower and hard steps (2026-12-31)

- Port the Template v0.1.91 sequencer panel, circular Link, glow clearance, bipolar detents and smooth knob travel. Add the global ENV follower, INT/EXT detection, two traces, sensitivity/attack/release/HP/LP/depth and independent 16-target list.
- Add Normal, Played, Step, Env Played and Env Step direction modes; preserve existing direction indices and migrate the legacy Played choice.
- Add mirrored switch modulation in all polarities, based on the shaped sequence before per-target depth. Add draggable/animated main power, AGC and EQ-point power destinations, preserving all 145 prior target IDs. Use schema 22 and default-complete older presets.
- Zero SQ ATT/REL and Step modes use hard modulation without generic destination ramps; Gate ATT/REL now span 0–100 ms, with true hard edges at zero. Existing manual filter transitions and Prism EQ/analyser functionality remain.
- Preserve Prism sequence files, expanded display, artwork, global themes and instance MIDI mappings; README excluded. Standalone C++17 tests passed; Windows build and PHI usability/audio testing pending.

## v1.24.1 — Responsive Keys spectrum and middle C marker (2026-12-28)

- Mark C4 below its exact piano-key centre in the existing frequency label row whenever the keyboard is visible. Preserve the graph height, keyboard highlights and all controls.
- Replace the single long Keys-mode FFT window with four overlapping, independently averaged and refreshed octave-range windows. At 48 kHz, use 8192 samples from C4 upwards, 16384 for C3–B3, 32768 for C2–B2, and 65536 below C2; scale each window with sample rate. Refresh at up to 30, 15, 10 and 6 frames per second respectively. This makes upper and midrange notes appear and respond more quickly while preserving the original sub-bass resolution and note-aligned display.
- Verified note accuracy at 44.1, 48, 96 and 192 kHz and initial response time at 48 kHz (approximately 200 ms for C4+, 367 ms for C3, 700 ms for C2 and 1367 ms for A0, at 30 Hz UI ticks). Long bass windows remain slower by design. Extra overlapping transforms are editor-only; live Windows performance and PHI visual verification pending. Numeric FFT modes, audio DSP and saved analyser settings remain unchanged.

## v1.24.0 — Version update (2026-12-28)

- Establish v1.24.0 as the new release version; retain all v1.23.24 functionality unchanged.

## v1.23.24 — Piano-key spectrum analyser (2026-12-28)

- Add Keys as the second FFT SIZE rotary position, directly between Auto and 512. Use a high-resolution, sample-rate-scaled Hann FFT (65536 / 131072 / 262144 samples) and group interpolated spectrum peaks into nearest equal-tempered notes (A4 = 440 Hz) using the existing piano keyboard mapping. Show separate themed IN/OUT note bars with hover note name, frequency and available levels. Preserve AVG TIME, ANTI-ALIAS, keyboard and trace visibility options, and all original numeric sizes.
- Limit note-mode FFT refresh to approximately 6 Hz to control GUI cost; its longer analysis window trades response speed for bass-note resolution. It shows spectral peaks (including harmonics), not MIDI or chord recognition. Retain existing host state format (including the Keys selection), preset compatibility and audio DSP. Tested at 44.1, 48, 96 and 192 kHz; Windows/PHI display verification pending.

## v1.23.23 — Expanded analyser control spacing (2026-12-28)

- Replace FFT SIZE dropdown with a matching rotary control using eight discrete positions, displaying Auto or the actual FFT sample count; support drag, scroll, exact typed values and reset to Auto.
- Space FFT SIZE and AVG TIME on the existing 87 px sidebar rotary pitch below AMOUNT and give ANTI-ALIAS a matching gap. Preserve the normal graph layout and expanded-only visibility. All saved analyser settings and audio processing remain unchanged. Windows/PHI visual verification pending.

## v1.23.22 — Expanded spectrum settings and preset compatibility (2026-12-28)

- Add FFT SIZE (Auto or 512–32768 samples), AVG TIME (0–10000 ms, factory 400 ms) and ANTI-ALIAS (factory on) below AMOUNT. Show these only in the actual expanded graph; hide them during normal graph, sequencer preview or preset browser. Preserve graph/sidebar geometry.
- Auto selects the previous sample-rate-dependent FFT size. Average linear stereo power using elapsed sample time and a 20 dB decay reference; zero disables averaging. Toggle between smoothly stroked and pixel-stepped spectrum drawing. These are analyser-only controls recalled in host instance state, not effect presets, automation parameters or global themes. Changing FFT size invalidates the old spectrum/freeze; AA does not affect sound or the EQ response. 
- Adopt the Template v0.1.83 tolerant preset/host completion engine. Fill missing parameters or missing/blank values from factory defaults, retain valid values by stable ID, ignore obsolete parameters and save complete current-schema files. Preserve verified schema 19/20 target catalogues and migrate old ordinal EQ slopes to dB/oct; unverified legacy target indices use factory unassigned values instead of guessing. Reject malformed known values, conflicting current-schema targets, wrong product and future schemas. No automatic rewrite of named presets.
- Apply the Template v0.1.83 centre detent to true bipolar rotaries and both signed MIX readouts, preserving native parameter ranges, Shift precision, typed values and reset gestures. Retain circular hit areas and the existing non-centre resolution.
- No change to audio processing, parameter IDs, target ordering, preset schema 21, sequencer or themes. Windows/PHI build and visual verification pending.

## v1.23.21 — EQ display expansion recall (2026-12-26)

- Retain the graph expansion preference and temporary sequencer visibility in each live processor, rather than only in its editor, so closing/reopening the editor when changing PHI tabs does not reset the view. Save both flags with the existing GUI preferences in Settings.ini for a fresh instance or host restart. Missing flags default to the normal unexpanded graph.
- Keep the expansion button lit when expanded mode is preferred. Opening SEQ temporarily shows the normal-height graph and sequencer; hiding SEQ restores the 524 px graph without losing the preference. Turning expansion off restores normal layout and retains the currently remembered sequencer visibility.
- Preserve toolbar and layout dimensions, DSP, parameters, theme and MIDI/host/preset state formats. Windows/PHI visual verification pending.

## v1.23.20 — Expandable EQ display (2026-12-26)

- Add a 26 × 26 px Expand EQ Display toggle immediately to the right of Monitoring Mode, with the matching themed frame and a vertical-resize icon. Shift the existing Kill mode, K1–K7, INV, Move All and Monitoring Mode group left by 31 design px, preserving all widths and inter-control spacing; logo and shared preset/header controls stay fixed.
- Normal mode retains the original 818 × 270 px EQ graph. Expanded mode keeps its top-left position and width and adds 254 design px of height (818 × 524), using the entire sequencer allocation at the existing full editor height even when the sequencer was previously hidden. Move the footer down by the same amount, extend the main surround, sidebar and preset browser lists coherently, and preserve GUI zoom and graph point/popup geometry.
- Hide all sequencer panels visually without changing their enablement, modulation or Gate processing; restore the previous panel visibility on collapse. Clicking SEQ while expanded returns to the normal graph with the sequencer visible. The expansion is editor-only and starts off; the normal sequencer visibility preference is still saved. Preserve DSP, parameters, MIDI mapping and state schema 21. Windows/host visual verification pending.

## v1.23.19 — Template v0.1.81 global complete themes and INIT (2026-12-17)

- Port the exact shared Template v0.1.81 complete global theme store, Theme Editor and backdrop. All Prism instances share all 43 current component colours, THEME position, Hide Bar and named-file association; persist the last-used theme in Settings/ActiveTheme.xml independently of named/default themes and DAW/effect state. Restore it after host restart. Missing older colour/settings fields use Prism factory values; retain #753632 accent and gradient top and both independent spectrum roles.
- Fade directly from artwork at THEME 0% to the selected top/bottom gradient at 100%; prefer Resources/background.png, fall back to background.jpg. Remove obsolete centre gradient roles. Keep the bar fully opaque and outline-free, with the Template Hide Bar checkbox on the gradient-top role; hide only the bar, not target dials.
- Keep the already-matching three-bank sequencer, independent Gate (including S-shaped envelopes and dimming), compact dropdown arrows and USER text unchanged. Preserve every parameter ID, target order (145), timing, graph/Kill DSP, panel geometry and product identity.
- Generate missing Default/INIT.prismpreset from an immutable factory snapshot, including Sine waveform metadata; use the Template no-replace Windows file move. Keep existing INIT and Kill EQ presets intact.
- Port the shared factory-default completion engine for preset/DAW files; accept schemas 20 and 21 only (v1.23.11 catalogue verified as the exact 143-target prefix). Preserve Prism's host-only graph and Kill M/T settings, MIDI maps, zoom and saved reset state; reject incompatible schemas and malformed known values. No automatic rewrite of loaded named files or state-schema change. Use the user's latest README with targeted updates only. Windows build, live visual/audio and host restart verification pending.

## v1.23.18 — Matching inactive USER caption

- Match the empty USER waveform selector caption to the same disabled text shade and alignment as the selected WAVEFORM value when the sequencer master or edited bank is off. Preserve the original active placeholder, selected filename, geometry, Gate operation, DSP, parameters and state schema (21). Resources excluded; Windows visual verification pending.

## v1.23.17 — Matching Gate OFF control dimming

- Render Gate SHORT, LONG, GT ATT, GT REL and both Gate step-adjust arrows with the same inactive palette and existing opacity as the modulation sequencer. Suppress active hover/press ink while visually dimmed, but keep the Gate controls editable. Restore normal themed colours whenever Gate is active. No layout, MIDI, audio/DSP, parameter or state schema (21) changes. Resources excluded; Windows visual verification pending.

## v1.23.16 — S-shaped Gate envelopes

- Replace the single-pole Gate gain with two cascaded smoothing stages, retaining the 1–100 ms range and 2 ms defaults. Preserve intermediate envelope state when a pulse is interrupted. Release outgoing INPUT/EFFECT/OUTPUT routes to unity smoothly on Gate OFF or route changes; no hard gain reset. Preserve Gate clock, step durations, controls, parameter IDs and preset schema (21). The changed shape has longer settling; audio differs during Gate edges. No additional latency or allocation. Resources excluded; Windows compilation and host listening pending.

## v1.23.15 — Direct Signal Part selection

- Add a three-state ALL / TRANSIENT / SUSTAIN button to the existing point popup for all eight conventional types, matching DYN styling. Hide for Kill; preserve context menu, stored choices and existing DSP. Support host automation and MIDI Learn through the existing Timing parameter. No geometry or schema changes (21). Resources excluded; Windows compilation and host visuals pending.

- Warning-fix revision: rename the local Signal Part caption array to avoid hiding the class member (MSVC C4458). Retain full ALL / TRANSIENT / SUSTAIN labels and original popup layout.

## v1.23.14 — Sequencer spacing and envelope captions

- Move HOST SYNC and WAVEFORM 16 px left, reduce the SEQ selector layout width to 64 px, and retain USER and ANIMATE positions. Move all Gate routing radios and the four Gate knobs 12 px right. Keep RATE, START, LINK, END, DIRECTION, step grid and TARGETS fixed. Use SQ ATT / SQ REL for modulation envelope captions and GT ATT / GT REL for Gate envelope captions, including matching label/control help prefixes. Gate envelope headings are 58 px wide and remain centred on their knobs. Both projects use identical sequencer layout; retain existing parameter IDs, host/target names, DSP and schema. Resources excluded; Windows compilation and host visual verification pending.

## v1.23.13 — Gate envelope minimum

- Raise Gate ATT/REL minimum to 1 ms in the parameter ranges, rotaries and effective DSP, including sequencer modulation. Keep 100 ms maximum, 0.1 ms resolution and 2 ms defaults. No layout, timing, parameter ID or state schema changes (21). Existing normalized automation may map to slightly different times. Resources excluded; Windows compilation and listening tests pending.

## v1.23.12 — Gate attack/release and sequencer alignment

- Added independent Gate attack and release (0–100 ms, default 2 ms), with shared Gate sequencing, saved state and user-sequence support. Moved Gate Mode left of SHORT/LONG, added ATT/REL to their right, and aligned OFFSET to ATT/REL values. Existing Gate routes and timing retained. State schema 21; new targets appended. Factory effect accent and popup borders now #753632. Resources excluded; Windows compilation and host testing pending.

## v1.23.11 — Theme colour and Kill range highlighting

- Use #753632 for the factory right-hand theme gradient upper endpoint and release/download badge; retain the darker gradient endpoint, other palette roles and saved custom themes. Preserve the updated Artvera credits. Keep unassigned and released Kill ranges bright, dim effective assigned Kill ranges and their point highlights; keep bypass dimming, response calculation, monitoring, DSP and schema 20 unchanged. Resources excluded; Windows build and host visuals pending.

## v1.23.10 — Graph monitoring shortcuts

- When the toolbar headphones are lit, middle-click any created EQ point to toggle its band audition directly without opening its editor. When unlit, middle-click retains normal point bypass. Switching Monitoring Mode off clears all auditions without modifying bypass states. Keep individual headphone buttons and context menu Solo. Update help and user guide; no changes to DSP, geometry, parameter IDs or schema 20. Windows build and host interaction verification pending. Resources excluded.

## v1.23.9 — Slope-aware band monitoring

- Pass the effective conventional SLOPE into the existing headphone audition path and its response overlay. Replace the single fixed-order audition section with the slope-capable band-pass engine. Preserve default audition, Kill monitoring, normal EQ DSP, routing, latch and schema 20.

## v1.23.8 — Progressive variable slope DSP

- Replace stationary adjacent-order complex-output blending with a single minimum-phase cascade. Use power-domain factorisation and smoothly introduced pole/zero pairs; preserve the filter pivot, shelf gain, band centre and cut Q response. Use symmetric band-prototype transformations to sharpen both skirts. Keep the original 12 dB/oct sound, existing SLOPE knob and all parameter/target IDs, graph and popup geometry, Kill DSP and schema 20. Temporary high-order parameter transitions retain their 20 ms whole-filter crossfades; fractional slopes remain nominal, and high-Q resonance can ring. Standalone default, response, stability, high-Q audio and modulation checks passed. Windows build, host listening/UI and CPU measurement pending. Resources excluded.

## v1.23.7 — Continuous variable EQ slopes

- Add a 6–96 dB/oct nominal continuous SLOPE knob to every conventional filter, including Bell, Shelf, Notch, Band Pass and Tilt. Keep the original 12 setting and independent DYN shortcut. Use higher-order stable SOS designs, adjacent-order response blending and whole-filter 20 ms crossfades for moving high-order paths; preserve Kill Soft/Sharp/Max. Add 16 sequencer slope targets (128–143), live graph transfer and animated knob indication, MIDI/automation support and deletion cleanup. Widen only the floating conventional point editor. Schema 20; factory presets regenerate if absent. Standalone default regression, response and rapid-change tests passed; Windows build, host listening/UI and CPU measurement pending. Resources excluded.

## v1.23.6 — Point interactions and captions

- Separate left-click point editing, right-click context menu and middle-click bypass. Keep the popup closed after context-menu Dynamic EQ changes. Stop unhandled wheel events from the point editor reaching the graph and selecting or editing a point underneath. Retain normal knob and ComboBox scrolling. Rename Kill Unassign to Clear and use ST/LT/RT/MD/SD channel captions. Match Dynamic EQ context eligibility to the existing gain-based DSP. No DSP, layout, parameter IDs or schema 19 changes. Windows build and host checks pending. Resources excluded.

## v1.23.5 — Point dynamics shortcut and toolbar alignment

- Move AMOUNT up 3 px and AGC down 3 px, with the readout fitted between them. Move the four-arrow Move All toggle immediately left of Monitor Latch. Add a compact DYN OFF / DYN INT / DYN EXT button to the existing gain-capable point panel, reusing the two existing Dynamic and External parameters and retaining the context menu. No DSP, parameter IDs, schema 19 or graph-size changes. Windows build and host GUI checks pending. Resources excluded.

## v1.23.4 — Graph-first performance controls

- Remove global SHIFT and both graph faders. Keep LOW/HIGH sequencing; convert AMOUNT to a bipolar -100–100% sidebar rotary with original gain at 100%. Add shared-limit group dragging via the Move All toolbar toggle. Compact K1–K7 to 26 px, retain :: markers and assignment captions. Restore original plot top inset, add 50 px to the graph and editor height, resize browser and move lower controls/sequencer without changing sequencer height. Add temporary Monitor Latch and parallel multi-point audition with per-point overlays, 20 ms fades and level normalization. Combined A/B Morph is not implemented in this update. Schema 19; no migration. Resources excluded. Windows build, host GUI, listening and CPU checks pending.

## v1.23.3 — Global EQ shaping and Kill boundary modulation

- Add saved, automatable and sequencer-assignable SHIFT (-12 to 12 semitones) and AMOUNT (0–100%). Shift the effective frequencies without changing stored points; preserve Kill range width at limits. Scale gain and maximum dynamic range independently of MIX and fixed rejection shapes. Add LOW/HIGH drag targets for all 16 Kill points, live response/monitoring and target cleanup on point deletion. Append 34 targets, retain existing choice IDs and exclusive ownership. Schema 18; no legacy migration. Add compact controls above the graph, reduce plot height by 8 px, preserve other geometry and DSP algorithms. Standalone transform, target ownership, neutral audio and moving Kill/monitor finite-sample checks passed. Windows VST3 build, DAW UI/listening and CPU measurement pending. Resources excluded.

## v1.23.2 — User guide, visible Kill controls and INIT preset

- Rewrite README as a task-based user guide with navigation, short sections, reference tables and explanatory diagrams. Keep development history in Changelog.md. Keep all seven Kill switches, the Kill M/T LED and INV visible and functional in the preset browser, including live state refresh and momentary release recovery. Generate `Presets/Default/INIT.prismpreset` from current constructor defaults if absent; preserve user files, existing Kill EQ presets, parameter IDs, DSP and schema 17. Windows build and host checks pending. Resources excluded.

## v1.23.1 — Matching Kill mode LED

- Share the INV mode LED renderer with the global Kill M/T control: centred 14 px LED with M/T inside, unlit/lit respectively. Preserve all header bounds, modes, processing and schema 17. Static renderer, geometry and archive comparison checks passed; Windows build and host visuals pending. Resources excluded.

## v1.23.0 — Kill Invert performance control

- Add compact SEQ-sized INV button with embedded independent M/T LED and sequencer drag handle. Invert the effective assigned Kill states after individual modulation; preserve base states and patterns. Add saved, automatable, MIDI-learnable invert state and mode; append target choice 94. Default momentary, off. Preserve existing DSP, monitoring, and Kill modes. Shift Kill header left 51 px and reduce logo maximum width by 51 px to fit. Schema 17; no migration. Resources excluded. Standalone C++17 inversion logic: 71,496 cases passed; static target, geometry and wiring checks passed. Windows build and host checks pending.

## v1.22.22 — Kill point band monitoring

- Enable existing headphones and Solo band menu for Kill points. Audition the LOW–HIGH passband with matching Soft/Sharp/Max elliptic prototypes, cached double-precision sections and 20 ms crossfades; show the actual audition response and preserve channel modes, endpoint extension and normal point solo. Place the audition after all EQ/Kill range processing and full-range mute, retaining normal processing states and MIX/OUT/Gate/bypass. No new parameters, reported latency or preset schema changes (16). Standalone C++17 tests passed 12,120 checks across four sample rates, all five layouts and three slopes; ordinary solo and range rejection produced identical sample hashes against v1.22.21. Windows VST3 build, host GUI/listening and CPU checks pending. Resources excluded.

## v1.22.21 — Kill point wheel width

- Scroll up narrows Kill point LOW/HIGH around the geometric centre, down widens; Shift gives one-fifth movement. Clamp at the frequency limits and preserve crossed endpoint ordering. Selected Kill points adjust together; ordinary EQ Q, horizontal drag and independent endpoint knobs remain unchanged. No width menu or new parameter. Rename Wide to Soft (same slope index and DSP). Update graph help, README and AGENTS.md. Standalone C++17 width tests passed 20,000 random cases and seven explicit checks. Preset schema 16 unchanged. Windows build and host GUI verification pending. Resources excluded.

## v1.22.20 — Kill preset installer warning fix

- Explicitly convert the integer Kill assignment ID to float when writing factory preset parameters, resolving MSVC C4244 at PluginProcessor.cpp:481. Assignment values, preset schema 16, DSP and GUI are unchanged. Standalone conversion check and archive comparison passed; Windows build pending. Resources excluded.

## v1.22.19 — Kill EQ preset folder

- Rename the factory Kill Points preset folder to Kill EQ. Existing presets and schema 16 are unchanged; rename an existing Kill Points folder manually before launching to avoid duplicate factory presets. No automatic migration or file deletion. Resources excluded.

## v1.22.18 — Visible Kill range points
- Add ninth filter type Kill with LOW/HIGH boundaries, Wide/Sharp/Max slope, numbered graph range and existing switch assignments. Replace hidden crossover assignments with actual point-based 3–7 band presets in `Presets/Kill Points`, leaving old files untouched. Preserve the eight original EQ types and their notch Kill override, seven Kill switch IDs, momentary/toggle, MIDI Learn, automation and sequencer routing. Range boundaries and slope saved, automatable and MIDI-learnable; no new direct sequencer destinations. Band solo, dynamics and signal-part weighting are unavailable for Kill ranges. Elliptic SOS target 112 dB rejection with whole-path 20 ms ramps, no new reported latency, exact ramped mute for full stereo/effective-mono coverage, and idle paths skipped. Sharp causal filters ring and take time to settle; graph shows the settled response. Schema 16, no migration. Standalone C++ tests: 300 measured tones across all five layouts and 44.1/48/96/192 kHz, worst settled rejection -111.871 dB; 992 coverage/mute cases, 768 extreme design cases, 2,400 changing-settings/channel cases and 20 full-layout exact mute/restorations. Windows build, host GUI/listening, preset installation and CPU measurement remain unverified. Resources excluded.

## v1.22.17 — Distinguish Point 5 and Kill band 5

- Change only the fifth point/band accent to orange (#F58E32) through the common point-colour function. This updates the associated Kill assignment, graph, keyboard and point controls without changing other point colours, Kill state colours, DSP, presets or state schema. Static source and ZIP checks passed; Windows build and host visual verification pending. Resources excluded.

## v1.22.16 — Seven Kill switches and full-spectrum presets

- Add Kill 7 with the same toggle/momentary, MIDI Learn, host automation and exclusive sequencer targeting as the existing switches; append target choice 93 without shifting other choices. Preserve 41 px buttons and 5 px gaps by moving the header group left 46 px and reducing the logo maximum width to 258 px.
- Add separate 3/4/5/6/7-band complementary Linkwitz–Riley crossover assignments, phase-compensated summation, 20 ms transitions, exact settled wet mute when all assigned bands are killed and transparent restoration when released. Preserve ordinary point-assigned notch DSP. Install five complete current-schema presets in the portable Kill folder without replacing existing files. Update combined response and right-click assignment menu. State schema 15; no migration. Standalone C++17 tests passed all 992 mask states across four sample rates, 3,808 measured response comparisons, 80 exact mute measurements and 992 exact restorations. Windows VST3 compilation, actual preset installation, GUI and listening checks pending. Resources excluded.

## v1.22.15 — Centre empty USER selector caption

- Align the empty USER placeholder to the selected-value label origin using a scoped graphics translation. Preserve native placeholder styling, selection behaviour, all control bounds, arrows, colours and audio processing. Update AGENTS.md. Static source and archive checks passed; Windows compilation and host visual verification pending. Resources excluded.

## v1.22.14 — Dropdown spacing and label refinements

- Move the compact ComboBox chevron 1 px left (centre 10 px from the right edge), preserving its size, stroke, 18 px text reservation and control bounds. Rename the Loop direction to Forward in the GUI and host parameter display without changing its index, menu item ID or timing. Remove the colour suffix from the three Sequencer Theme Editor titles only; preserve role keys and colours. Update AGENTS.md and README usage. Static source and ZIP integrity checks passed; Windows compilation and host visual verification pending. Resources excluded.

## v1.22.13 — Centred sequencer target dialogs

- Centre target-transfer confirmation and target notices on the full plugin editor after adding all buttons. Preserve existing modal lifecycle, transfer semantics and popup styling. No DSP, timing, assignment, preset/state or unrelated GUI changes. Static source and archive checks passed; Windows compilation and host visual verification pending. Resources excluded.

# Changelog

## v1.22.12 — Exclusive sequencer target ownership

- Each parameter can belong to one slot across SEQ 1/2/3, even if disabled. Cross-bank drops ask Keep or Move; transfers retain Depth, Phase and enabled state, check capacity and current ownership again at confirmation, and clear the source before setting the destination. Same-bank drops are no-ops; full destinations leave assignments intact. Randomisation excludes targets owned by other banks and draws without replacement. Reject invalid/duplicate assignments in preset and host-state restoration; no legacy migration. Assignment-choice IDs remain saved but are structural (not automatable or MIDI-learnable); other parameters retain existing automation and IDs. Single-owner realtime frame evaluation prevents conflicting modulation. Preserve Gate independence, all timing, GUI geometry, colours and unrelated DSP. Extracted C++17 processor-method tests with mock JUCE parameter and state interfaces passed 3,072 transfer cases, 10,000 randomisation cases and 1,139 invalid-state cases per project. Windows build and host testing pending. Resources excluded.

## v1.22.11 — Unified sequencer playhead display timing

- Calculate SEQ 1/2/3 and Gate playhead markers using the final sample of the audio block and publish them together in the existing atomic snapshot. Each bank retains its own timing settings; Gate remains independent and shares SEQ 1 timing. Preserve block-rate modulation evaluation, sample-level gating, HOST SYNC, all layout, colours, parameter IDs and state formats. Extracted C++17 tests passed 8,064 four-marker boundary blocks, 1,536 routing/power cases, 256 host-synced 1/16 versus 1/16T and 31 versus 32 range changes followed by resynchronisation, and 1,185,921 packed marker combinations per project. Windows compilation and host visual verification pending. Resources excluded.

## v1.22.10 — Restore original Gate control colours

- Limit the live Sequencer 1 accent to Gate step cells only. Restore the original SHORT/LONG rotary indicators, GATE adjustment arrows and Gate Mode radio LED colour rendering. Keep the unified disabled text shade, shared timing enablement, independent Gate, all geometry and processing unchanged. No separate Gate step swatch is needed because the cells follow Sequencer 1. Static source comparison and ZIP checks passed; Windows build and host visual verification pending. Resources excluded.

## v1.22.9 — Uniform sequencer dimming and SEQ 1 Gate colour

- Use one theme-derived disabled text shade for all dimmed sequencer headings, values and step numbers, independently of geometry dimming. Include the master SEQ switch in bank control enablement. SEQ 1 timing controls are active if either its modulation or independent Gate is active; SEQ 2/3 timing follows its own bank.
- Gate cells, SHORT/LONG indicators, Gate arrows and routing selection use the live SEQ 1 colour. Remove the redundant Gate colour swatch; existing extra theme attributes are ignored by the existing reader. Preserve the fixed polarity LED, all layout, Gate editability, routing, audio DSP, parameter IDs and host/preset schemas. Extracted C++17 control-enablement tests passed 768 state/transition cases per project; static source, geometry, MIDI ID and archive checks passed. Windows build and host visual verification pending. Resources excluded.

## v1.22.8 — Fixed polarity LED alignment

- Keep the LED and caption origin fixed in every polarity mode using the centred UNIPOLAR + layout as the reference. Shorter captions remain left-aligned beside the LED. Preserve the existing 8 px LED, hit test, ATT/REL geometry and all processing. Static source and geometry checks passed; Windows build and host visual verification pending. Resources excluded.

## v1.22.7 — Polarity control alignment

- Centre the full polarity LED and caption over the ATT/REL rotary pair in all three modes using the existing measured-width rendering and hit test. Preserve the 8 px LED, font, vertical position, knob geometry and all processing. Static geometry and source checks passed; Windows build and host visual verification pending. Resources excluded.

## v1.22.6 — Gate control dimming and synchronized markers

- Dim GATE nudge arrows/caption and SHORT/LONG knobs/labels to 48% only in Gate OFF; retain editing, automation, MIDI Learn and fully visible routing radios independently of modulation power.
- Align SEQ 1 and Gate display positions to the final sample of each audio block, publishing all marker indices in one atomic snapshot read once per grid paint. Preserve other banks' timing, modulation evaluation, per-sample Gate processing, routing, layout and parameter IDs. Extracted C++17 timing and marker tests passed: 1,536 routing/power/direction/sample-rate cases, 8,064 boundary blocks, and 1,185,921 packed marker combinations. Source and archive checks passed. Windows build and host visual verification pending. Resources excluded.

## v1.22.5 — Independent Gate sequencer

- Gate Mode alone enables INPUT, EFFECT or OUTPUT gating; the SEQ master and all three bank LEDs affect modulation only. Keep SEQ 1 timing available with its modulation off, including MIDI-triggered ONCE and existing host sync. Skip disabled modulation calculations and Gate pattern processing when OFF.
- Gate row dims only in OFF and has an independent active-step highlight. SEQ 1 timing controls stay editable. Preserve routing, parameter IDs, GUI geometry, effect DSP and all file schemas. Resources excluded. Windows build and host listening/GUI verification pending.

## v1.22.4 — Sequencer layout and inactive step dimming

- Translate the upper modulation controls and their headings/help bounds 36 px left, keeping their dimensions and relative spacing. Keep Gate knobs/mode, step grid, targets and lower controls fixed. Lower the three 8 px bank power LEDs by 1 px.
- Restore 48% inactive modulation-grid opacity, independent of shared Gate opacity (driven by SEQ 1, master and Gate Mode; OFF always dims the row). Suppress stale active-step highlights while disabled; retain existing step editing and all DSP/parameter/theme schemas. Source and static layout checks only; Windows host verification pending. Resources excluded.

## v1.22.3 — Vertical sequencer bank selectors

- Stack SEQ 1/2/3 selectors vertically with 10.5 px bold captions matching knob headers. Replace the selected-bank ON control with three independent unlabelled 8 px green power LEDs to the left of the radio options. Separate circular hit areas and MIDI Learn targets; each is bound to its existing bank enable parameter.
- Preserve all other layout, sequencer algorithms, gate behaviour, parameter and theme schemas. Source and geometry checks only; Windows compilation and actual host interaction remain unverified. Resources excluded.

## v1.22.2 — Three sequencers and global colours

- Add three independent modulation banks, shared SEQ 1 gate, per-target phase, Sine defaults, ATT/REL captions, and four global theme colours. Preserve the 554 px step grid and 138 px target area. Remove preset HSL controls and lock.
- Expanded parameter and colour schemas; older development presets, states and themes are not migrated. See AGENTS.md for the shared standard. Full Windows compilation and host verification pending.

## v1.22.1 — Per-target phase

- Add a matching 16 px right-hand Phase dial to each target row; the left dial remains Depth. Phase is 0–360 degrees (zero/full turn equivalent), independently saved and automatable with MIDI Learn, Init/saved resets and Shift fine control. Sample each assigned target at its phase-shifted position in the shared sequence; self-modulated sequencer controls use the previous block’s target-specific sample. Preserve the original evaluation at 0 degrees, shared gate clock, direction, and attack/release. Once never wraps or retriggers.
- Widen TARGETS by 20 px (118 to 138 px), shift the entire 554 px grid 16 px left, and reduce the grid/targets gap from 10 to 6 px. Keep every step width and target text width; compact the left-hand controls. Upper sequencer and GUI dimensions unchanged.
- State schema 13; earlier development presets/states are not migrated. User sequence step/gate files retain their current format. Reset phase on new assignment or explicit point deletion.
- Standalone C++17 sequencer-header tests with minimal JUCE utility stubs: 186,000 exact zero/full-turn comparisons, 93,000 phase-offset comparisons, 11,296 one-shot end holds, 32 quadrature sine samples, 16 distinct phase IDs; ASan/UBSan passed. Source/geometry/archive checks passed. Full Windows build, host interactions, listening and CPU measurements remain unverified. Resources excluded.

## v1.22.0 — Transient and sustain EQ

- Begin the requested v1.22.0 version series; future updates increment the final component. Preserve previous version history.
- Allow manual point popup dragging across the entire EQ panel (818 × 220 logical pixels), including graph margins, keyboard and bottom labels. Automatic placement remains above the keyboard; popup dimensions and controls unchanged.
- Add saved, automatable per-point Signal part choice: All, Transient, Sustain. All preserves the original processing exactly. A frequency-selective, channel-aware pre-EQ detector compares fast and slow envelopes and applies complementary smoothed weights to the filter's wet-minus-dry correction. No look-ahead or extra latency; this is adaptive EQ, not exact source separation. All eight shapes work with the existing sequencer, Dynamic EQ and sidechain; transient detection always uses main input. Kill smoothly overrides weighting, and point bypass takes precedence. Graph renders the approximate frozen-weight complex transfer, with static handles. New detectors sleep in All mode after transitions. State schema 12, no migration of development states.
- Standalone validation: 819,200 sample-exact stereo pairs in All mode against v0.1.21, 2,910,750 complementary samples, 75 attack/sustain cases, 128,000 randomized transition samples, ASan/UBSan pass. 180,000 weighted response checks and 42,804 simulated popup geometry checks; source and archive integrity checks. Windows VST3 build, actual host rendering, listening and CPU measurement remain unverified. Resources excluded.

## v0.1.21 — External sidechain and compact point controls

- Reduce standard/Tilt popup widths from 244/308 to 234/295 px. Reduce main rotary column pitch from 64 to 61 px and dynamic pitch from 58 to 55 px; preserve control heights and rotary diameter. Retain full dropdown widths; reflow the title/header. Default popup placement remains above the keyboard, while manual placement may extend over it. Remove the duplicate AGC abbreviation from the full-name tooltip.
- Add an optional disabled-by-default mono/stereo Sidechain input bus and per-point saved, automatable Internal/External detector choice via the point menu. Keep main input/output channel counts separate from the sidechain, including host bypass and spectrum taps; do not clear or mix input-only channels. Silent/disabled sidechain supplies silence, not a main-input fallback. Source changes reset detector history. State schema 11; no development-state migration.
- Standalone validation: 409,600 sample-exact internal detector stereo pairs, 105 detector source/routing/release cases across 8–192 kHz, ASan/UBSan pass. Static geometry and unchanged-source checks pass. Windows VST3 build, actual host bus negotiation/routing, GUI text fit, listening and CPU measurement pending. Resources excluded.

## v0.1.20 — Independent moving Tilt orientation

- Preserve the original GAIN label, parameter and exact two-section shelf path at TILT 100%. New independent orientation -100% to 100%, moving two opposite fixed-gain regions across one another via paired shelves; the combined response cancels at overlap. No orientation-dependent scaling of GAIN.
- Tilt-only fourth rotary and draggable heading; popup width 308 px only for Tilt. Saved, automatable, MIDI Learn and 16 additional independent sequencer destinations; original target choices unchanged. Dynamic gain and channel modes pass orientation through to the shared graph/audio design. Kill override and point deletion/reset integrated. State schema 10.
- Standalone validation: 6,160 filter design/stability cases, 286,720 stereo pairs identical to original Tilt at 100%, 84 measured responses, 640,000 dynamic sweep pairs, 614,400 extreme transition pairs (finite, high peaks possible), ASan/UBSan on design/default/sweep tests. Windows build, host visuals, listening and CPU measurements pending. Resources excluded.

## v0.1.19 — Restore original Tilt controls

- Revert the v0.1.18 contextual TILT label/help change. Restore the original GAIN label and behaviour from v0.1.17. The original opposing-shelf Tilt DSP is unchanged. Independent moving peak/dip orientation remains a design proposal, not implemented in this build.
- No parameter, preset, sequencer or layout changes. Resources excluded. Windows build and host verification pending.

## v0.1.17 — Connected modulation guides

- Replace separate sequencer and Dynamic EQ indicators with one straight line from the base handle to the fully effective frequency and gain, using the same clamped dynamic gain as the response curve. Keep the numbered handle and hit testing fixed; Q-only changes do not move the handle.
- Always draw displacement guides, independent of saved graph visibility; remove the obsolete optional guide menu item. Other graph display flags remain independent. No DSP, parameters, sequencer or layout changes. Resources excluded; Windows build and host visuals require verification.

## v0.1.16 — Fixed EQ handles and master layout

- Restore exact Template MIX/OUT and padlock geometry; place AGC beneath OUT and its live correction readout below AGC.
- Keep numbered EQ handles, hit testing and popup placement at base frequency/gain during sequencer modulation. Effective FREQ/GAIN/Q continue driving response curves, keyboard and solo visuals, including during direct edits. Modulation displacement lines and small endpoint dots are enabled by default; existing saved visibility preferences are retained. Dynamic EQ guide begins at the effective sequenced position.
- Rename AGC gain limit locals to avoid MSVC C4459 shadowing; arithmetic and all audio processing unchanged. Parameter and preset schema unchanged; Resources excluded. Windows host build and visuals require verification.

## v0.1.15 — Automatic gain compensation

- Optional AGC button above MIX and live correction beneath OUT. Stereo-linked wet/input RMS matching with 100 ms windows, 400 ms power averaging, 750 ms gain smoothing and ±12 dB limits; hold during Kill/solo, ignore attenuated input-gate samples, hold during quiet input or near-zero wet output. Apply before solo/MIX/OUT, retain filter algorithms and sequencer. Off by default; 20 ms return to unity on disable; reset estimates on prepare/bypass/state replacement. No audio-thread allocations.
- Saved automatable parameter, MIDI Learn; schema 9, no migration of development presets/states. No graph or control geometry changes apart from AGC controls. Resources excluded.
- Standalone C++17 tests at 8/44.1/48/96/192 kHz: 90 gain ratio cases, 270 hold checks, 25 measured Bell cases, 163,840 sample-exact disabled stereo pairs, five block partition tests and linked stereo test; strict compiler warnings and ASan/UBSan passed. Windows JUCE build, host listening/GUI and CPU measurements unverified.

## v0.1.14 — Dynamic EQ

- Independent optional Dynamic EQ for Bell, Low Shelf, High Shelf and Tilt; pre-EQ frequency-selective peak detector follows point frequency, Q and channel mode. Signed gain range above threshold, attack/release, 32-sample control updates and existing EQ smoothing. Kill/bypass override dynamics; inactive detectors sleep.
- Right-click point to toggle Dynamic EQ; contextual second knob row, same width, 138 px height only for dynamic points. Curve and coloured gain-target guide update without moving the base point. Saved and automatable controls, MIDI Learn for four rotaries; existing sequencer destinations unchanged.
- Schema 8, no development migration. Standalone test: 204,800 exact static stereo sample pairs, 52 dynamic response/selectivity/release cases, 409,600 finite transition pairs; ASan/UBSan passed. Windows host build, GUI, listening and CPU unverified. Resources excluded.

## v0.1.13 — Momentary/Toggle Kill, multi-point editing and spectrum freeze

- Trigger assigned Kill switches on mouse-down; global 8 px M/T LED to the left of Kill 1 selects temporary mouse-held Momentary or latched Toggle (default). Keep the six 41 × 26 px switches, 5 px gaps and shared preset positions; reserve 304 px for logo instead of 320 px. Entering M clears latched states. Held state is transient, lock-free, cleared on mouse-up/hide/close/state restore and checked for lost releases. Existing MIDI, automation, sequencer targets and binary modulation math retained. Save mode in DAW state only.
- Remove Delete point from graph context menu; retain popup bin. Ctrl-click toggles selection; group FREQ/GAIN drag and proportional Q wheel use shared movement limits, existing parameter gestures and Shift fine adjustment. Keep point popup editing individual.
- Freeze spectrum from graph/point menu, with FROZEN legend; hold last analysis, disable capture and FFT until released, restart fresh. No audio freeze or EQ filter changes.
- Parameter/preset schema unchanged. Standalone tests and static checks; Windows compilation, host interaction and CPU measurements unverified. Resources excluded.

## v0.1.12 — Rotary hit areas, movable point popup and graph visibility

- Use shared painted-ring geometry for native rotary hit tests and MIDI Learn outlines. Preserve typed readouts, native gestures, fine adjustment and resets; leave linear sliders unchanged. The sequencer target-depth circle excludes its unpainted corners.
- Drag the POINT title to move the contextual popup within the graph above the keyboard; retain its manual position while the same selection remains open, reset on selection change/close. No popup dimensions or graph layout changes.
- Add ten independent graph display options and reset in the graph/point context menus. Existing visible layers default on; optional modulation position guides default off. Save visibility in DAW instance state only. Disable spectrum capture and FFT when both traces are hidden; skip response cache rebuilding while both curve layers are hidden. No DSP, parameter schema or preset changes.
- Static source, geometry and archive checks. Windows JUCE compilation, host mouse behaviour, state persistence and CPU measurements remain unverified. Resources excluded.

## v0.1.11 — Solo region overlay and warning fix

- Rename the local channel captions array to avoid MSVC C4458 member shadowing in PrismEQPointPanel.h (reported by both translation units).
- Draw a translucent point-coloured solo response and outline using the existing unity-peak band-pass design and effective FREQ/Q. Include the exact centre in the sampled response; clip the graph, keep normal EQ curves and keyboard visible, and cache the overlay separately from spectrum repaints. No overlay when solo is inactive or when auditioning Side in mono.
- No DSP, parameter schema, sequencer or layout changes. Standalone response and source checks; Windows build and host appearance remain unverified. Resources excluded.

## v0.1.10 — Compact popup, band solo and note snapping

- Restore 244 × 80 px popup, replace channel dropdown with 18 × 18 px ST/L/R/M/S button at lower left, move red bin to lower right aligned with close, and add a headphones solo button below close. All six icon buttons retain 4 px edge insets and matching size. Knob height, rotary diameter, graph, keyboard and header dimensions unchanged; narrower knob bounds/readouts fit the compact layout. Channel menu uses existing parameter IDs, sorted choices, automation gestures and MIDI Learn.
- Add a temporary unity-peak band-pass audition branch using the same stable SVF design and effective FREQ/Q, following the selected channel mode and sequencer modulation. Normal EQ continues uninterrupted; 20 ms crossfade, no allocations, filter sleeps when inactive. Audition is cleared on point selection change, popup dismissal/deletion, editor hiding/closure or state/preset load. MIX/OUT, gating and bypass still apply. Graph retains normal target curves with a SOLO P# indicator. No saved solo parameter.
- Optional Snap to Note in graph/point context menus, nearest equal-tempered note within the available range, on point creation and horizontal graph dragging only. Off by default; live-instance setting only. No quantisation of direct knobs, automation or sequencer. No parameter or preset schema changes.
- Standalone C++17 ASan/UBSan tests passed 640,000 idle-solo sample-exact comparisons, 180 measured audition responses (max error 0.000014 dB), 50 mono/stereo routing cases, 100 exact post-release samples, 1,280,000 random transition samples and 100,005 note snap checks at 8/44.1/48/96/192 kHz. Static layout and archive checks; Windows JUCE compilation, host visuals/listening and measured CPU remain unverified. Resources excluded.

## v0.1.9 — Bottom-aligned popup and channel modes

- Anchor point popup 4 px above the keyboard, with its previous point-relative horizontal placement and dismissal/drag behaviour. Add a shared-style channel dropdown; widen the popup from 244 to 316 px, retain 80 px height, icon dimensions and knob drawing size. Graph, keyboard, header and sequencer geometry unchanged.
- Each point has a saved, host-automatable and MIDI Learn Stereo/Left/Right/Mid/Side choice (default Stereo). Clear its MIDI mapping on deletion and reset the mode on point creation. All filter types, slopes, Kill and sequenced FREQ/GAIN/Q follow that routing. Mono: all modes except Side operate on the available channel; Side has no effect. State schema 7; no old development-state migration. Existing sequencer destinations unchanged.
- Keep the existing filter core unchanged; route in L/R or M/S bases using 20 ms mode crossfades, no audio-thread allocation, and reset the unused basis after its route fades. All-Stereo processing retains the original direct path. For selective filters, show labelled L/R and/or M/S combined power-response traces from a complex 2 x 2 cascade transfer, accounting for phase and order. All-Stereo response rendering remains as before.
- Standalone C++17 ASan/UBSan tests: 640,000 sample-exact Stereo comparisons against v0.1.8, 102,400 mono comparisons, 163,840 unaffected-channel/component checks, 400 measured mixed-mode cascade responses (maximum error below 0.000001 dB), and 640,000 finite random transition samples at 8/44.1/48/96/192 kHz. Static popup geometry and ZIP checks; actual Windows JUCE compilation, host visuals/listening and CPU measurements remain unverified. Resources excluded.

## v0.1.8 — Taller EQ and compact dropdowns

- Match the point type and slope arrows to the existing yellow/theme indicator colour without changing their background or outline. Use a shared 18 px right-hand arrow reservation and reduced text insets for all five compact dropdowns, retaining native menu behaviour and existing closed-box font sizing. Widen the popup and type box by 8 px to accommodate longer filter names, retaining slope width and all knob sizes.
- Increase the main surround and graph height by 50 px; graph panel 818 × 220, actual plot 766 × 190. Maintain the 30 px piano keyboard, equal 26 px side margins, unchanged header/Kill controls and sequencer internal geometry. Expanded/collapsed heights 580/326; centre the MIX/OUT controls in their taller panel; extend the preset browser and move the footer and sequencer down by 50 px. Artwork/gradient span 910 × 520; retain local Resources.
- Extend gain-capable point parameter range, graph scale, filter-design clamps and modulation mapping to ±36 dB with unchanged 0.01 dB increment. State schema 6; no migration of earlier development state. Master OUT, filter algorithms, filter types/slopes and sequencer implementation unchanged. Extreme overlapping boosts can produce very high output levels.
- Standalone C++17 ASan/UBSan tests passed 20,000 design/pole checks (12,000 exact comparisons at old gain settings), 160 measured audio/curve cases (maximum error below 0.00005 dB) and 640,000 randomized transition samples at 8/44.1/48/96/192 kHz. Static geometry and ZIP checks; Windows JUCE build and host visual/audio checks remain unverified.

## v0.1.7 — Filter types, slopes and popup alignment

- Six 41 × 26 px top-bar Kill switches with exact 5 px gaps; retain the 320 px logo reservation, preset layout and full EQ plot. Box the 8 px point LED in the same 18 × 18 px button as close/delete, with a consistent 4 px outer inset; add the K assignment button 4 px below the LED. Full boxed LED hit area and MIDI outline. Retain popup size, knob geometry and keyboard.
- Add Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass and Tilt to Bell. Cut slopes 6/12/24/36/48 dB/octave. Type and slope are independent saved, host-automatable and MIDI Learn parameters; stable menu IDs and existing shared wheel stepping. Gain disabled for non-gain filters; Q disabled for first-order cuts unless killed. New point defaults remain Bell, slope 12. State schema 5; no old development migration. Existing sequencer targets unchanged.
- Use common filter design for graph and audio; new types use topology-preserving state-variable realization and cascaded sections with 20 ms smoothing. Legacy Bell/Notch Kill path retained for Bell points; Kill overrides any type and restores its original settings on release. Inactive sections sleep.
- Standalone C++17 tests passed 15,000 filter-design/pole and transfer-reconstruction cases, 200 measured audio-vs-curve cases, 655,360 exact legacy Bell/Kill samples and 1,280,000 randomised transition samples at 8/44.1/48/96/192 kHz, including ASan/UBSan. Actual Windows JUCE compilation, GUI, listening and CPU measurements remain unverified. Resources excluded.

## v0.1.6 — Top-bar Kill layout and spectrum theme colours

- Move all six Kill switches into the top bar with compact 43 × 26 px two-line buttons and the existing :: drag handle. Reserve 320 × 43 px for logo artwork; retain fitted hit bounds and shared preset/header positions. Hide switches in preset-browser mode. Restore the original 12 px plot top margin (18 px regained) and use equal 26 px plot side margins. Keep popup clear of the legend and keyboard.
- Add independent EQ spectrum IN and EQ spectrum OUT theme roles, with previous factory trace colours retained. Apply to legends, fills and strokes directly; keep axis text independent. Theme format now requires 42 roles, without old development-theme migration. No parameter or sound-preset schema changes.
- DSP, processor, sequencer, analyser engine and point controls unchanged. Static layout/wiring and archive checks; Windows compilation and actual host appearance remain unverified. Resources excluded.

## v0.1.5 — Assignable Kill switches and popup refinements

- Separate 18 × 18 grey close X and red delete-bin button at the lower left; 8 px plain status LED with matching circular hit/MIDI outline. Retain knob size and draggable labels. Widen popup by 22 px for the bin gutter.
- Six saved and automatable Kill switch/point assignment pairs; assign from point or switch menu, toggle manually, MIDI Learn or drag the adjacent :: to the sequencer. Six new destinations (64 total, still 16 concurrent). Deletion unassigns the point; independent switch routing remains reusable. State schema 4; no development-state migration.
- Dedicated second-order notch replaces the selected bell while Kill is active, including zero-gain points. Uses effective frequency and Q, existing 20 ms transitions, and no additional per-sample filter or audio-thread allocation. Bypass takes precedence. Duplicate assignments OR together. Normal bell coefficient implementation unchanged. Graph caches effective notch/combined response including narrow notch centres. Allocate top row inside existing graph; plot top moves from y=12 to y=30, keyboard/bottom edge and main panel dimensions unchanged.
- Standalone C++17 tests passed 175 notch response/stability cases, 60 measured bell/notch/restore/bypass segments, 384,000 exact unchanged normal samples, 1,280,000 randomized transition samples, 1,444 assignment and 808 binary modulation cases at 8/44.1/48/96/192 kHz, including ASan/UBSan. Windows JUCE build, in-host listening, visual and CPU checks remain unverified. Resources excluded.

## v0.1.4 — Input and output spectrum analysers

- Add paired input/output spectrum taps before and after the existing audio processing, including native host bypass callbacks when supplied. Preserve the entire EQ, MIX/OUT, gating, MIDI capture and sequencer arithmetic. Use a preallocated lock-free single-producer/single-consumer block ring; skip capture when the graph is not showing. Dropped blocks and stream/session changes invalidate discontinuous or stale FFT history.
- Editor-only adaptive 8192/16384/32768-sample Hann FFTs, stereo mean power without phase cancellation, calibrated bin-centred sine amplitude, peak-preserving logarithmic display and falling release. IN uses the shared control-label colour; OUT uses the effect accent. Independent right-hand dBFS labels; EQ gain axis, keyboard, points and popup geometry unchanged. Fade when processing stops.
- Cache EQ response paths, rebuilding only for changed point snapshots, sample rate or graph geometry. Retain state schema 3 and the existing 40 theme roles; no new dependencies. Graph visibility choices are deferred to their planned stage.
- Standalone C++17 harness passed 120 tone/EQ amplitude cases at 8/44.1/48/96/192 kHz, mono and opposite-phase stereo, overflow/gap/session/idle/silence/nonfinite checks and concurrent coherent frame publication (over 2 million frames in the ASan/UBSan run). Windows JUCE compilation, actual host rendering and CPU profiling remain unverified. Resources excluded.

## v0.1.3 — Compact popup, piano keyboard and point modulation

- Match sequencer rotary drawing size and retain a wider value readout; reduce popup to 214 × 80 px. Replace DELETE with an 18 × 18 red X. Reuse the shared draggable heading renderer and drag payload for :: FREQ, :: GAIN and :: Q.
- Add 48 independent point-specific sequencer destinations, retaining 16 simultaneous slots and existing shared destinations. Modulate block-rate point values non-destructively through the existing sequencer mapping and 20 ms EQ coefficient/enable ramps. Clear point assignments on explicit deletion. State schema 3; no development-state migration.
- Add 30 px dimmed equal-tempered keyboard embedded in the graph, with per-point colour, selected/bypassed intensities, shared-note highlights and block-rate modulated frequency tracking. Keep original graph bounds and coordinate mapping. The graph shows modulated target responses rather than instantaneous ramped coefficients.
- Bell coefficient/filter implementation, shared rotary interactions, sequence evaluation and Resources unchanged. Standalone C++17 harness using the production keyboard helper, target table, extracted modulation method and EQ band implementation passed 100,001 keyboard alignment checks, 48 target identities, 43,632 modulation combinations, unassigned-target isolation and 204,800 finite modulated 16-band cascade samples at 44.1/48/96/192 kHz under ASan/UBSan. Static popup placement checks passed 108,288 positions. Windows JUCE build, visual and host checks pending.

## v0.1.2 — Floating point controls

- Add one reusable contextual panel with coloured point ID, BELL type readout, FREQ/GAIN/Q rotaries, power LED and DELETE. Select a point to display it; click elsewhere to dismiss. Hide during graph drags and reposition on release, with stable controls during knob edits.
- Bind the panel directly to the selected point's existing parameters; retain host gestures, typed values, shared Shift precision and saved/factory reset behaviour. Bipolar gain arc originates at zero; no positive sign in readouts.
- MIDI Learn for selected point frequency, gain, Q and bypass; explicit deletion clears that slot's mappings. Resolve rotary/heading/value help through the owning control. Reuse the existing rotary interaction implementation without changing its behaviour.
- Processor, EQ DSP, sequencer and parameter schema unchanged. Other filter types, point sequencer assignments and keyboard remain deferred. Resources excluded.
- Static wiring, layout, baseline comparison and ZIP checks only; Windows JUCE build and host GUI/automation remain to be verified.

## v0.1.1 — Interactive core EQ

- Replace the inherited distortion and example panels with an 818 × 170 px EQ graph; preserve MIX/OUT panel and all shared header/sequencer geometry.
- 16 independent saved, host-automatable bell point slots: Created, Bypass, Frequency, Gain and Q. Double-click to create/reset, drag X/Y, wheel Q, Shift fine adjustment, middle-click bypass and right-click deletion/reset.
- Logarithmic frequency axis, individual coloured response curves and combined wet EQ curve using the same RBJ bell coefficient calculation as the processor.
- Double precision biquads, 20 ms coefficient and enable ramps, inactive/zero-gain band sleep, no audio-thread allocation; mono/stereo.
- Default MIX fully wet, OUT unity. Remove obsolete distortion target and renumber unreleased shared sequencer choices; schema 2 without foundation-state migration. Point-specific modulation and MIDI Learn GUI controls are deferred.
- Randomise existing point values and output; update theme role captions, build checks and documentation. Resources excluded.
- Standalone C++17 DSP checks at 44.1/48/96/192 kHz passed: 640 response/stability checks, measured boost/cut, neutral and bypass identity, channel isolation, 1.28 million randomized transition samples and a 16-band cascade. AddressSanitizer/UBSan passed. Windows JUCE compilation, actual host GUI, listening and CPU measurement remain unverified.

## v0.1.0 — Initial project foundation

- Forked the supplied Template v0.1.57 without changing inherited DSP, shared control behaviour, sequencer calculations or GUI layout.
- Independent Prism product/target, `sl23` manufacturer, `prsm` plugin code, `com.sl23.prism` bundle ID and VST3 Fx EQ category.
- Independent `PrismParameters` and `PrismSequence` tags, state schema 1, `.prismpreset` and `.prismseq` extensions, and `prism-sequencer-target:` drag prefix.
- Renamed internal classes, namespaces and effect-specific source filenames consistently.
- Portable `Prism_Data`, Prism build target and `dist/Prism.vst3` output.
- Initial placeholder PNG logo and JPEG background; future source ZIPs must exclude Resources.
- EQ engine, interactive graph, keyboard, spectrum and Kill switches are deferred to later stages.
