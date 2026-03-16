# CLAUDE.md — DSHOT FC Simulator

This file provides guidance to Claude Code when working with code in this repository.

## Project Overview

A **bidirectional DSHOT flight controller simulator** running on an STM32 Nucleo-32 board. The simulator sends DSHOT300 frames to a target ESC (TwinTurboESC) and receives bidirectional eRPM telemetry on the same wire, relaying everything to a PC over USB serial for scripted test scenarios.

This is a **companion project** to [TwinTurboESC](https://github.com/GM4AJK/twinturboesc). Its purpose is bench testing — replacing a real flight controller during ESC development so that DSHOT input and bidirectional telemetry output can be exercised and verified without a flying frame.

**Target board:** STM32 Nucleo-G431KB

---

## DSHOT Protocol Reference

### Frame format (applies to DSHOT150 / 300 / 600)

```
Bit: [15:5]  [4]       [3:0]
      11-bit  telemetry  CRC
      throttle request
```

- **Throttle:** 0 = disarm, 1–47 = reserved, 48–2047 = throttle
- **Telemetry bit:** 1 = request eRPM telemetry response from ESC
- **CRC:** XOR of the three upper nibbles: `crc = (value ^ (value >> 4) ^ (value >> 8)) & 0x0F`
  where `value` is the 12-bit field `[15:4]` (throttle + telemetry bit)

### Bit timing

| Variant    | Bit period | '1' high time | '0' high time |
|------------|-----------|---------------|---------------|
| DSHOT150   | 6.67 µs   | 5.00 µs (75%) | 2.50 µs (37.5%) |
| DSHOT300   | 3.33 µs   | 2.50 µs (75%) | 1.25 µs (37.5%) |
| DSHOT600   | 1.67 µs   | 1.25 µs (75%) | 0.625 µs (37.5%) |

All bits are transmitted MSB first. The line is held low between frames.

**Frame duration:** 16 bits × bit period
**Minimum frame gap:** at least 2 µs between frames
**Typical frame rate:** 8 kHz (one frame every 125 µs)

### Timer + DMA implementation (transmit)

The standard approach for clean DSHOT transmission without CPU involvement:

1. Configure a timer in PWM mode with a fixed period matching the bit period.
2. Pre-compute a 17-element DMA buffer: 16 CCR values (one per bit, either the '1' threshold or '0' threshold) plus one trailing zero (forces line low after last bit).
3. Start DMA in one-shot mode. On DMA complete, the pin is already low; a software timer schedules the next frame.

At 170 MHz with DSHOT300 (bit period = 3.33 µs):
- Timer period (ARR) = `170 × 3.33 = 566 counts` (adjust to exact integer)
- '1' CCR = `170 × 2.50 = 425 counts`
- '0' CCR = `170 × 1.25 = 213 counts`

Recalculate for the actual MCU clock on the chosen Nucleo board.

---

## Bidirectional DSHOT (Bidir DSHOT / EDT)

Bidirectional DSHOT reuses the single DSHOT wire. After the ESC receives a frame with the **telemetry bit set**, it responds ~30 µs later by driving the same line with an inverted GCR-encoded eRPM packet. The FC must switch its pin from output to input at the right moment to receive it.

### Response timing

- ESC begins response: **≥ 30 µs** after the last bit of the DSHOT frame
- Response duration: ~30 µs at DSHOT300 speeds
- Pin direction: FC drives low between frames; ESC drives during response window

### Response encoding — GCR

The ESC encodes a 16-bit value into a 20-bit GCR stream using the standard 4b/5b table:

```
4-bit nibble → 5-bit GCR code
0x0 → 11001    0x4 → 10110    0x8 → 01110    0xC → 10011
0x1 → 11011    0x5 → 10111    0x9 → 01111    0xD → 11010
0x2 → 10010    0x6 → 11101    0xA → 11100    0xE → 01101
0x3 → 10011*   0x7 → 11111    0xB → 11001*   0xF → 11110
(* same codes differ in literature — use AM32/BLHeli_32 table as reference)
```

The 20-bit GCR stream is transmitted **inverted** (logic 0 = high, logic 1 = low) and decoded using edge timing (each bit period = 1 / (DSHOT_speed × 5/4)).

### eRPM decoding

The 16-bit payload encodes eRPM as:
```
eRPM = (1 / period_µs) × 60_000_000 / pole_pairs
period = (mantissa << exponent) µs
```
where the 16-bit value = `[15:11]` exponent (5 bits), `[10:0]` mantissa (11 bits). Zero = motor stopped.

### FC simulator behaviour (bidirectional mode)

1. Send DSHOT frame with telemetry bit = 1
2. Switch pin to input within ~25 µs of last bit
3. Capture GCR stream using timer input capture + DMA
4. Decode GCR → 16-bit eRPM value
5. Report eRPM to PC over USB serial
6. Switch pin back to output, wait for next frame window

---

## File Conventions

**Do not touch STM32CubeIDE-managed files** (`main.c`, `stm32xxxx_it.c`, `stm32xxxx_hal_msp.c`, `system_stmxxxx.c`, `.ioc`, `.project`, `.cproject`, linker script, startup file).

All application code lives in:

| File | Purpose |
|------|---------|
| `Core/Src/app.c` | Application entry points (`app_init`, `app_loop`) and all global variable definitions |
| `Core/Inc/app.h` | `extern` declarations for every global defined in `app.c`, plus public function prototypes |
| `Core/Src/dshot.c` | DSHOT TX frame build, DMA buffer management, bidirectional RX decode |
| `Core/Inc/dshot.h` | DSHOT public API |
| `Core/Src/setup.c` | Peripheral setup / GPIO / AF configuration |
| `Core/Inc/setup.h` | Prototypes for setup functions |
| `Core/Src/usb_cmd.c` | USB serial command parser — throttle set, telemetry print, scenario scripts |
| `Core/Inc/usb_cmd.h` | USB command API |

**Global variable rule:** define in `app.c`, declare `extern` in `app.h`. No globals elsewhere.

---

## Hardware Context

- **Nucleo-32:** confirm exact part — update register addresses and clock tree accordingly
- **DSHOT pin:** single GPIO, switches direction each frame cycle (output for TX, input for RX)
- **USB:** Nucleo on-board ST-LINK provides virtual COM port for PC serial control
- **Connection to TwinTurboESC:** DSHOT signal wire + common GND; no power sharing needed during bench tests

---

## Building

As your user to build and flash the Nucleo using their IDE

---

## PC Interface (USB Serial)

Simple ASCII line-protocol over USB CDC virtual COM port:

| Command | Action |
|---------|--------|
| `T <0-2047>` | Set throttle value |
| `D <0\|1>` | Disarm (0) / arm (1) |
| `R` | Print last received eRPM |
| `S` | Stream eRPM continuously |
| `X` | Stop streaming |

Python scripts in `scripts/` drive automated test scenarios (ramp-up, step response, etc.) and log telemetry to CSV.

---

## Development Phases

| Phase | Status | Description |
|-------|--------|-------------|
| 1 | **DONE** | DSHOT300 transmit — 17-element DMA buffer via TIM1 CH1 (PA8, AF6). Verified on scope: correct 1.25 µs / 2.5 µs pulses, full throttle range 0–2047 |
| 2 | **DONE** | PC control — ASCII command parser over LPUART1 (ST-LINK VCP). T/D/R/S/X commands working. Reads RDR directly to avoid HAL state issues |
| 3 | **NEXT** | Bidirectional RX — switch PA8 to input ~25 µs after last TX bit, capture GCR stream via input capture + DMA, decode 4b/5b → 16-bit eRPM, report over serial |
| 4 | | Scripted scenarios — Python ramp/step scripts driving throttle and logging eRPM to CSV |
| 5 | | DSHOT150 / DSHOT600 variant support |

### Phase 3 plan
- Use a one-shot timer (e.g. TIM2) to fire an interrupt ~25 µs after the last DSHOT TX bit, at which point PA8 is switched to input
- Configure a second timer in input capture mode with DMA to timestamp all edges of the GCR stream
- GCR bit period = 1 / (300 kHz × 5/4) = 2.67 µs; capture 21 edges (20-bit stream + 1 idle)
- Decode edge deltas → bit stream → 4× 5-bit GCR codes → 4× 4-bit nibbles → 16-bit eRPM value
- Switch PA8 back to AF output before the next TX frame

---

## Key Register Areas

Board confirmed: **STM32 Nucleo-G431KB**, 170 MHz.

- **Timer (TX):** TIM1 CH1, PA8 AF6, PWM mode, 17-element DMA buffer (DMA1 Ch2, TIM1_CH1 request). ARR=565, CCR1=425/'1', CCR0=213/'0'
- **Timer (RX direction switch):** one-shot timer TBD — fires ~25 µs after TX frame end to switch PA8 to input
- **Timer (RX capture):** input capture timer TBD — edge timestamps via DMA for GCR decode
- **GPIO:** PA8 — AF6 (TIM1 CH1) for TX, floating input for RX window
- **UART:** LPUART1 via ST-LINK VCP (BSP COM1, `hcom_uart[0]`). RDR read directly for RX polling
- **DMA:** DMA1 Ch2 for DSHOT TX CCR writes; second channel TBD for RX input capture

---

## Companion Project

TwinTurboESC: https://github.com/GM4AJK/twinturboesc
DSHOT spec reference is in `Docs/` of that repo. Bidirectional behaviour follows AM32 / BLHeli_32 implementation conventions.
