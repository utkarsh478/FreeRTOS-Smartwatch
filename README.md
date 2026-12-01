# ⌚ FreeRTOS Smartwatch on STM32F446RE

A breadboard smartwatch built on a **NUCLEO-F446RE** running **FreeRTOS**. It keeps 24-hour time on the internal RTC, rings a daily alarm with snooze, runs a stopwatch, sleeps its display when idle, and measures **heart rate** continuously with a **MAX30100** PPG sensor — all shown on a 128×64 **SSD1306 OLED**.

The project is a compact demo of real-time design: **deadline-driven task priorities, ISR → task hand-off, software timers, and a priority-inheritance mutex on a shared I²C bus.**

<p align="center">
  <img src="docs/images/breadboard_prototype.png" width="48%" alt="Breadboard prototype"/>
  <img src="docs/images/oled_screens.png" width="40%" alt="OLED menu screen"/>
</p>

![STM32](https://img.shields.io/badge/MCU-STM32F446RE-03234B?logo=stmicroelectronics)
![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-green)
![Language](https://img.shields.io/badge/language-C-blue)
![IDE](https://img.shields.io/badge/IDE-STM32CubeIDE-lightgrey)

---

## 📑 Contents
- [Features](#-features)
- [Hardware](#-hardware)
- [Wiring](#-wiring)
- [Getting Started](#-getting-started-build--flash)
- [Using the Watch](#-using-the-watch)
- [Software Architecture](#-software-architecture)
- [Heart-Rate Pipeline](#-heart-rate-pipeline)
- [Results](#-results)
- [Troubleshooting](#-troubleshooting)
- [Limitations & Future Work](#-limitations--future-work)

---

## ✨ Features
| Feature | Details |
|---|---|
| 🕒 24-hour clock | Internal RTC on the 32.768 kHz LSE crystal; survives a **reset** (backup registers) |
| ⏰ Daily alarm | Set hh:mm, on/off, **5-min snooze**, auto-stop after **60 s** |
| ⏱️ Stopwatch | Start / stop / reset, 100 ms refresh |
| ❤️ Heart rate | MAX30100 IR PPG, 100 sps, median-filtered BPM (40–200 BPM) |
| 💤 Screen sleep | Display off after **15 s** idle; first press only wakes |
| 🧾 Serial log | `log_printf()` on USART2 @ 115200 (ST-LINK virtual COM port) |
| 📈 Tracing | Percepio Tracealyzer recorder (J-Link RTT streaming) built in |

---

## 🔧 Hardware

| # | Component | Qty | Notes |
|---|---|---|---|
| 1 | NUCLEO-F446RE | 1 | Cortex-M4F, on-board ST-LINK + USB VCP |
| 2 | SSD1306 OLED 0.96" 128×64, I²C | 1 | Address `0x3C` |
| 3 | MAX30100 heart-rate module | 1 | Address `0x57` |
| 4 | Tactile push button 6×6 mm | 3 | Up / Down / Select |
| 5 | Active buzzer (or LED) | 1 | Alarm output |
| 6 | Breadboard + jumper wires | 1 set | |
| 7 | USB Mini-B **data** cable | 1 | Power, flashing, serial log |

<p align="center"><img src="docs/images/block_diagram.png" width="85%" alt="Hardware block diagram"/></p>

> ℹ️ The block diagram labels the core as 180 MHz (the chip's maximum). The firmware actually runs at **84 MHz** — see [Clock](#clock).

---

## 🔌 Wiring

| Device | Device pin | MCU pin | Nucleo header |
|---|---|---|---|
| OLED **and** MAX30100 | SCL | PB8 (I2C1_SCL) | D15 |
| OLED **and** MAX30100 | SDA | PB9 (I2C1_SDA) | D14 |
| OLED **and** MAX30100 | VCC / VIN | 3V3 | 3V3 |
| OLED **and** MAX30100 | GND | GND | GND |
| Button **Up** | one leg → pin, other → GND | PA0 (EXTI0) | A0 |
| Button **Down** | one leg → pin, other → GND | PA1 (EXTI1) | A1 |
| Button **Select** | one leg → pin, other → GND | PA4 (EXTI4) | A2 |
| Buzzer | + → pin, − → GND | PA6 (GPIO out) | D12 |
| USART2 | TX / RX | PA2 / PA3 | via ST-LINK VCP |

- Buttons use the MCU's **internal pull-ups** — no external resistors needed.
- Both I²C devices share one bus at **400 kHz**.

<p align="center"><img src="docs/images/circuit_schematic.png" width="85%" alt="Circuit schematic"/></p>

---

## 🚀 Getting Started (build & flash)

### 1. Clone
```bash
git clone https://github.com/utkarsh478/FreeRTOS-Smartwatch.git
cd FreeRTOS-Smartwatch/project_watch
```
All HAL drivers, CMSIS, FreeRTOS and the SSD1306 library are already in the repo — **no extra downloads needed.**

### Option A — STM32CubeIDE (easiest, Windows / Linux / macOS)
1. Install [STM32CubeIDE](https://www.st.com/en/development-tools/stm32cubeide.html) (tested with CubeMX 6.17, firmware pack **STM32Cube FW_F4 V1.28.3**).
2. `File → Import → General → Existing Projects into Workspace` → select the `project_watch` folder.
   - ⚠️ **Do not** tick *"Copy projects into workspace"*.
3. `Project → Clean…`, then **Build** (🔨).
4. Plug in the Nucleo → **Run** (▶) → *STM32 C/C++ Application* → OK.

> If CubeIDE asks to migrate or regenerate code from `project_watch.ioc`, you can accept — all user code sits inside `USER CODE` blocks or in `App/`.

### Option B — Command line (no IDE)
Needs **arm-none-eabi-gcc** and **make**.

| OS | Install |
|---|---|
| Ubuntu / Debian | `sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi make` |
| macOS | `brew install --cask gcc-arm-embedded && brew install make` |
| Windows | [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) + `make` via MSYS2 / Git Bash, or use the toolchain bundled with CubeIDE |

```bash
cd project_watch
make -j8            # -> build/project_watch.elf / .hex / .bin
```
Expected output:
```
FLASH:  ~77 KB / 512 KB  (~15%)
RAM:    ~34 KB / 128 KB  (~26%)
```

**Flash it** (pick one):
```bash
make flash          # STM32_Programmer_CLI (install STM32CubeProgrammer)
make flash-ocd      # OpenOCD
```
…or simply **drag-and-drop `build/project_watch.bin`** onto the `NOD_F446RE` USB drive that appears when the Nucleo is plugged in.

### 2. Open the serial log
115200 baud, 8N1, on the ST-LINK virtual COM port:
```bash
# Linux / macOS
screen /dev/ttyACM0 115200        # macOS: /dev/tty.usbmodem*
# Windows: PuTTY / Tera Term on the "STMicroelectronics STLink Virtual COM Port" (COMx)
```

### 3. First run
1. Home screen appears with a default time.
2. Press **SELECT** → **Set time** → set HH, MM, DD, MO, YY → save.
3. Place a fingertip lightly on the MAX30100 → BPM appears in **~4–7 s**.

---

## 🎮 Using the Watch

| Button | Action |
|---|---|
| **UP / DOWN** | Move menu highlight or change the field being edited (hold to auto-repeat) |
| **SELECT** | Open item → next field → save on last field |
| **UP** (alarm ringing) | Snooze 5 min |
| **SELECT** (alarm ringing) | Stop alarm |
| **Any** (screen off) | Wake display only |

Menu: **Stopwatch · Alarm · Set time · Back**. The field being edited is drawn inverted.

---

## 🧠 Software Architecture

### Task set
| Task | Priority | Wakes on | Job |
|---|---|---|---|
| **SensorTask** | 3 (highest) | Every 50 ms (`vTaskDelayUntil`) | Drain MAX30100 FIFO, detect beats, send BPM |
| **TimeTask** | 2 | RTC 1 Hz wake-up / Alarm A notifications, UI requests | RTC time & alarm, persist settings |
| Timer service | 2 | Software timer expiry | Buzzer pattern, snooze, screen sleep |
| **UITask** | 1 (lowest) | Its event queue | Screen state machine, drawing, stopwatch |

**Why these priorities?** The MAX30100 FIFO holds 16 samples → at 100 sps it overflows in **160 ms**. SensorTask polls every 50 ms, so even if UITask is holding the I²C bus for a full OLED flush (~25 ms), slack is **110 ms ≫ 25 ms**.

<p align="center"><img src="docs/images/inter_task_communication.png" width="90%" alt="Inter-task communication"/></p>

### Kernel objects
| Object | Type | Use |
|---|---|---|
| UI event queue | Queue | Buttons, time ticks, BPM, alarm → UITask |
| Time request queue | Queue | UITask → TimeTask (set time / alarm) |
| RTC events | Task notification | RTC ISRs → TimeTask |
| I²C mutex | Mutex (priority inheritance) | Shared I2C1 bus |
| Log mutex | Mutex | Serialise `log_printf()` |
| Buzzer / Snooze / Sleep | Software timers | Beep pattern, snooze, display off |

### Sharing the I²C bus
All bus access goes through `i2c_bus.c` (mutex + 100 ms timeout). If SensorTask needs the bus while UITask holds it, **priority inheritance** lifts UITask to priority 3 so TimeTask cannot preempt it mid-transfer.

<p align="center"><img src="docs/images/priority_inheritance_timeline.png" width="60%" alt="Priority inheritance timeline"/></p>

### Interrupts
All at NVIC priority **5** (= `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`), so they can call `...FromISR()` APIs.

| Source | IRQ | ISR action |
|---|---|---|
| Buttons | EXTI0 / 1 / 4 | 20 ms debounce, post to UI queue |
| RTC 1 Hz wake-up | RTC_WKUP | Notify TimeTask |
| RTC Alarm A | RTC_Alarm | Notify TimeTask |

### Clock
HSE 8 MHz (bypass, from ST-LINK) → PLL `M=4, N=168, P=4` → **84 MHz SYSCLK**. 84 MHz is enough for the workload and needs only 2 flash wait states (vs 5 at 180 MHz).

<details>
<summary>CubeMX clock tree & pinout</summary>

<img src="docs/images/cubemx_clock_config.png" width="80%"/>
<img src="docs/images/cubemx_pinout.png" width="55%"/>
</details>

### Project structure
```
project_watch/
├── App/                    ← application code (the interesting part)
│   ├── app.c/.h            creates mutexes, queues, timers, tasks (app_init)
│   ├── sensor_task.c/.h    FIFO read, beat detection, BPM
│   ├── time_task.c/.h      RTC tick, set time, alarm, snooze, backup regs
│   ├── ui_task.c/.h        screens, menu, editing, stopwatch, sleep
│   ├── max30100.c/.h       MAX30100 register driver
│   ├── i2c_bus.c/.h        I²C mutex, helpers, bus recovery
│   ├── exti.c/.h           button EXTI callback + debounce
│   ├── buzzer.c/.h         beep pattern, 60 s auto-stop
│   └── log.c/.h            mutex-protected UART logging
├── Core/                   CubeMX-generated init + TraceRecorder
├── Drivers/                HAL, CMSIS, SSD1306 library
├── Middlewares/            FreeRTOS kernel
├── project_watch.ioc       CubeMX configuration
├── STM32F446RETX_FLASH.ld  linker script
└── Makefile                portable CLI build
```

### Tunable constants
| Constant | File | Default |
|---|---|---|
| `SLEEP_AFTER_MS` | `ui_task.c` | 15000 (screen-off timeout) |
| `SNOOZE_MS` | `time_task.c` | 5 min |
| `RING_LIMIT` / `BEEP_MS` | `buzzer.c` | 60 s / 500 ms |
| `FINGER_MIN` | `sensor_task.c` | 20000 counts |
| `READ_PERIOD_MS` | `sensor_task.c` | 50 ms |
| `MAX30100_IR_CURRENT` | `max30100.h` | `0x8` |

---

## ❤️ Heart-Rate Pipeline

<p align="center"><img src="docs/images/ppg_principle.png" width="45%" alt="PPG principle"/></p>

Each heartbeat briefly increases blood volume → more IR is absorbed → reflected IR **dips**. The AC ripple is only ~1 % of the DC level.

1. **Finger detection** — raw IR < 20 000 → no finger, show `--`
2. **Settle** — ignore 2 s after finger placement
3. **DC removal** — two cascaded high-pass stages
4. **Invert + low-pass** smoothing
5. **Adaptive threshold** with hysteresis (rejects the dicrotic notch)
6. **Lockout & interval check** — 300–1500 ms (40–200 BPM)
7. **Median** of last 5 intervals → `BPM = 60000 / IBI_ms`
8. **Timeout** — no beat for 3 s → `--`

<p align="center"><img src="docs/images/beat_detection_stages.png" width="70%" alt="Beat detection stages"/></p>

> Polling is used instead of the MAX30100 interrupt because its FIFO-almost-full interrupt leaves only ~10 ms before overflow — less than an OLED flush.

---

## 📊 Results

**Functional tests:** all 12 passed (power-on, set time, reset retention, alarm, snooze, auto-stop, stopwatch, sleep, debounce, no-finger, BPM, bus-fault recovery).

**Heart-rate accuracy** vs a commercial smartwatch:

| Trial | Condition | Reference | Prototype | Error |
|---|---|---|---|---|
| 1 | Rest | 97 | 95 | −2 |
| 2 | Rest | 95 | 90 | −5 |
| 3 | Rest | 88 | 91 | +3 |
| 4 | After exercise | 110 | 107 | −3 |
| 5 | After exercise | 113 | 111 | −2 |
| | | | **MAE** | **3.0 BPM** |

**Real-time behaviour** (Percepio Tracealyzer, 146.7 s trace):

| Task | CPU % | Max response (ms) | Period |
|---|---|---|---|
| UI | 7.69 | 77.6 | event-driven |
| Sensor | 1.70 | 27.7 | 50.000 ms (±1 µs) |
| Time | 0.33 | 7.6 | ~1 s |
| **IDLE** | **89.8** | – | – |

**Memory:** Flash 14.4 % · RAM 25.7 % · FreeRTOS heap 24 % · min stack free 37–50 words per task.

---

## 🛠️ Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| OLED blank, sensor not found, I²C errors | Many MAX30100 boards pull SDA/SCL up to **1.8 V**. Mixed with the OLED's 3.3 V pull-ups this breaks the bus. Remove/re-route the module's 1.8 V pull-ups so the bus is pulled to 3.3 V. |
| Sensor ID mismatch | The module used here was labelled **MAX30102** but its part-ID register showed a **MAX30100**. Check the ID in the serial log — this firmware drives the **MAX30100**. |
| BPM always `--` | Press lighter/steadier; check raw IR in the log (finger ≈ 22 000–32 000). Adjust `FINGER_MIN` or `MAX30100_IR_CURRENT` if needed. |
| Time lost after unplugging USB | Expected — VBAT is tied to 3.3 V on the Nucleo. A reset keeps time; power loss does not. |
| No `NOD_F446RE` drive / can't flash | Use a **data** USB cable; update ST-LINK firmware via STM32CubeProgrammer. |
| CubeIDE: missing includes | Import the project **without** copying it into the workspace, then *Project → Clean*. |

**Optional — tracing:** the Tracealyzer recorder streams over **J-Link RTT**. To view traces, convert the on-board ST-LINK to J-Link (SEGGER *ST-LINK Reflash Utility*) and open [Percepio Tracealyzer](https://percepio.com/tracealyzer/). The firmware runs normally without it.

---

## 🚧 Limitations & Future Work
**Limitations:** breadboard (not wearable) · motion-sensitive PPG (no accelerometer) · no low-power modes · time lost on power removal · queue overflow drops events.

**Next steps:**
- [ ] Coin cell on VBAT so the clock survives power loss
- [ ] Tickless idle + STOP mode → battery operation
- [ ] Accelerometer for step count & motion-artefact rejection
- [ ] Custom PCB + wearable enclosure
- [ ] BLE time sync and heart-rate streaming to a phone

---

## 📚 References
- R. Barry, *Mastering the FreeRTOS Real Time Kernel* — [freertos.org](https://www.freertos.org)
- STMicroelectronics — RM0390 (STM32F446 reference manual), STM32F446 datasheet, UM1724 (Nucleo-64)
- Maxim Integrated — MAX30100 datasheet · Solomon Systech — SSD1306 datasheet · NXP — UM10204 (I²C)
- [afiskon/stm32-ssd1306](https://github.com/afiskon/stm32-ssd1306) — OLED library used in `Drivers/SSD1306`

---

## 👤 Author
**Utkarsh Kumar** (23UEC637) — Dept. of ECE, The LNM Institute of Information Technology, Jaipur
Course: *Advanced Embedded Systems and Designs* · Guide: **Dr Deepak Nair** · November 2026
