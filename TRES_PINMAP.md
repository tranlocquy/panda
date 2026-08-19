# TRES pin map — STM32H725ZGT6 LQFP-144

This document maps the GPIO and dedicated signals used by the TRES firmware to
physical leads on the **STM32H725ZGT6, LQFP-144 (20 mm x 20 mm)** package.

`Pkg` is the physical LQFP package lead number. The FDCAN pins below are the
MCU-side digital TX/RX signals connected to external CAN transceivers; they are
not the vehicle-side CANH/CANL signals.

Package numbers and alternate functions were checked against:

- [ST STM32H725ZG product page](https://www.st.com/en/microcontrollers-microprocessors/stm32h725zg.html)
- [STM32H725xE/G data sheet, DS13311](https://www.st.com/resource/en/datasheet/stm32h725ig.pdf)
- [TRES board definition](board/boards/tres.h)
- [Shared STM32H7 peripheral pin configuration](board/stm32h7/peripherals.h)

> **Important direction correction:** package lead 122, PG9, is
> `FDCAN3_TX`. Package lead 123, PG10, is `FDCAN3_RX`.

## CAN FD

| Pkg | MCU pad | TRES signal | Firmware configuration |
| ---: | --- | --- | --- |
| 136 | PB8 | `FDCAN1_RX` | AF9, MCU input |
| 137 | PB9 | `FDCAN1_TX` | AF9, MCU output |
| 132 | PB5 | `FDCAN2_RX`, path A | AF9 when selected; analog/no-pull otherwise |
| 133 | PB6 | `FDCAN2_TX`, path A | AF9 when selected; analog/no-pull otherwise |
| 66 | PB10 | Path-A transceiver enable | GPIO output, active-low; transceiver request 2 |
| 72 | PB12 | `FDCAN2_RX`, path B | AF9 when selected; analog/no-pull otherwise |
| 73 | PB13 | `FDCAN2_TX`, path B | AF9 when selected; analog/no-pull otherwise |
| 67 | PB11 | Path-B transceiver enable | GPIO output, active-low; transceiver request 4 |
| 122 | PG9 | **`FDCAN3_TX`** | AF2, MCU output |
| 123 | PG10 | **`FDCAN3_RX`** | AF2, MCU input |
| 124 | PG11 | CAN transceiver request 1 enable | GPIO output, active-low |
| 121 | PD7 | CAN transceiver request 3 enable | Active-low; first sampled as `ID2[3]` during board detection |

PG11 and PD7 are firmware-coupled. If either logical transceiver request 1 or
3 is enabled, firmware drives **both** physical enable outputs low.

### FDCAN2 path selection

| Harness state | CAN mode | Selected FDCAN2 pins | Active enable |
| --- | --- | --- | --- |
| Normal or not connected | Normal | PB5 RX / PB6 TX | PB10 low |
| Flipped | Normal | PB12 RX / PB13 TX | PB11 low |
| Normal or not connected | OBD | PB12 RX / PB13 TX | PB11 low |
| Flipped | OBD | PB5 RX / PB6 TX | PB10 low |

The unselected FDCAN2 GPIO pair is placed in analog mode with no pull.

### Logical CAN bus mapping

| Harness state | Logical bus 0 | Logical bus 2 |
| --- | --- | --- |
| Normal or not connected | FDCAN1: PB8/PB9 | FDCAN3: PG10 RX / PG9 TX |
| Flipped | FDCAN3: PG10 RX / PG9 TX | FDCAN1: PB8/PB9 |

The harness orientation changes the logical bus numbering; it does not move
the physical FDCAN1 or FDCAN3 pins.

## USB, SPI, and UART

| Pkg | MCU pad | Signal | Firmware use |
| ---: | --- | --- | --- |
| 100 | PA11 | USB D- | AF10, Panda USB device |
| 101 | PA12 | USB D+ | AF10, Panda USB device |
| 90 | `VDD50USB` | USB regulator supply | Dedicated supply lead, not GPIO |
| 91 | `VDD33USB` | USB 3.3 V supply | Dedicated supply lead, not GPIO |
| 61 | PE11 | `SPI4_NSS` | AF5, active-low input to Panda |
| 62 | PE12 | `SPI4_SCK` | AF5, clock input from host controller |
| 63 | PE13 | `SPI4_MISO` | AF5, Panda output to host controller |
| 64 | PE14 | `SPI4_MOSI` | AF5, Panda input from host controller |
| 57 | PE7 | `UART7_RX` | AF7, input from SOM, 115200 bit/s |
| 58 | PE8 | `UART7_TX` | AF7, output to SOM, 115200 bit/s |
| 39 | PA2 | `USART2_TX` | Muxed only by Panda soft-flasher code |
| 40 | PA3 | `USART2_RX` | Soft-flasher mode; harness relay in the normal application |

TRES sets `.has_spi = true`, so normal Panda firmware and the Panda soft
flasher initialize both USB and the SPI4 Panda host protocol.

The soft flasher muxes PA2/PA3 to USART2, but this firmware does not enable a
USART2 clock, UART driver, flashing protocol, or log output there. Consequently,
PA2/PA3 do **not** provide a working Panda UART flashing interface. The factory
STM32 system-memory ROM is a separate execution environment and can configure
its own bootloader interfaces.

USB device firmware does not use the PA9 VBUS-sense or PA10 USB-ID alternate
functions.

## SOM control and harness

| Pkg | MCU pad | TRES signal | Firmware configuration |
| ---: | --- | --- | --- |
| 30 | **PC2_C** | SOM status/activity | Internally switched to logical PC2; input with pull-down; high means active |
| 37 | PA0 | SOM `BOOTKICK_N` | Push-pull GPIO output, active-low |
| 111 | PC12 | SOM `RESET_N` | Push-pull GPIO output, active-low |
| 38 | PA1 | `PANDA_SBU2` | ADC1_INP17 during detection; flipped-orientation ignition input |
| 47 | PC4 | `PANDA_SBU1` | ADC1_INP4 during detection; normal-orientation ignition input |
| 97 | PA8 | `OBD_SBU1_RELAY` | Open-drain GPIO output; low energizes the relay |
| 40 | PA3 | `OBD_SBU2_RELAY` | Open-drain GPIO output; low energizes the relay |

The LQFP-144 external package pad is named **PC2_C**, not plain PC2. The pad is
connected to logical GPIOC2 through the STM32's internal analog switch. TRES
firmware accesses GPIOC2 and leaves the switch in its closed/default state.

### Harness orientation and relay roles

| Harness state | Ignition input | Ignition-test relay | Drive/intercept relay |
| --- | --- | --- | --- |
| Normal | PC4 / SBU1 | PA8 | PA3 |
| Flipped | PA1 / SBU2 | PA3 | PA8 |
| Not connected | Ignition false | PA3 mapping selected | Drive/intercept forced off |

Ignition is active-low. During orientation detection, firmware temporarily
samples PA1 and PC4 with ADC1. TRES uses a 900 mV orientation threshold
(`avdd_mV / 2`, where `avdd_mV` is 1800 mV):

- both SBU inputs at or above 900 mV: harness not connected;
- at least one below 900 mV and PC4 lower than PA1: flipped;
- otherwise: normal.

Orientation sampling is skipped while either relay is driven.

## Fan, IR, siren, and generated clocks

| Pkg | MCU pad | TRES signal | Firmware configuration |
| ---: | --- | --- | --- |
| 95 | PC8 | `FAN_PWM` | AF2, TIM3_CH3 PWM, approximately 25 kHz |
| 96 | PC9 | `IR_PWM` | AF2, TIM3_CH4 PWM, approximately 25 kHz |
| 114 | PD2 | Fan tachometer | GPIO/EXTI2 input, both edges; no internal pull |
| 115 | PD3 | Shared fan/IR power gate | Push-pull GPIO output, active-high when fan or IR is enabled |
| 109 | PC10 | `I2C5_SDA` | AF4, open-drain; no internal pull-up |
| 110 | PC11 | `I2C5_SCL` | AF4, open-drain; no internal pull-up |
| 43 | PA4 | `DAC1_OUT1` | Intended DMA-driven siren waveform output |
| 44 | PA5 | `DAC1_OUT2` | Intended siren midpoint/reference output |
| 74 | PB14 | `TIM1_CH2N` | AF1 generated clock output |
| 75 | PB15 | `TIM8_CH3N` | AF3 phase-staggered generated clock output |
| 25 | PH0-OSC_IN | HSE input | 25 MHz external crystal/clock |
| 26 | PH1-OSC_OUT | HSE output | 25 MHz external crystal |

PC10/PC11 require external I2C pull-ups. The fake-siren codec address is `0x10`.

The siren driver enables DAC1 channels 1 and 2, but does not explicitly change
PA4/PA5 to GPIO analog mode. Early GPIO initialization otherwise leaves them as
inputs, so these should be treated as intended peripheral pads with an explicit
firmware-configuration caveat.

The default PB14/PB15 clock timing uses a 2 ms compare interval in a 50 ms
period. PB15 is phase-staggered relative to PB14. Host request `0xE6` can change
the timer parameters at runtime. TRES calls `clock_source_init(false)`, which
deliberately avoids routing TIM1_CH1 onto PA8 because PA8 is a harness relay.

## LEDs and voltage sense

| Pkg | MCU pad | Signal | Firmware configuration |
| ---: | --- | --- | --- |
| 1 | PE2 | Blue LED | Open-drain GPIO output, active-low |
| 2 | PE3 | Green LED | Open-drain GPIO output, active-low |
| 3 | PE4 | Red LED | Open-drain GPIO output, active-low |
| 52 | PF11 | `VOLT_S` | ADC1_INP2 analog input; returned measurement multiplied by 11 |

TRES has no implemented firmware current-sense input.

## Board identification override

The `TRES_FORCE` branch intentionally bypasses the hardware-ID straps.
`detect_board_type()` does not sample PF7-PF10 or PD4-PD7; it directly assigns
`HW_TYPE_TRES` and `board_tres`. This applies to both the bootstub and the normal
application.

The table below records the original upstream strap assignment for hardware
reference. These inputs are not sampled by the forced-TRES firmware.

| Pkg | MCU pad | ID signal | TRES value or later use |
| ---: | --- | --- | --- |
| 21 | PF7 | `ID1[0]` | 0 |
| 22 | PF8 | `ID1[1]` | 1 |
| 23 | PF9 | `ID1[2]` | 0 |
| 24 | PF10 | `ID1[3]` | 0 |
| 116 | PD4 | `ID2[0]` | No later firmware role |
| 117 | PD5 | `ID2[1]` | No later firmware role |
| 120 | PD6 | `ID2[2]` | No later firmware role |
| 121 | PD7 | `ID2[3]` | Not sampled; used as an active-low CAN enable output |

Without the override, upstream board detection selects TRES when
`ID1 == 0b0010` and `ID2 != 0b0011`; `ID2 == 3` normally has priority and
selects Cuatro. None of those conditions affect this forced build.

## Reset and debug

| Pkg | MCU pad | Signal | Firmware state |
| ---: | --- | --- | --- |
| 27 | `NRST` | MCU reset | Dedicated reset pad, not GPIO |
| 135 | `BOOT0` | MCU boot strap / VPP | Dedicated input, not GPIO |
| 102 | PA13 | SWDIO/JTMS | AF0 retained by early GPIO initialization |
| 107 | PA14 | SWCLK/JTCK | AF0 retained by early GPIO initialization |
| 108 | PA15 | JTDI | Left in AF0, but complete JTAG is not retained |
| 130 | PB3 | SWO/JTDO | Changed to a plain GPIO input with no pull |
| 131 | PB4 | NJTRST | Changed to a plain GPIO input with no pull |

The practical retained debug interface is two-wire SWD on PA13/PA14 plus NRST.

The values `STM_RST_N = 124` and `STM_BOOT0 = 134` in
[`scripts/reflash_internal_panda.py`](scripts/reflash_internal_panda.py) are
Linux host GPIO identifiers, not STM32 package lead numbers. The actual MCU
package leads are NRST lead 27 and BOOT0 lead 135.

## Power saving and debug STOP wake pins

Normal TRES power saving uses shallow `WFI`; automatic production entry into
deep STOP mode is limited to Cuatro. A debug build can nevertheless call the
generic deep-STOP routine.

| Pkg | MCU pad | Debug STOP configuration |
| ---: | --- | --- |
| 38 | PA1 | SBU2 EXTI1, both edges |
| 47 | PC4 | SBU1 EXTI4, both edges |
| 136 | PB8 | FDCAN1_RX EXTI8, falling edge |
| 132 | PB5 | FDCAN2_RX EXTI5, falling edge |
| 82 | PD12 | EXTI12, falling edge; Cuatro-oriented FDCAN3 mapping |

PD12 has no normal TRES signal. This generic STOP map is incomplete for TRES:
actual TRES FDCAN3_RX is PG10, package lead 123, and the alternate FDCAN2 RX is
PB12, package lead 72. Neither is armed by the generic deep-STOP routine.

## Pins intentionally not used by current TRES firmware

- PB0, package lead 49, has a historical `5VOUT_S` association but is not
  configured or read by current TRES firmware.
- PA9's USB VBUS-sense and PA10's USB-ID alternate functions are not used by
  the Panda device-mode USB implementation.
- The LSE/RTC oscillator pins are not configured by current firmware.
- No PWR wakeup pin is configured; deep-STOP wake uses EXTI instead.

## Hardware-design scope

This is a firmware signal map, not a complete schematic or power-pin connection
plan. A board using the STM32H725ZGT6 must still connect every VDD, VSS, VDDA,
VREF, VCAP, SMPS, USB-supply, regulator, reset, and bypass pin according to the
ST data sheet and reference design requirements.

## Firmware references

- [`board/boards/tres.h`](board/boards/tres.h)
- [`board/stm32h7/peripherals.h`](board/stm32h7/peripherals.h)
- [`board/stm32h7/board.h`](board/stm32h7/board.h)
- [`board/drivers/harness.h`](board/drivers/harness.h)
- [`board/drivers/clock_source.h`](board/drivers/clock_source.h)
- [`board/drivers/fake_siren.h`](board/drivers/fake_siren.h)
- [`board/sys/power_saving.h`](board/sys/power_saving.h)
- [`board/main.c`](board/main.c)
