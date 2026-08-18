# Red Panda Firmware Reverse-Engineering Notes

This document summarizes hardware behavior inferred from the Red Panda firmware.
It describes MCU pins configured by software; it is not a substitute for the
complete schematic or PCB netlist. Fixed-function connections such as power,
ground, reset, SWD, and crystal pins are outside the GPIO configuration files.

## Hardware and clocking

- Board: Red Panda (`HW_TYPE_RED_PANDA`, hardware type `0x07`)
- MCU family: STM32H7
- External high-speed crystal (HSE/XTAL): **25 MHz**
- PLL input: 25 MHz / 5 = 5 MHz
- System clock: 5 MHz * 48 = 240 MHz
- FDCAN kernel clock: 240 MHz / 3 = 80 MHz

Clock configuration is implemented in `board/stm32h7/clock.h`.

## Firmware-configured pins

### USB, sensing, harness, and control

| MCU pin | Firmware signal or function | Configuration | Notes |
| --- | --- | --- | --- |
| PA1 | `PANDA_SBU2` | ADC1 channel 17, then digital input | Harness orientation and active-low ignition detection |
| PA11 | `USB_DM` | AF10, USB OTG FS | USB D- |
| PA12 | `USB_DP` | AF10, USB OTG FS | USB D+ |
| PB1 | `5VOUT_S` | Analog | 5 V output sense; configured but not sampled by the current Red Panda board code |
| PB14 | USB load-switch control | Open-drain output with pull-up | Marked obsolete for Red Panda and driven high |
| PC4 | `PANDA_SBU1` | ADC1 channel 4, then digital input | Harness orientation and active-low ignition detection |
| PC10 | `OBD_SBU1_RELAY` | Open-drain output, active-low | Harness relay control |
| PC11 | `OBD_SBU2_RELAY` | Open-drain output, active-low | Harness relay control |
| PF11 | `VOLT_S` | ADC1 channel 2 | Input voltage sense; ADC result is multiplied by 11 |

### CAN

| MCU pin | Firmware signal or function | Configuration | Notes |
| --- | --- | --- | --- |
| PB3 | CAN transceiver 2 enable | Output, active-low | Enables the normal FDCAN2 path |
| PB4 | CAN transceiver 4 enable | Output, active-low | Enables the alternate/OBD FDCAN2 path |
| PB5 | `FDCAN2_RX` | AF9 or analog | Normal CAN2 path |
| PB6 | `FDCAN2_TX` | AF9 or analog | Normal CAN2 path |
| PB8 | `FDCAN1_RX` | AF9 | CAN controller 1 receive |
| PB9 | `FDCAN1_TX` | AF9 | CAN controller 1 transmit |
| PB12 | `FDCAN2_RX` | AF9 or analog | Alternate CAN2 path |
| PB13 | `FDCAN2_TX` | AF9 or analog | Alternate CAN2 path |
| PD7 | CAN transceiver 3 enable | Output, active-low | Initially sampled as board-ID bit `ID2[3]` |
| PG9 | `FDCAN3_RX` | AF2 | CAN controller 3 receive |
| PG10 | `FDCAN3_TX` | AF2 | CAN controller 3 transmit |
| PG11 | CAN transceiver 1 enable | Output, active-low | Enables the FDCAN1 transceiver |

### LEDs

All three LED outputs are open-drain and active-low.

| MCU pin | Signal |
| --- | --- |
| PE2 | `LED_BLUE` |
| PE3 | `LED_GREEN` |
| PE4 | `LED_RED` |

### Board identification

The detection routine temporarily configures these pins as inputs with pull-ups.
Red Panda is selected when the four-bit `ID1` value is zero.

| MCU pin | Signal |
| --- | --- |
| PF7 | `ID1[0]` |
| PF8 | `ID1[1]` |
| PF9 | `ID1[2]` |
| PF10 | `ID1[3]` |
| PD4 | `ID2[0]` |
| PD5 | `ID2[1]` |
| PD6 | `ID2[2]` |
| PD7 | `ID2[3]`, later reused as CAN transceiver 3 enable |

### Soft-flasher-only UART

These pins are configured by the soft flasher, not the normal application.

| MCU pin | Signal | Configuration |
| --- | --- | --- |
| PA2 | `USART2_TX` | AF7 |
| PA3 | `USART2_RX` | AF7 |

## Harness orientation detection

Orientation detection uses both SBU inputs; PA1 does not determine orientation by
itself:

- PC4 is `PANDA_SBU1`, read through ADC1 channel 4.
- PA1 is `PANDA_SBU2`, read through ADC1 channel 17.
- The connection threshold is half of the 3.3 V analog supply: 1650 mV.

The decision implemented in `board/drivers/harness.h` is equivalent to:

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

After the ADC measurements, both SBU pins are returned to digital-input mode.
The source notes that the pins are not 5 V tolerant while in ADC mode.

Ignition is then treated as an active-low digital signal from the pin selected by
the detected orientation:

| Harness state | Ignition input |
| --- | --- |
| Normal | PC4 / `PANDA_SBU1` |
| Flipped | PA1 / `PANDA_SBU2` |

The orientation also changes the relay mapping and which physical FDCAN2 path is
active.

## FDCAN2 routing

FDCAN2 can be routed through either of two pin/transceiver pairs:

- PB5/PB6 with active-low enable PB3
- PB12/PB13 with active-low enable PB4

Only one path is enabled at a time. The unused pin pair is placed in analog mode.
The choice depends on the requested CAN mode and whether the harness is flipped.

## Primary source files

- `board/boards/red.h`: Red Panda board definition, pin assignments, CAN routing,
  harness configuration, voltage sensing, and LEDs
- `board/stm32h7/board.h`: H7 hardware-ID detection
- `board/stm32h7/peripherals.h`: common H7 USB and FDCAN pin setup
- `board/stm32h7/clock.h`: HSE and PLL configuration
- `board/drivers/harness.h`: harness orientation, ignition, and relay behavior
- `board/drivers/led.h`: LED initialization and active-low operation
- `board/flasher.h`: soft-flasher peripheral initialization
