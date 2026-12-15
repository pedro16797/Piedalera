# Architecture

## Cores

```
 core 0, every 1 ms                      core 1, up to 60 fps
 read inputs, debounce                   take the UI snapshot
 octave buttons, config mode,     ──▶    draw the frame if it changed
 keyboard and chords                     send it by I2C DMA
 queue MIDI → UART TX interrupt          write settings to flash
                                         USB drive, polled every 1 ms
```

- Core 0 owns inputs, playing state and MIDI. Core 1 owns the display,
  flash writes and USB (TinyUSB, its interrupt on core 1), and never
  touches playing state.
- Core 0 publishes a small `ui_state_t` snapshot when it changes, and a copy
  of the settings when they need saving, both behind one hardware spinlock.
- The firmware runs from RAM (`copy_to_ram`), so erasing flash on core 1
  can't stall core 0. There is no stdio.

## Modules

Modules marked ✓ have no SDK dependencies and are built into the host tests;
the drawing modules also run in the display preview (`tools/preview`).

| Module          | Core | Host | Does |
|-----------------|------|------|------|
| `board.h`       | –    |      | Pin map, but for the pedals (`keys.pins`) |
| `input.c`       | 0    |      | GPIO setup, one read of all inputs, expression pedal ADC and probe |
| `debounce.c`    | 0    | ✓    | Per-input debounce |
| `midi.c`        | 0    |      | UART at 31250 baud, ring buffer drained by the TX interrupt |
| `power.c`       | 0    |      | 48 MHz system clock, dormant sleep, VSYS reading |
| `battery.c`     | –    | ✓    | Battery types and discharge curves |
| `expression.c`  | 0    | ✓    | Expression pedal smoothing, learnt travel, hysteresis, plug detection |
| `notes.c`       | 0    | ✓    | Note on/off with a count per note, power-up panic |
| `keyboard.c`    | 0    | ✓    | Normal, chord and scale mode, chord and mode tables |
| `octave.c`      | 0    | ✓    | Octave buttons, auto-repeat, both-buttons gesture |
| `config_mode.c` | 0    | ✓    | Config keys, auto-repeat, clamping, G' hold |
| `app.c`         | 0    | ✓    | Routes inputs, UI snapshot, save timing, pause while on USB |
| `settings.c`    | –    | ✓    | Settings table, parse, check and format |
| `storage.c`     | 0, 1 |      | Load at boot, save on core 1 |
| `gfx.c`         | 1    | ✓    | 1-bit framebuffer in SSD1305 layout, text, sprites |
| `widgets.c`     | 1    | ✓    | Keyboard strip, arcs, bars, hold border, 3×5 labels |
| `ui.c`          | 1    | ✓    | Screens drawn from a snapshot |
| `splash.c`      | 1    | ✓    | Start-up animation |
| `display.c`     | 1    |      | SSD1305 init and DMA frame transfer |
| `usb_disk.c`    | 1    | ✓    | FAT12 volume in RAM with `SETTINGS.TXT`, and reading it back |
| `usb.c`         | 1    |      | USB mass storage device, descriptors, edit checks |
| `main.c`        | 0, 1 |      | Start-up, core loops, hand-over |

## Behaviour

- **Timing:** 32-bit millisecond timestamps compared by unsigned
  difference, so wrap-around is harmless.
- **Notes:** each key remembers the notes it started, so octave or
  transpose changes never leave notes hanging. A note shared by two keys
  stops when both are released. Keys held through a mode change are ignored
  until pressed again.
- **Chord mode** is monophonic: a root pressed while a chord sounds is
  queued (latest wins) and starts in the scan the sounding root is
  released. Chord type and octave are read when the chord starts. Hold
  switches chords on press and ignores releases.
- **Scale mode** works the same, building each chord from the scale of the
  mode and tonic: a seventh on its notes, else a triad on the scale note of
  the same letter. The scale is spelt from the tonic's name (flats for
  black keys) and the pedal with the scale's sharps or flats; with
  neither, the note a semitone below is used. The first pedal after a mode
  key or a switch to scale mode sets the tonic, then plays.
- **H held** 1 s in chord or scale mode undoes the hold toggle of its press
  and switches between the two (`keys.alternative`), saved like the octave.
- **Octave buttons:** both together toggle chord or scale mode after
  `octave.delay_ms` and enter config mode after 1 s (undoing the toggle);
  the buttons are then ignored until both are released.
- **MIDI** never blocks. Note-offs are sent as note-on with velocity 0 to
  share running status; the status byte is repeated after 1 s of silence.
  Power-up and entering config mode send All Notes Off and All Sound Off.
- **Watchdog:** 3 s, fed by core 0 while core 1's loop count also moves, so
  a hang on either core resets the Pico. It stands still in deep sleep and
  is turned off before the USB flash reboot. After a watchdog reset the
  splash is skipped.
- **Config mode** clamps values and leaves when any other key is released.
  A function key's first press only shows its setting; on that setting's
  screen a press steps it, and holding steps it from the first repeat.
  On a setting's screen a G' tap, or 3 s untouched (the last second on the
  border), goes back to the map instead.
- **Holds:** while both octave buttons, H, G', or E and F are held towards
  their 1 s action, the snapshot carries the progress and core 1 inverts
  that share of the screen border, clockwise from the top middle.
- **USB flash mode:** G' shows `USB FLASH` and starts the border after
  200 ms, and saves the settings then; at 1 s core 0 waits for any further
  save and for the full-border frame, then calls `reset_usb_boot()`.
- **USB drive:** once a computer mounts it (not a charger, and not while
  suspended), core 0 silences the synth, ignores inputs but for both
  octave buttons held to USB flash mode (as G' in config mode), doesn't
  sleep and saves pending settings; core 1 then reads them back from flash into a
  64 KB FAT12 volume and reports the medium ready. 500 ms after the last
  write, or on eject, it finds `SETTINGS.TXT` through the root directory
  and FAT and checks every line; it is saved only if every line is valid
  and the settings differ from those stored, so a computer's own files and
  dates count for nothing. When the computer lets go, a saved edit restarts
  the Pico by the watchdog; otherwise playing resumes. The screen stays
  lit meanwhile. A UF2 block written to it shows `FIRMWARE`, pointing to
  USB flash mode. USB IDs are pid.codes test ones for now.
- **Saving** happens after config mode or 5 s after the last octave,
  chord or scale mode switch or pedal travel change, and only when the text differs from what is stored.
- **Transitions:** core 1 compares each snapshot with the previous one:
  a mode toggle or switch shows `CHORD`, `SCALE` or `NORMAL` large for 0.8 s, and a new
  octave or config value (not the expression pedal's) slides in over
  150 ms. Frames are sent every period while one runs, and once more when
  it ends.
- **Clock:** 48 MHz from the USB PLL; the system PLL stays off.
- **Deep sleep:** after `power.sleep_s` without input, core 0 writes any
  pending settings, asks core 1 to turn the display off and park, flushes
  MIDI, moves the clocks onto the crystal, stops the PLL and the ring
  oscillator and puts the crystal to sleep (dormant). The ring oscillator
  restarts on waking, as a watchdog reboot (USB flash mode) needs it. A
  press edge on any input wakes it; the clocks come back at 48 MHz and the
  press plays a few ms late. The wake edge isn't debounced, so noise on a
  pedal cable can wake it too: the timer stands still while dormant, so
  core 0 waits 100 ms for a press before sleeping again, and core 1 keeps
  the screen off until the snapshot shows input. If core 1 doesn't park
  within 200 ms, core 0 tries again a second later.
- **Battery:** once a second at full speed, core 0 averages 16 ADC
  samples of VSYS/3 (GPIO29), adds `power.drop_mv` for the supply diode and
  smooths it over about 8 readings. The charge comes from a per-cell
  discharge curve for `power.battery`; readings don't count as input for
  dimming. USB power is VBUS on GPIO24 (not on W boards, where it is behind
  the wireless chip) or a voltage 300 mV above full charge. While playing,
  the low-battery `!` doesn't blink, so it doesn't keep frames coming.
- **Expression pedal:** when enabled, core 0 averages 8 ADC samples of
  GP28 every scan and smooths them over about 8 scans. The position maps to
  0–127 within the learnt travel, with a 1/32 dead zone at both ends and
  ±¾ step of hysteresis; each new value is sent as a CC and counts as input
  for deep sleep. Nothing is sent until the travel spans 256 counts.
- **Plug detection:** every 100 ms, after the reading, core 0 reads GP28
  with the pad's pull-up and then its pull-down (~50 kΩ, 20 µs each). A
  pedal's potentiometer holds the pin within a fifth of the range; an empty
  jack swings across it. Three probes in a row over half the range mean
  unplugged: 127 is sent and readings are ignored, so they neither send
  nor keep the board awake. Three under it, and the pedal starts afresh.
- **Learning the travel** only happens in config mode, on the map or the
  pedal's page, never while playing. A fresh travel (min above max) starts at the first reading;
  after that it widens whenever the reading goes 8 counts past it, and is
  saved 5 s after it stops changing. Widening it or a new value opens the
  page from the map and keeps it open; the page shows the position within
  the travel so far, smoothed over about 32 readings, then the value once
  it is wide enough. Holding E and F for 1 s toggles the pedal, undoing
  any velocity change the first key made; turning it off sends 127 and
  resets the travel to min 4095, max 0.
- **Idle:** with no snapshot change for `display.dim_s` the contrast drops
  to a quarter, and after `display.off_s` the panel sleeps (0xAE) until the
  next change.
- **Display:** frames go out as one DMA transfer of I2C commands at
  400 kHz (about 12 ms for 128×32), only when the snapshot changes. A
  missing display is retried every 500 ms. After a failed transfer (e.g.
  noise on the bus) the panel is set up again without turning it off,
  since off and on again it stays dark for about 100 ms.
- **Splash:** 34 frames at 20 fps from sprites stored as one 32-bit mask per
  column, starting once the display answers and ending early on input
  (not on a battery reading). A host test pins every frame to `assets/splash/reference.gif`.
