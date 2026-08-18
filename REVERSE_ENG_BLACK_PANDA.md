# Black Panda Firmware Reverse-Engineering Notes

This document summarizes hardware behavior inferred from the last Panda firmware
revision that still supported Black Panda. It describes MCU pins configured by
software; it is not a substitute for a complete schematic or PCB netlist.
Fixed-function connections such as power, ground, reset, SWD, and crystal pins
are outside the GPIO configuration files.

## Source revision and support status

Black Panda support was removed from the current firmware by commit `3d272335`
(`Deprecate white and black pandas (#2227)`). This review therefore uses its
parent, commit `f849893bdcfc6cd05d4547d64d2802b5a83f409c`, as the last revision
with `board/boards/black.h` present.

- Board: Black Panda (`HW_TYPE_BLACK_PANDA`, hardware type `0x03`)
- MCU family: STM32F4, using the STM32F413 definitions
- CAN peripheral: bxCAN; CAN FD is not supported
- Harness: supported
- SPI host interface: disabled for Black Panda
- Fan: not present

These notes describe historical firmware behavior and should not be assumed to
match current Red, Tres, or Cuatro hardware.

## Clocking

- External high-speed crystal (HSE/XTAL): **16 MHz**
- PLL M divider: 8
- PLL N multiplier: 96
- PLL P divider: 2
- PLL Q divider: 4
- PLL VCO: 16 MHz / 8 * 96 = 192 MHz
- System/AHB clock: 192 MHz / 2 = 96 MHz
- APB1 clock: 48 MHz
- APB2 clock: 48 MHz
- USB clock: 192 MHz / 4 = 48 MHz

Clock configuration is implemented in the historical
`board/stm32f4/clock.h`.

## Firmware-configured pins

### USB, sensing, harness, GPS, and control

| MCU pin | Firmware signal or function | Configuration | Notes |
| --- | --- | --- | --- |
| PA11 | `USB_DM` | AF10, USB OTG FS | USB D- |
| PA12 | `USB_DP` | AF10, USB OTG FS | USB D+ |
| PB1 | USB load-switch enable | Output, active-low | Driven low to turn the USB load switch on; also sampled during board detection |
| PC0 | `PANDA_SBU1` | ADC1 channel 10, then digital input | Harness orientation and active-low ignition detection |
| PC2 | `VOLT_S` | ADC1 channel 12 | Input voltage sense; ADC voltage is multiplied by 11 |
| PC3 | `PANDA_SBU2` | ADC1 channel 13, then digital input | Harness orientation and active-low ignition detection |
| PC5 | Legacy GPS mode/control | Output low | Used with PC12 to leave GPS disabled in the final Black Panda firmware |
| PC10 | `OBD_SBU1_RELAY` | Open-drain output, active-low | Harness relay control |
| PC11 | `OBD_SBU2_RELAY` | Open-drain output, active-low | Harness relay control |
| PC12 | Legacy GPS load-switch enable | Output low | GPS load switch off in normal firmware and bootloader |

The final Black Panda code only drives the GPS pins low. Earlier history shows
PC12 as the GPS load-switch enable and PC5 as the companion GPS mode/boot
control. They are retained here because the last supported firmware still
configures both pins.

### CAN

| MCU pin | Firmware signal or function | Configuration | Notes |
| --- | --- | --- | --- |
| PA0 | CAN transceiver 3 enable | Output, active-low | Enables the CAN3 transceiver |
| PA8 | `CAN3_RX` | AF11 | bxCAN controller 3 receive |
| PA15 | `CAN3_TX` | AF11 | bxCAN controller 3 transmit |
| PB5 | `CAN2_RX` | AF9 or input/disabled | Normal CAN2 path |
| PB6 | `CAN2_TX` | AF9 or input/disabled | Normal CAN2 path |
| PB8 | `CAN1_RX` | AF8 | bxCAN controller 1 receive |
| PB9 | `CAN1_TX` | AF8 | bxCAN controller 1 transmit |
| PB10 | CAN transceiver 4 enable | Output, active-low | Enables the alternate/OBD CAN2 transceiver |
| PB12 | `CAN2_RX` | AF9 or input/disabled | Alternate/OBD CAN2 path |
| PB13 | `CAN2_TX` | AF9 or input/disabled | Alternate/OBD CAN2 path |
| PC1 | CAN transceiver 1 enable | Output, active-low | Enables the CAN1 transceiver |
| PC13 | CAN transceiver 2 enable | Output, active-low | Enables the normal CAN2 transceiver |

### LEDs

All three LED outputs are open-drain and active-low.

| MCU pin | Signal |
| --- | --- |
| PC6 | `LED_BLUE` |
| PC7 | `LED_GREEN` |
| PC9 | `LED_RED` |

## Board identification

Unlike the H7 board-ID bit fields, the STM32F4 detector identifies several
legacy Panda models by probing shared pins with temporary pulls. Black Panda is
the fallback when none of the earlier model tests match.

The detection order is:

1. Drive PC14 and PC5 high to make legacy ESP/GPS-dependent detection possible.
2. Probe PB1 and PB7 with pull-ups; both low identifies Dos.
3. Probe PA4 through PA7 with pull-downs; any high identifies White Panda.
4. Probe PA13 with a pull-down; high was the deprecated Grey Panda case.
5. Probe PB15 with a pull-up; low was the deprecated Uno case.
6. Otherwise select Black Panda (`HW_TYPE_BLACK_PANDA`).
7. Restore PA13 to AF0/SWJ so SWD continues to work.

| MCU pin | Detection role | Runtime reuse on Black Panda |
| --- | --- | --- |
| PC14 | Detection setup output | Left as configured by the detector |
| PC5 | Detection setup output | Subsequently driven low for GPS off |
| PB1 | Dos detection probe | USB load-switch enable |
| PB7 | Dos detection probe | No Black Panda runtime assignment in the board definition |
| PA4 | White detection probe | No Black Panda runtime assignment |
| PA5 | White detection probe | No Black Panda runtime assignment |
| PA6 | White detection probe | No Black Panda runtime assignment |
| PA7 | White detection probe | No Black Panda runtime assignment |
| PA13 | Deprecated Grey detection probe | Restored to `SWDIO`/AF0 after detection |
| PB15 | Deprecated Uno detection probe | No Black Panda runtime assignment |

## Harness orientation and ignition detection

Orientation detection uses both SBU inputs:

- PC0 is `PANDA_SBU1`, sampled on ADC1 channel 10.
- PC3 is `PANDA_SBU2`, sampled on ADC1 channel 13.
- The threshold is half of the 3.3 V analog supply: 1650 mV.

The decision implemented by the historical harness driver is equivalent to:

```c
if ((sbu1_mV < 1650U) || (sbu2_mV < 1650U)) {
  if (sbu1_mV < sbu2_mV) {
    status = HARNESS_STATUS_FLIPPED;
  } else {
    status = HARNESS_STATUS_NORMAL;
  }
} else {
  status = HARNESS_STATUS_NC;
}
```

The firmware does not sample orientation while a relay is driven. After each
ADC measurement, PC0 and PC3 are returned to digital-input mode because the
source notes that the pins are not 5 V tolerant in ADC mode.

Ignition is an active-low input selected by orientation:

| Harness state | Ignition input |
| --- | --- |
| Normal | PC0 / `PANDA_SBU1` |
| Flipped | PC3 / `PANDA_SBU2` |
| Not connected | Ignition false |

The orientation also changes the relay mapping and which physical CAN2 path is
active.

## CAN2 routing

CAN2 is multiplexed between two pin/transceiver pairs:

- Normal path: PB5/PB6, enabled by active-low PC13
- Alternate/OBD path: PB12/PB13, enabled by active-low PB10

Only one path is enabled at a time. The unused pair is placed in input mode.
The choice depends on the requested CAN mode and whether the harness is flipped.

CAN1 always uses PB8/PB9 with transceiver enable PC1. CAN3 always uses PA8/PA15
with transceiver enable PA0.

## Input voltage measurement

PC2 is sampled as ADC1 channel 12. The firmware assumes an 11:1 divider and
reports:

```text
input_voltage_mV = ADC_channel_12_mV * 11
```

No board-current measurement is implemented for Black Panda.

## Soft-flasher-only UART

These pins are configured by the soft flasher, not by the normal Black Panda
application:

| MCU pin | Signal | Configuration |
| --- | --- | --- |
| PA2 | `USART2_TX` | AF7 |
| PA3 | `USART2_RX` | AF7 |

The common STM32F4 code also contains optional SPI1 setup on PA4 through PA7,
but Black Panda declares `has_spi = false`, so it is not enabled as the Black
Panda host interface.

## Pin-count summary

- 25 unique pins have a normal Black Panda runtime role, including pins reused
  after detection.
- 8 additional pins are used only for model detection.
- 2 additional pins are used by the soft-flasher USART.
- Total unique software-referenced pins covered here: 35.

## Historical primary source files

All paths below refer to commit
`f849893bdcfc6cd05d4547d64d2802b5a83f409c`:

- `board/boards/black.h`: Black Panda board definition, CAN routing, transceiver
  controls, harness assignments, LEDs, GPS shutdown, and USB load switch
- `board/stm32f4/board.h`: legacy STM32F4 board detection
- `board/stm32f4/peripherals.h`: USB, CAN1, UART, and optional SPI pin setup
- `board/stm32f4/clock.h`: 16 MHz HSE and 96 MHz system-clock setup
- `board/stm32f4/lladc.h`: ADC conversion and millivolt scaling
- `board/drivers/harness.h`: harness orientation, ignition, and relay behavior
- `board/drivers/led.h`: LED initialization and active-low operation
- `board/flasher.h`: soft-flasher peripheral initialization
