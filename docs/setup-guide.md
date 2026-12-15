# Setup guide

How to install Piedalera on the pedalboard. No programming needed. You need
a computer and a micro-USB **data** cable (some cheap cables only charge).

## 1. Find your board

Look at the Pico board inside the pedalboard:

| Printed on the board | Silver metal box on it? | Your board |
|----------------------|-------------------------|------------|
| Pico                 | No                      | `pico`     |
| Pico W               | Yes                     | `pico_w`   |
| Pico 2               | No                      | `pico2`    |
| Pico 2 W             | Yes                     | `pico2_w`  |

## 2. Download

Get the files for your board from the newest release on the
[Releases page](https://github.com/pedro16797/Piedalera/releases), or from
the `piedalera-<board>` download of a build on the
[Actions page](https://github.com/pedro16797/Piedalera/actions). There are
three:

| File | What it is | When to install it |
|------|------------|--------------------|
| `piedalera-<board>.uf2` | The firmware | Always |
| `piedalera-<board>-config.uf2` | Default settings | First install only. It resets your settings |
| `piedalera-<board>.elf` | For developers | Never; ignore it |

## 3a. First install

For a new Pico.

1. Hold the white **BOOTSEL** button on the Pico and plug it into the
   computer. Let go: a drive called **RPI-RP2** or **RP2350** appears.
2. Drag `piedalera-<board>.uf2` onto it. The drive disappears and the
   pedalboard starts.
3. Do step 1 again and drag `piedalera-<board>-config.uf2` onto the drive.

## 3b. Updating

For a pedalboard that already runs Piedalera, to install a newer version or
a modified build. No need to open it.

1. Plug the pedalboard into the computer, with its power supply connected
   too so the screen lights up. It shows `CONNECTED`.
2. Hold both octave buttons until the line round the screen closes. The
   screen shows `USB FLASH` and a drive called **RPI-RP2** or **RP2350** appears.
3. Drag `piedalera-<board>.uf2` onto it, not onto **PIEDALERA**. Your
   settings are kept.

## 4. Change settings (optional)

Plug the pedalboard into the computer: a drive called **PIEDALERA**
appears. Open `SETTINGS.TXT` on it with a plain text editor, change the
values after the `=` signs, save, and unplug the pedalboard. Details and
what each setting does: [configuration](configuration.md).

## Troubleshooting

| Problem | Try this |
|---------|----------|
| No drive appears | Try another USB cable; hold BOOTSEL *before* plugging in. |
| Windows says error 0x80004005, or the screen shows `FIRMWARE` | The firmware went onto **PIEDALERA**, the settings drive. Hold both octave buttons first (step 3b) and use **RPI-RP2** or **RP2350**. The same error right after copying onto those is harmless: the drive left as the pedalboard restarted. |
| The screen shows `NOT SAVED` | Fix the line it names in `SETTINGS.TXT` and save again; `No SETTINGS.TXT` means the file was renamed or deleted. |
| The synth plays nothing | The MIDI cable must go from the pedalboard's MIDI OUT to the synth's MIDI IN, and the channel (G/A in config mode, or `midi.channel`) must match the synth. |
| The screen is dark | It only gets power from the power supply, not from the Pico's USB. |
| The top pedals (E' to G') play each other's notes | Set `keys.pins` for your pedalboard's wiring (see [hardware](hardware.md#wiring)). |
| A pedal plays twice, or notes sound on their own | Raise `keys.debounce_ms` (5 is the default), or use D'/E' in config mode. |

Next: [what each pedal does](playing.md).
