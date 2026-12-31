# Problems we hit and how we solved them

Board: Waveshare ESP32-S3-Touch-LCD-5B (1024 × 600), Arduino-ESP32 3.2.0 / ESP-IDF 5.4.1.
Commit numbers refer to the history of this branch.

| # | What was seen | Cause | How sure | State |
|---|---|---|---|---|
| 1 | Screen and touch freeze | Log output blocked when no computer was reading it | Confirmed | Fixed |
| 2 | Occasional crash on theme change | Writing to flash while the screen was running | Very likely | Fixed |
| 3 | Horizontal lines over the picture | Our first fix for problem 2 | Likely | Fix removed, lines gone |
| 4 | Orange dashes flickering at the left edge | Display driver filled the wrong buffer | Confirmed | Fixed |
| 5 | Picture jumps when opening settings or moving sliders | Drawing and screen feeding on different cores | Very likely | Fixed |
| 6 | Jump on the first tap after a big change | Late copy of the whole picture | Very likely | Fixed |
| 7 | Slow, choppy drawing | Too much of the screen redrawn on each tap | Confirmed | Improved |
| 8 | Black screen after flashing | Board stayed in download mode | Confirmed | Press RESET |

*Confirmed* means measured on the board or found directly in the code that runs.
*Very likely* and *likely* mean the explanation fits and the fix helped, but the cause was not
isolated in a separate test.

## How the picture reaches the screen

Most of the problems are about this path:

```
LVGL draws in internal RAM -> picture in PSRAM -> two small bounce buffers -> screen
```

The screen has no memory of its own, so the chip must resend the whole picture about 24 times a
second, forever. While one bounce buffer (20 rows) is being sent, an interrupt fills the other.
Each fill has about 1300 µs. If it is late or goes to the wrong buffer, you see it.

## Rendering problems

### 4. Dashes at the left edge

- **Seen:** short orange dashes along the left edge of the cover, always on the same rows, about
  20 rows apart, even with nobody touching the screen.
- **Cause:** the driver picks the buffer to fill by counting interrupts. In this version, with
  `LCD_RGB_RESTART_IN_VSYNC` on, the counter is never reset. After one lost interrupt the two
  buffers stay swapped until restart, so the driver fills the one being sent.
- **Evidence:** the 20-row spacing equals the buffer height. Our counter showed about 720 wrong
  buffers per second, which is every single fill. After the fix the flicker was gone.
- **Fix:** `scanout.cpp` fills the buffers itself and picks them by position in the picture, not by
  a counter (`6adec79`).
- **Not known:** what caused the first lost interrupt.

### 5. Picture jumps in settings

- **Seen:** the first version was smooth. Later versions jumped when opening settings and when
  moving bass, treble or balance.
- **Cause:** while chasing problems 1 to 3 we moved the screen interrupt to core 0 and left drawing
  on core 1 (`d4d6ada`). Both then used PSRAM at the same time and the fills came late. On one core,
  the interrupt simply pauses drawing.
- **Evidence:** comparing with the first version, on the board, pointed to this change. With both on
  core 1 the longest fill was 1086 µs of the allowed 1300 µs. We did not measure the bad version
  the same way, and problem 6 was fixed in the same step.
- **Fix:** screen interrupt and drawing both on core 1 (`64e66ad`). Core 0 stays free for WiFi and
  Bluetooth.

### 6. Jump on the first tap

- **Cause:** we keep two pictures, one shown and one being updated. After a full-screen change the
  second one must catch up by copying about 1.2 MB. That copy waited for the next tap.
- **Fix:** copy right away, while nothing is being drawn (`64e66ad`).

### 3. Horizontal lines

- **Cause:** to stop the crash in problem 2, we paused the screen interrupt during flash writes
  (`923043c`). That can lose interrupts and swap the buffers exactly as in problem 4.
- **Evidence:** from reading the driver code. The factory demo was clean on the same board, so the
  panel was not damaged.
- **Fix:** the pause was removed (`d4d6ada`).

### 7. Slow drawing

Fixes that made the biggest difference:

- Draw in internal RAM and copy only the finished parts to PSRAM.
- Paint glow, shadows, wood, scales and meter ticks into the background once, then only copy it.
- Prepare the Nixie digits in advance instead of blending two transparent layers.
- Open dialogs without dimming the whole screen, fading or large shadows.
- Redraw only what changed: one volume step on the Vinyl theme redraws about 2% of the screen.
- No sliding between screens, because that redraws both screens in every frame.

Measured on `64e66ad`: volume about 23 frames per second, tone sliders about 7. The VU and
Minimal themes still redraw 20 to 30% of the screen per volume step, so expect them to be slower.

## Other problems

### 1. Freeze

- **Cause:** `Serial.setTxTimeoutMs(0)` was meant to stop logging from blocking. In Arduino-ESP32
  3.2.0 it does the opposite: when the USB buffer is full it loops forever.
- **Fix:** check for free space first and drop the message if there is none (`log_text()` in
  `main.cpp`). No freeze has been reported since. The planned long test was not run.

### 2. Crash on theme change

- **Cause:** a flash write briefly turns off the cache that PSRAM is read through. If the screen
  interrupt reads the picture at that moment, the program crashes.
- **Fix:** a theme change keeps the state in RTC memory and restarts the board. The theme is saved to
  flash before the screen starts. The short dark screen is expected (`d4d6ada`).
- **Rule for new code:** while the screen runs, write to flash (settings, updates, files) only from a
  task pinned to core 1. For WiFi use `WiFi.persistent(false)`.

### 8. Black screen after flashing

The factory demo was written and verified, but the board stayed in download mode and did not start
it. Press **RESET** once, without holding BOOT.

## Suspected, but not the cause

- **Damaged chip or screen:** the factory demo ran cleanly, and the chip measured 36 to 37 °C.
- **Low refresh rate:** about 24 Hz is what Waveshare's own examples use. We left it unchanged, and
  the flicker still went away.
- **Number of themes:** only the selected theme exists in memory. The display code was the problem.

## Still not tested on the board

- Overheating protection actually triggering.
- A start after the power has been off, checked on purpose.
- WiFi or Bluetooth running together with the display.

## Lessons

1. Keep the last good version ready to flash. Comparing with it found problem 5.
2. Change one thing at a time. Two of our fixes caused new problems.
3. A clean log does not mean a clean picture. Look at the screen, or film it.
4. When the picture is bad, flash the factory demo. If the demo is clean, the fault is in the software.
5. Watch the `[STAT]` line: `corrected buffers` should stay at 0 and `longest` below the limit.
