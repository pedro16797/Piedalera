# Setup guide

You need a computer and a micro-USB **data** cable (some cheap cables only
charge).

## 1. Download

Look at the Pico board inside the pedalboard to know which file you need:

| Printed on the Pico | Silver box on it? | File |
|---------------------|-------------------|------|
| Pico                | No                | `piedalera-pico.uf2`    |
| Pico W              | Yes               | `piedalera-pico_w.uf2`  |
| Pico 2              | No                | `piedalera-pico2.uf2`   |
| Pico 2 W            | Yes               | `piedalera-pico2_w.uf2` |

Download it from the newest
[release](https://github.com/pedro16797/Piedalera/releases). Test builds from
the [Actions page](https://github.com/pedro16797/Piedalera/actions) come in a
`.zip`: extract it first (right-click, **Extract All**).

## 2. Install

- **New Pico:** unplug the power supply, then hold the white **BOOTSEL**
  button on the Pico while plugging it into the computer.
- **Updating:** plug the pedalboard into the computer with the power supply
  on, and hold both octave buttons until the screen shows `USB FLASH`.

A drive called **RPI-RP2** or **RP2350** appears. Drag the file onto it.
The pedalboard restarts with the new version and keeps its settings.
Windows may show an error as the drive disappears; ignore it.

## 3. Settings (optional)

Plug the pedalboard into the computer with the power supply on. A drive
called **PIEDALERA** appears: open `SETTINGS.TXT`, change the values after
the `=` signs, save, and unplug. Every setting is explained in
[configuration](configuration.md).

## Troubleshooting

| Problem | Try this |
|---------|----------|
| No drive appears | Use another cable. For a new Pico, unplug the power supply and hold BOOTSEL *before* plugging in. |
| The copy fails and nothing changes | Extract the `.zip` first and drag the extracted file. |
| The screen shows `FIRMWARE` | The file went onto **PIEDALERA**. Hold both octave buttons first and use **RPI-RP2** or **RP2350**. |
| The screen shows `NOT SAVED` | Fix the line it names in `SETTINGS.TXT` and save again. |
| The synth plays nothing | Connect the pedalboard's MIDI OUT to the synth's MIDI IN, and match the channel (G/A in config mode). |
| The screen is dark | Connect the power supply; USB alone doesn't light it. |
| The top pedals (E' to G') play each other's notes | Set `keys.pins` for your wiring (see [hardware](hardware.md#wiring)). |
| A pedal plays twice, or notes sound on their own | Raise the debounce (D'/E' in config mode). |
| Settings are in a mess | Install `piedalera-<board>-config.uf2` like the firmware: it restores the defaults. |

Next: [what each pedal does](playing.md).
