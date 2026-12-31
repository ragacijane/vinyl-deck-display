# Vinyl deck display

Touchscreen interface for a hi-fi amplifier with a turntable. It runs on a
**Waveshare ESP32-S3-Touch-LCD-5B** (5 inch, 1024 × 600) and, with the same UI code,
in a desktop simulator.

![Main screen](docs/screenshots/01_vinyl.png)

> **The amplifier is simulated.** The display and touch are real, but volume, mute, source
> and tone are only values in memory. No amplifier pin is driven yet.

## Branches

| Branch | What it is |
|---|---|
| `vinyl` (this one) | The first version: one theme (Vinyl) with the record picker. Simple display code. |
| `all-themes` | Six themes, saved theme choice, own display driver code, overheating and crash protection. New work goes here. |
| `main` | The original desktop-only prototype. |

## Run it on the board

You need [PlatformIO](https://platformio.org). Replace `COM9` with your port.

```bash
cd esp32
pio run                                  # build
pio run -t upload --upload-port COM9     # flash (replaces the program on the board)
pio device monitor                       # log output
```

Only the **5B** (1024 × 600) is supported, not the plain 5 (800 × 480).
Built with Arduino-ESP32 3.2.0 (ESP-IDF 5.4.1), ESP32_Display_Panel 2.0.0 and LVGL 9.2.2.

## Run it on a computer (simulator)

Needs CMake, a C compiler, git and SDL2 (macOS: `brew install cmake sdl2`,
Ubuntu: `apt install cmake libsdl2-dev`).

```bash
cmake -S . -B build
cmake --build build -j
./build/hifi_sim                         # --zoom 2 for a bigger window
./build/hifi_sim --screenshot some/dir   # save every screen as PPM and exit (the directory must exist)
```

The first configure downloads LVGL. Offline: `-DLVGL_DIR=/path/to/lvgl` (tag v9.2.2).
In VS Code, open the folder, accept the recommended extensions and press F5.

| Action | Mouse / touch | Keyboard / wheel (acts as the physical knob) |
|---|---|---|
| Volume | drag the arc, or − / + (hold to repeat) | arrows, + −, wheel |
| Mute | Mute button | M |
| Source, record, tone | buttons on screen | |

## Where things are

```
src/
  main.c               simulator only: window, mouse, keyboard, screenshots
  hal/amp_hal.h        the ONLY interface to the amplifier electronics
  hal/amp_hal_sim.c    simulated amplifier (used by the simulator and the board)
  app/records.[ch]     demo record catalog
  ui/                  all screens; shared by the simulator and the board
    ui.c               startup and navigation
    ui_main.c          main screen
    ui_settings.c      tone settings
    ui_pickers.c       record and source dialogs
esp32/                 PlatformIO project for the board
  src/main.cpp         startup, display, touch, LVGL
assets/                fonts and images as C arrays
tools/                 scripts that generated them
config/lv_conf.h       LVGL configuration
```

## How the board uses its two cores

| Core | Job |
|---|---|
| 1 | Drawing **and** feeding the picture to the screen |
| 0 | Free: reserved for WiFi, a server and Bluetooth, so a phone app can control the amplifier |

Keep both display jobs on core 1. When they were split across cores they fought for the
external memory and the picture jumped.

This branch uses the stock display driver, which can show short flickering dashes at the left edge.
It also has no overheating or crash protection. `all-themes` has both fixed.

## Real and simulated

| Feature | Today |
|---|---|
| Display, touch | real |
| Volume, mute, bass, treble, balance | values in memory, printed as `[HAL-SIM] ...` |
| Frequency curve | approximate; corners at ~150 Hz and ~4 kHz are assumptions |
| Phono source | the planned real input, not wired yet |
| Bluetooth source | demo only |
| Records and covers | four made-up albums; a turntable sends no album data |
| Saved after power off | nothing |

To connect real hardware, write `amp_hal_esp32.c` with the functions from `amp_hal.h`.
The UI does not change. Changes made outside the UI (encoder, remote, phone app) come in
through `amp_hal_set_listener()` and must be delivered from the LVGL task on core 1.

## To decide with the hardware

1. **Volume:** digital volume chip or motorized potentiometer. Sets the step and range.
2. **Tone and balance:** tone chip, DSP or analog circuit. If it stays analog, the tone screen goes.
3. **Mute:** relay or amplifier mute pin, and whether changing the volume should unmute (now it does not).
4. **Physical controls:** encoder, buttons, IR remote.
5. **Phono preamp:** MM or MC, and any options to show.
6. **Record catalog:** where records and covers are stored and how new ones are added.
7. **Startup:** which settings to restore, and a safe volume limit at power on.
8. **Bluetooth:** the ESP32-S3 only has Bluetooth LE, which suits control from a phone. Playing music
   from a phone needs a separate receiver or a classic ESP32.

## Licenses

- Inter and Playfair Display fonts: SIL Open Font License 1.1 (`tools/fonts_src/OFL-Inter-and-Playfair.txt`).
- Montserrat and icons: part of LVGL (MIT / OFL). LVGL: MIT.
- Covers and vinyl: original, generated by `tools/gen_assets.py`. Artists and albums are made up.
