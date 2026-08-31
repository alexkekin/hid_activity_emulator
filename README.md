# Arduino HID Activity Emulator

An Arduino-based USB HID (Human Interface Device) emulator that simulates realistic keyboard typing and random mouse movements. Designed to keep a workstation appearing active by periodically typing text and moving the mouse cursor.

---

## Hardware Requirements

### Mainboard

| Component | Specification |
|-----------|---------------|
| **Board** | Arduino Uno R4 Minima |
| **MCU** | Renesas RA4M1, Arm Cortex-M4 at 48 MHz, 32 KB RAM, 256 KB Flash |
| **USB** | Native USB required — the board must support the `Keyboard` and `Mouse` HID libraries |

> **Important:** Arduino Uno R3 and Mega are **not** compatible — they lack native USB HID support. This firmware targets the Uno R4 **Minima** specifically (`board = uno_r4_minima` in `platformio.ini`).

### Shield

| Component | Specification |
|-----------|---------------|
| **Shield** | DFRobot Gravity LCD12864 Display Shield with Joystick (DFR0287) |
| **Display** | 128×64 graphic LCD, ST7565 controller (`NHD_C12864`), driven over hardware SPI |
| **Display pins** | `SCK=13, MOSI=11, CS=10, DC=9, RST=8` |
| **Backlight** | Digital pin `7`, on/off only — not a PWM pin on this board |
| **Joystick** | Analog ladder on `A0` (UP / DOWN / LEFT / RIGHT / PUSH) |

### Wiring

No additional wiring is required. The DFRobot shield plugs directly onto the Uno-form-factor headers, unchanged from the Leonardo build.

> **Hardware SPI now, not software SPI:** the shield is laid out for the Uno form factor, where header pins `D11`/`D13` are the hardware MOSI/SCK. That was also true on the ATmega328 Uno, but not on the Leonardo's ATmega32U4, whose SPI peripheral lives on the ICSP header instead — which is why the original Leonardo build had to bit-bang SPI on `D11`/`D13`. The Uno R4 restores the Uno pinout, so `D11`/`D13` are genuine hardware SPI again and the display runs on U8g2's hardware-SPI path with no rework to the wiring.

### Libraries

Install the following libraries via the Arduino Library Manager or PlatformIO. Versions are pinned in `platformio.ini`; this table lists the pinned versions this firmware was built and tested against.

| Library | Version | Purpose |
|---------|---------|---------|
| `TaskScheduler` | 4.0.8 | Cooperative multitasking for concurrent task execution |
| `U8g2` | 2.36.18 | Graphic LCD control (ST7565, hardware SPI) |
| `Keyboard` | 1.0.7 | USB HID keyboard emulation (standard Arduino library) |
| `Mouse` | 1.0.1 | USB HID mouse emulation (standard Arduino library) |

### First power-up

Two display constants in `lib/emu_core/config.h` are marked **UNVERIFIED** — they were chosen without the physical board — and each one can make a correctly built device look broken. Check these before suspecting the hardware:

| Symptom | Cause | Fix |
|---------|-------|-----|
| Screen stays blank, backlight is on | `LCD_CONTRAST` is `0`, the value the DFRobot wiki recommends. Some panels read `0` as "no contrast" and show nothing at all. | Raise `LCD_CONTRAST` (try `100`, then bisect) and reflash. |
| Display is upside down | The shield is mounted inverted. | Set `LCD_ROTATE_180` to `1`. |

The joystick's band-to-direction mapping is no longer a constant to hand-edit: the first boot (or any boot with an unusable settings block) runs the joystick calibration procedure automatically, and it measures the mapping directly from the physical stick. See **Joystick Calibration** below. If every direction seems dead even during calibration, fix the contrast first — the on-screen prompts are how calibration talks to you.

`DIAG` is reached by holding PUSH twice from `STATUS` — once to enter `MENU`, once more to enter `DIAG`. It shows the raw `A0` reading, the decoded direction, and the stored calibration (measured idle level and the five captured centres), which is useful for confirming calibration took, not for hand-editing a table.

---

## Functionality Overview

The device operates as a USB HID peripheral. When connected to a host computer and set to **RUN** mode, it performs one or more of the following actions depending on the selected mode.

### Keyboard Emulation

- Types text line by line, simulating human typing speed. Per-keystroke delay is set by the **Speed** menu row: fast 10–40 ms, normal 20–100 ms (default), slow 60–200 ms.
- Lines are organized into 7 arrays of 6 lines each. Arrays are currently placeholder text (`"block 1 line 1"` … `"block 7 line 6"` in `lib/emu_core/typing_text.cpp`) — replace them there for real content.
- Arrays are selected randomly, never repeating the same array twice in a row.
- After completing an array, the device pauses before starting the next one. Pause length is set by the **Pause** menu row: long 30–180 s (default), short 5–15 s, or off (no pause).
- After every 6–9 completed arrays (re-randomized each time), the device sends Ctrl+A followed by Delete to clear the typed content, then resumes typing — unless **Clear** is turned off in the menu (default: on), in which case the counter still resets but no keys are sent.

### Mouse Emulation

- Moves the mouse cursor in a random walk pattern every 100 ms, while RUN and a mouse-active mode (Keyboard+Mouse or Mouse-only) are selected.
- Movement is bounded to a 400 px radius from the starting position, fixed in `lib/emu_core/config.h`. This is not a menu setting: the centre-attraction force below dominates that radius so strongly that a simulated day of movement never comes close to the boundary at any radius the code supports — a selectable value would be decoration, not a real setting.
- A centre-attraction force (15% of the current offset) pulls the cursor back toward the start as it drifts, so it never parks against the boundary.
- Step size per tick: random ±5 px on each axis, clamped so the configured radius is never exceeded.

---

## Display

The 128×64 LCD shows a top bar and, below a horizontal separator, a body that depends on the current screen and state.

**Top bar** — three widgets:

| Widget | Meaning |
|--------|---------|
| `RUN` / `STOP` | Outlined = STOP, filled (inverted) = RUN |
| `K` / `M` / `K+M` | Current emulation mode |
| `BL` | Outlined = backlight off, filled (inverted) = backlight on |

**Body**, on the `STATUS` screen:

| State | Body shows |
|-------|------------|
| Stopped | `- idle -` |
| Running, typing | `TYPING n/6`, `STRING n`, a character progress bar, `clear in n` |
| Running, paused between blocks | `PAUSE`, a large `M:SS` countdown, `until next block` |
| Running, Mouse-only mode | cursor offset (`x=.. y=..`) and the current radius |

The typed text itself never appears on screen — only its progress (line index, character count). This is deliberate: nothing on the display reveals what is being typed.

---

## Controls

The joystick drives four screens; the table below covers `STATUS`, `MENU`, and `DIAG` — the fourth, `CALIB`, has its own guided flow, described in **Joystick Calibration** below, and isn't governed by these per-direction bindings. A short click registers on release; a held PUSH fires at 800 ms while still held. A gesture is re-armed only once the stick is seen at rest, so a hold reports exactly one event however long it lasts, and moving from one direction to another without releasing reports only the first. All value cycling wraps at both ends (no clamping).

| Screen | UP / DOWN | LEFT / RIGHT | PUSH | PUSH held |
|--------|-----------|---------------|------|-----------|
| `STATUS`, stopped | change emulation mode | backlight off / on | RUN or STOP | enter `MENU` |
| `STATUS`, running | change emulation mode | backlight off / on | RUN or STOP | shows a `STOP FIRST` banner; does **not** enter `MENU` |
| `MENU` | select row | change the selected row's value | back to `STATUS` | enter `DIAG` |
| `DIAG` | — | — | back to `STATUS` | — |

The menu can only be opened while the device is stopped. A long push on `STATUS` while it is running shows a `STOP FIRST` banner instead of opening `MENU` — a hold that silently did nothing would read as a fault, so it says so. Stop the device first, then the same long push opens `MENU`.

The joystick's band-to-direction mapping is measured, not assumed: see **Joystick Calibration** below. `DIAG` (reached by holding PUSH twice from `STATUS`, once to enter `MENU` and once more to enter `DIAG`) shows the raw `A0` reading, the decoded direction, and the currently stored calibration.

### Menu

Four of the seven rows are visible at a time; the viewport scrolls to follow the selection.

| Row | Values | Default |
|-----|--------|---------|
| Mode | K / M / K+M | K+M |
| Speed | fast / normal / slow | normal |
| Pause | long / short / off | long |
| Clear | on / off | on |
| Backlight | on / off | on |
| Calibrate joystick | — (action row) | — |
| Reset defaults | — (action row) | — |

`Calibrate joystick` is not a value — RIGHT stops the device (if running) and immediately enters the calibration procedure described below.

There is no menu row for the mouse radius: it is a fixed 400 px constant (see Mouse Emulation above), not a user setting.

`Reset defaults` is not a value — RIGHT performs it immediately and shows a "Defaults restored" banner. The banner is armed for one second, but its expiry is only checked on the one-second tick, so in practice it stays up for one to two seconds.

Settings are persisted to EEPROM two seconds after the **first** change of a burst, not two seconds after the last. That is deliberate: a quiet-period timer that restarts on every change could be postponed indefinitely by continued scrolling. Scrolling still costs no write cycles of its own — the block is written once per burst, byte-wise with `EEPROM.update()`, so cells that already hold the value are not touched.

Flashing this version onto a board that already ran an older build changes the size of the stored block, so the saved settings fail their CRC check on the first boot after the upgrade and the device silently falls back to defaults and rewrites the block — a one-time reset, not a bug, and nothing to do about it beyond re-entering the menu choices once.

---

## Joystick Calibration

The band-to-direction mapping is not a compile-time table anymore — it is measured from the physical stick and stored in EEPROM (`settings.calibrated`, `settings.joyIdle`, `settings.joyCentre[]`).

**When it runs**, automatically, no menu interaction needed:

- On first boot (no settings block has ever been written).
- On any boot where the stored settings block is invalid — wrong magic byte, corrupted, or `calibrated == 0` for any other reason.
- On any boot where the joystick is held off-rest through the first 200 ms after power-up. This doubles as the recovery path: if the stored table is somehow unusable, holding the stick down at power-on forces a fresh calibration regardless of what is stored.
- On demand, from the `Calibrate joystick` menu row.

**The procedure** asks for five positions in a fixed order — **UP, DOWN, LEFT, RIGHT, CENTER (PUSH)** — one at a time. The top bar shows `CALIBRATION n/5` for the current step. For each: release the stick to let the procedure confirm rest, then hold it in the prompted direction until it captures a stable reading, then release again before the next prompt. Nothing is typed and no mouse movement happens while calibration is in progress — it owns the ADC exclusively.

**On success**, the screen shows `5/5 captured` and `Push to continue`. That push is not decoration — it doubles as a self-test: it is the first gesture decoded through the table calibration just produced, so if the fresh table is wrong in some way that made all five captures individually plausible but not together, this is where it would show up as an unresponsive push. Only once that push registers does the new table return to `STATUS`.

**Nothing is saved unless the five measurements form a usable ladder** — five centres and a rest level with enough separation between them to decode unambiguously. If a step doesn't settle within its timeout, or the five captured centres don't form a valid ladder, the top bar shows `CALIB FAILED` with either `no stable reading` or `bands overlap`, and a prompt to hold PUSH to retry. The previously stored table (or the factory-fallback `JOY_BANDS` in `lib/emu_core/config.h`, if none was ever stored) stays in effect until a calibration attempt actually succeeds — a failed attempt changes nothing.

---

## Task Scheduler Overview

The firmware uses cooperative multitasking (`TaskScheduler` library). All tasks run concurrently in the main loop:

| Task | Interval | Description |
|------|----------|--------------|
| `taskScanKey` | 50 ms | Samples the joystick and dispatches UI events (or drives calibration, on the `CALIB` screen) |
| `taskRender` | 40 ms | Reassembles the frame and sends it in one call, if dirty |
| `taskTick` | 1000 ms | Advances uptime, expires the reset banner, marks the frame dirty |
| `taskTypeText` | dynamic | Advances the keyboard typing state machine |
| `taskMoveMouse` | 100 ms | Advances the mouse random walk |

There is no status-LED task: pin 13 is now the SPI clock, and the `RUN`/`STOP` badge in the top bar is the liveness indicator.

---

## State Machine (Keyboard Typing)

The typing engine (`lib/emu_core/typing_logic.cpp`) is driven by a 14-state finite state machine, one HID action per state:

```
TS_IDLE → TS_KEY_PRESS → TS_KEY_RELEASE → ... → TS_ENTER_PRESS → TS_ENTER_RELEASE
       → TS_WAIT_AFTER_ENTER → TS_WAIT_AFTER_CYCLE
       → TS_CTRL_PRESS → TS_A_PRESS → TS_CTRL_RELEASE → TS_A_RELEASE → TS_WAIT_BEFORE_DEL
       → TS_DEL_PRESS → TS_DEL_RELEASE → TS_IDLE
```

Ctrl+A is four states, not two — one action per call means one state per press and one per release, so a combined keystroke can't share a call the way it could when the machine ran directly against `Keyboard` on AVR.

The five release states — `TS_KEY_RELEASE`, `TS_ENTER_RELEASE`, `TS_CTRL_RELEASE`, `TS_A_RELEASE`, `TS_DEL_RELEASE` — are handled ahead of the RUN/STOP gate, so they execute even after switching to STOP. Without that, a key, Enter, Ctrl, or Delete pressed just before the user stopped the device would stay held on the host forever. `TS_A_PRESS` runs there too, alongside the releases: by the time it runs, Ctrl is already held from the prior call, so completing the 'a' press is finishing an already-started action, not starting a new one — and completing it is harmless (it just selects text) even if STOP arrived in between. `TS_DEL_PRESS` stays behind the gate, deliberately: completing a Delete after STOP would erase the user's text, which is not the same kind of harmless as a leftover selection. This whole machine is covered by `test_typing_logic`, including a check that no key is ever left held when STOP lands mid-sequence.

---

## Building & Flashing

This project uses [PlatformIO](https://platformio.org/). `platformio.ini` targets the Uno R4 Minima board:

```ini
[env:uno_r4_minima]
platform = renesas-ra
board = uno_r4_minima
framework = arduino
build_flags =
    -D U8X8_NO_HW_I2C
lib_deps =
    arkhipenko/TaskScheduler@4.0.8
    arduino-libraries/Mouse@1.0.1
    arduino-libraries/Keyboard@1.0.7
    olikraus/U8g2@2.36.18
```

All four dependencies are exact-pinned. On the Leonardo build this mattered because RAM and Flash were both above 78%/86% and an unpinned minor release could quietly eat the margin; on the Uno R4 neither resource is under that kind of pressure (see **Resource Usage** below), but the pins stay because the compiler's resource report is still the only feedback this project gets short of flashing hardware, and there's no upside to letting a dependency drift unannounced.

Flash via USB:

```bash
pio run --target upload
```

Or use the Arduino IDE with **Board: Arduino Uno R4 Minima** and the libraries listed above installed.

> **"No device found" during upload:** a board already running this (or any) HID sketch can be hard for the upload tool to find, because the running sketch doesn't hand control to the bootloader on its own the way a fresh board does. If upload fails this way, press the board's **RESET button twice in quick succession** to force it into the bootloader, then retry the upload. This is mitigated in practice by the device booting **stopped** (see the RUN/STOP badge above) — no keys are being pressed while you're fighting with the upload, so there's nothing to strand held on the host while you retry.

### Resource Usage

```
RAM:   [=         ]  14.5% (used 4764 bytes from 32768 bytes)
Flash: [==        ]  23.4% (used 61356 bytes from 262144 bytes)
```

Both figures are well within budget on this board's 32 KB RAM / 256 KB Flash — a large change from the Leonardo build's 2560-byte RAM / 28672-byte Flash, where both were near their ceiling.
