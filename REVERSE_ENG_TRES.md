# Tres Firmware Reverse-Engineering Notes

This document summarizes the Tres hardware behavior inferred from the current
Panda firmware. It describes signals that software configures or uses; it is not
a substitute for the Tres schematic, PCB netlist, or STM32H725 datasheet. Where
the repository does not name a physical PCB net, the register-level function is
reported without guessing the board-level connection.

## Identity and board selection

`Tres` is a firmware board identity/code name, not a runtime operating mode.
Red Panda, Tres, and Cuatro use the same H7 firmware image, and the firmware
selects a board definition from hardware-ID straps during startup.
`Tres` and `Cuatro` are Spanish for “three” and “four”; the repository uses
those spellings as hardware-profile names but does not document a deeper naming
origin. (`Cuantro` is not the identifier used in the code.)

- Board identity: `HW_TYPE_TRES` (`0x09`)
- MCU family: STM32H7; the build targets STM32H725 definitions
- Board definition: `board/boards/tres.h`
- Board detection: `board/stm32h7/board.h`
- Host transports: USB device and SPI4 peripheral (`has_spi = true`)
- Harness and fan: present
- Cuatro is a separate H7 board profile (`HW_TYPE_CUATRO`, `0x0A`), not another
  name for Tres.

Tres is selected when `ID1 == 2`, provided `ID2 != 3`; `ID2 == 3` has priority
and selects Cuatro.

## Clocking

- External HSE/XTAL: **25 MHz** on the fixed PH0/PH1 oscillator pins
- PLL input: 25 MHz / 5 = 5 MHz
- CPU/system clock: 5 MHz * 48 = 240 MHz
- AXI clock: 120 MHz
- APB1/APB2 peripheral clock: 60 MHz
- APB1/APB2 timer clock: 120 MHz
- FDCAN kernel clock: PLL1Q = 80 MHz
- USB kernel clock: internal HSI48 = 48 MHz

The 25 MHz crystal clocks the MCU and FDCAN PLL. USB does not derive its kernel
clock from that crystal; firmware selects HSI48 for USB.

## Firmware-used pin map

### Host communication and debug

| MCU pin | Firmware signal/function | Configuration | Direction and notes |
| --- | --- | --- | --- |
| PA11 | `USB_DM` | AF10, OTG1 FS | USB D-; STM32 is a USB device |
| PA12 | `USB_DP` | AF10, OTG1 FS | USB D+; STM32 is a USB device |
| PE11 | `SPI4_NSS` | AF5, very-high speed | Active-low select input from the external SPI controller |
| PE12 | `SPI4_SCK` | AF5, very-high speed | Clock input from the external SPI controller |
| PE13 | `SPI4_MISO` | AF5, very-high speed | Panda to host |
| PE14 | `SPI4_MOSI` | AF5, very-high speed | Host to Panda |
| PE7 | `UART7_RX` | AF7 | SOM debug receive, 115200 baud |
| PE8 | `UART7_TX` | AF7 | SOM debug transmit, 115200 baud |

USB uses the H7 OTG-HS controller with its embedded full-speed PHY. There are
no ULPI pins configured. SPI4 is initialized because Tres sets `has_spi = true`;
the Panda is the SPI peripheral and the SOM/external processor is the controller.

### Harness, ignition, and SOM control

| MCU pin | Firmware signal/function | Configuration | Active level and notes |
| --- | --- | --- | --- |
| PA0 | SOM `BOOTKICK` | GPIO output | Active-low |
| PA1 | `PANDA_SBU2` | ADC1 channel 17, then digital input | Orientation input; active-low ignition when harness is flipped |
| PA3 | `OBD_SBU2_RELAY` | Open-drain GPIO output | Active-low relay; reused as USART2 RX in the soft flasher |
| PA8 | `OBD_SBU1_RELAY` | Open-drain GPIO output | Active-low relay |
| PC2 | SOM status/activity | Input with internal pull-down | High is treated as SOM activity/alive |
| PC4 | `PANDA_SBU1` | ADC1 channel 4, then digital input | Orientation input; active-low ignition in normal orientation |
| PC12 | SOM reset | GPIO output | Active-low |

The harness relay outputs are released by writing `1` and energized by writing
`0`. Their logical roles swap when the USB-C harness orientation is flipped.

### CAN and transceiver control

| MCU pin | Firmware signal/function | Configuration | Notes |
| --- | --- | --- | --- |
| PB5 | `FDCAN2_RX`, path A | AF9 when selected; analog otherwise | Multiplexed with PB12/PB13 path |
| PB6 | `FDCAN2_TX`, path A | AF9 when selected; analog otherwise | Multiplexed with PB12/PB13 path |
| PB8 | `FDCAN1_RX` | AF9 | Fixed FDCAN1 receive pin |
| PB9 | `FDCAN1_TX` | AF9 | Fixed FDCAN1 transmit pin |
| PB10 | Transceiver 2 enable | GPIO output, active-low | Associated with PB5/PB6 FDCAN2 path |
| PB11 | Transceiver 4 enable | GPIO output, active-low | Associated with PB12/PB13 FDCAN2 path |
| PB12 | `FDCAN2_RX`, path B | AF9 when selected; analog otherwise | Multiplexed with PB5/PB6 path |
| PB13 | `FDCAN2_TX`, path B | AF9 when selected; analog otherwise | Multiplexed with PB5/PB6 path |
| PD7 | Transceiver request 3 enable output | GPIO output, active-low after ID sampling | Driven together with PG11 after requests 1/3 are combined |
| PG9 | `FDCAN3_RX` | AF2 | Fixed FDCAN3 receive pin |
| PG10 | `FDCAN3_TX` | AF2 | Fixed FDCAN3 transmit pin |
| PG11 | Transceiver request 1 enable output | GPIO output, active-low | Driven together with PD7 after requests 1/3 are combined |

Logical transceiver requests 1 and 3 are combined in software: if either is
enabled, firmware drives both PG11 and PD7 low. PB10 and PB11 independently
control the two physical FDCAN2 paths.

### Fan, infrared illumination, siren, and generated clocks

| MCU pin | Firmware signal/function | Configuration | Notes |
| --- | --- | --- | --- |
| PA4 | `DAC1_OUT1` | DAC peripheral use is implicit | DMA-generated fake-siren waveform; GPIO is not explicitly placed in analog mode |
| PA5 | `DAC1_OUT2` | DAC peripheral use is implicit | Held at midscale for the fake-siren path; GPIO is not explicitly placed in analog mode |
| PB14 | Clock-source output | AF1, `TIM1_CH2N` | Complementary timer output; nominal 2 ms pulse every 50 ms |
| PB15 | Clock-source output | AF3, `TIM8_CH3N` | Second phase-staggered complementary timer output |
| PC8 | `FAN_PWM` | AF2, `TIM3_CH3` | Approximately 25 kHz PWM |
| PC9 | `IR_PWM` | AF2, `TIM3_CH4` | Approximately 25 kHz IR-power duty control |
| PC10 | Codec I2C data | AF4, `I2C5_SDA`, open-drain | No internal pull-up configured; board pull-up is expected |
| PC11 | Codec I2C clock | AF4, `I2C5_SCL`, open-drain | No internal pull-up configured; board pull-up is expected |
| PD2 | Fan tachometer | EXTI2 on both edges | Four counted edges per fan revolution; input/no-pull mode is inherited from early GPIO setup |
| PD3 | Shared fan/IR power gate | GPIO output | Active-high whenever either fan or IR is enabled |

Tres deliberately calls `clock_source_init(false)`: this keeps optional
`TIM1_CH1` off PA8 because PA8 is already the harness relay output. Enabling
that optional channel without changing the board wiring would create a pin
conflict.

The 2 ms/50 ms values are startup defaults, not immutable timing. Host request
`0xE6` (`Panda.set_clock_source_timer_params()`) can rewrite the pulse widths and
TIM1 period. The setter does not update `TIM8->ARR`, so nondefault periods do not
simply retime both outputs identically; PB15 retains its initial TIM8 period
register while being synchronized by the modified TIM1 master.

### LEDs, sensing, and board identification

| MCU pin | Firmware signal/function | Configuration | Notes |
| --- | --- | --- | --- |
| PE2 | Blue LED | Open-drain GPIO output | Active-low |
| PE3 | Green LED | Open-drain GPIO output | Active-low |
| PE4 | Red LED | Open-drain GPIO output | Active-low |
| PF11 | `VOLT_S` | ADC1 channel 2, analog | Measured voltage is multiplied by 11 for the input-divider ratio |
| PF7 | `ID1[0]` | Temporary input with pull-up | Reads low for the Tres `ID1` value |
| PF8 | `ID1[1]` | Temporary input with pull-up | Reads high for the Tres `ID1` value |
| PF9 | `ID1[2]` | Temporary input with pull-up | Reads low for the Tres `ID1` value |
| PF10 | `ID1[3]` | Temporary input with pull-up | Reads low for the Tres `ID1` value |
| PD4 | `ID2[0]` | Temporary input with pull-up | Pull is removed after board detection |
| PD5 | `ID2[1]` | Temporary input with pull-up | Pull is removed after board detection |
| PD6 | `ID2[2]` | Temporary input with pull-up | Pull is removed after board detection |
| PD7 | `ID2[3]` | Temporary input with pull-up | Reused later as an active-low CAN enable |

Tres reuses `red_read_voltage_mV()` for PF11. It does not implement a current
measurement; the reported board current is the unused callback's zero value.

### Fixed-function and mode-specific pins

- PH0/PH1 are the dedicated 25 MHz HSE oscillator pins; firmware enables HSE but
  does not GPIO-mux dedicated oscillator pads.
- PA13/PA14 remain the two-wire SWDIO/SWCLK debug interface. Early initialization
  preserves their alternate-function mode. PA15/JTDI is also left in AF0, but
  PB3/SWO and PB4/NJTRST are forced to plain inputs, so the preserved practical
  interface is two-wire SWD rather than full JTAG.
- STM32 `NRST` and `BOOT0` are dedicated pins, not ordinary GPIO assignments in
  `tres.h`.
- PC14/PC15 are not configured for LSE/RTC by the current firmware.
- PB0 has no current Tres configuration or read path. Historical code called a
  related chiplet signal `5VOUT_S`, but that is not an active Tres firmware role.
- Panda code muxes PA2 to `USART2_TX` only while its soft flasher is running;
  PA3 is simultaneously muxed from its application relay role to `USART2_RX`.
  The STM32 system ROM can independently configure the same USART2 pins after
  ROM entry, using its own protocol rather than Panda firmware.
- PD12 is configured only by the debug deep-STOP path as a Cuatro-oriented CAN
  wake input; it is not Tres's runtime FDCAN3 RX pin.

## USB purpose in Tres

In Tres, USB is an alternate external/service interface to the Panda STM32H7.
The normal integrated SOM-to-Panda runtime link is SPI4.

```text
External computer  -- USB --> Tres STM32H7
Integrated SOM     -- SPI --> Tres STM32H7
```

The application always initializes USB on PA11/PA12. It presents a full-speed,
vendor-class Panda USB device, not a USB host. USB uses the same common Panda
communication handlers that the SPI transport exposes.
Tres initialization first enables the H7's internal USB 3.3 V regulator and
supply detector and waits for the ready flag.

The Panda USB stack disables hardware VBUS sensing and forces the device session
valid; it does not configure a separate VBUS-sense GPIO. This describes the
Panda application and soft flasher, not the independently configured STM32 ROM.

USB can be used for:

- CAN receive and transmit
- Panda health, firmware version, hardware ID, safety, bitrate, harness, fan,
  IR, siren, timer, and reset control requests
- Firmware application update through the Panda soft flasher
- Requesting the STM32 factory ROM bootloader/DFU recovery sequence; direct
  normal-application entry is development-only, while production recovery hops
  through the soft flasher
- Bridging serial data to the SOM debug UART; UART ring/port 4 maps to UART7
- Development, diagnostics, and hardware-in-the-loop testing

The Python Panda client tries USB first and then SPI if USB is unavailable. That
is host-library connection order; both transports lead to the same firmware
control and CAN handlers.

The USB configuration descriptor does not advertise remote-wakeup capability,
and the firmware does not assert the H7 USB remote-wakeup signal. USB activity
can interrupt Tres's shallow `WFI`, but Tres cannot use this implementation to
initiate USB resume of a suspended upstream host. Physical exposure of PA11/PA12
on a particular connector is a PCB-routing question outside this repository.

## SPI4 host interface

Tres sets `has_spi = true`, so both the application and soft flasher initialize
SPI4 on PE11-PE14. The external processor is the SPI controller/master; Panda is
the SPI peripheral/slave.

The runtime protocol mirrors the USB-facing operations:

- Endpoint 0: control requests
- Endpoint 1/`0x81`: CAN receive
- Endpoint 2: serial writes, or flash data while in the soft flasher
- Endpoint 3: CAN transmit

`board/drivers/spi.h` implements the Panda protocol state machine.
`board/stm32h7/llspi.h` implements SPI4 and DMA2. On the host side,
`python/spi.py::PandaSpiHandle` presents a libusb-like wrapper over that SPI
protocol.

The `STBootloaderSPIHandle` class in `python/spi.py` is different: it talks to
the STM32 system-memory ROM bootloader. It is not the Panda runtime protocol and
does not depend on the running firmware's `has_spi` flag.

## Soft flasher, DFU, UART, and signed applications

The **soft flasher** is a small Panda-specific flash service compiled into the
Panda bootstub. It is not the immutable STM32 factory ROM bootloader.

The three relevant execution environments are distinct even when they reuse
the same pins:

| MCU environment | USB PA11/PA12 | SPI4 PE11-PE14 | UART behavior |
| --- | --- | --- | --- |
| Normal Panda application | Panda protocol, VID:PID `3801:DDCC` | Panda endpoint protocol | UART7 PE7/PE8 is the 115200-baud SOM bridge |
| Panda soft flasher | Panda protocol, VID:PID `3801:DDEE` | Same Panda endpoint protocol | PA2/PA3 are muxed to USART2, but no working UART driver/protocol is initialized |
| STM32 system-memory ROM | ST USB DFU, VID:PID `0483:DF11` | ST ROM SPI protocol | STM32H72x/H73x ROM can use USART2 PA2/PA3; this repository has no host-side ROM UART implementation |

The bootstub enters the soft flasher when:

- the application image is missing, malformed, too old, or fails signature
  verification; or
- a host requests the `ENTER_SOFTLOADER_MAGIC` reset path.

The Python API names that second operation `Panda.reset(enter_bootstub=True)`;
despite the argument name, the reset lands in the bootstub's soft flasher.

The soft flasher initializes USB on every H7 Panda. On Tres it also initializes
the Panda SPI transport because `has_spi = true`. A host unlocks/erases the
application flash region, streams the application through the Panda protocol,
and resets the MCU. The bootstub then validates the image before executing it.
The standard `Panda.flash_static()` sequence erases application sectors starting
at sector 1 and writes from `0x08020000`, leaving bootstub recovery to the ROM
path.

The calls that mux PA2/PA3 to USART2 do **not** make UART a functional flashing
transport in the current H7 soft flasher. Bootstub code stubs out `uart_init()`,
does not enable the USART2 peripheral clock or a UART communication protocol,
and makes `print()`/`puth()`/`hexdump()` no-ops. Flash data is accepted only
through the common USB/SPI endpoints. PA2/PA3 therefore provide neither a Panda
flashing transport nor bootstub logging.

The STM32 factory ROM bootloader is a separate recovery layer. When entered, the
ROM owns and configures its supported USB DFU or SPI bootloader peripherals. It
can be used to restore the Panda bootstub, whereas the soft flasher normally
writes the application region. The recovery client in this repository tries ST
USB DFU first and ST ROM SPI second; it does not implement a ROM UART client.
Direct ROM entry from the normal application is compiled only with
`ALLOW_DEBUG`; the soft flasher's ROM-entry request is unconditional, so the
normal recovery sequence can enter the soft flasher first and then jump to ROM.
`PandaDFU.program_bootstub()` erases flash sectors 0 and 1 before writing the
bootstub at `0x08000000`. The higher-level `Panda.recover()` then reconnects and
reflashes the application; calling only `PandaDFU.recover()` leaves the first
application sector erased.

For hardware-assisted internal-Panda recovery,
`scripts/reflash_internal_panda.py` drives host Linux GPIO identifiers 124 and
134, named `STM_RST_N` and `STM_BOOT0`, before waiting for ROM discovery. Those
numbers belong to the Linux host GPIO namespace; they are not STM32 port/pin
numbers. `NRST` and `BOOT0` are dedicated MCU signals.

Application signing policy is shared by Red Panda, Tres, and Cuatro:

- A release bootstub executes only a release-signed application.
- A normal source/development build defines `ALLOW_DEBUG`; its bootstub accepts
  either release-signed or repository-debug-signed applications.
- The flasher can physically write an invalid image, but the bootstub will not
  execute it and will return to the soft flasher.

The signed application layout is:

```text
[signed-region length][application from reset vector onward]
["VERS"][version = 2][128-byte RSA signature]
```

SHA-1 covers the application bytes after the leading length word through the
authenticated `VERS`/version trailer. Verification uses a 1024-bit RSA block
with Panda's direct raw-SHA-1 padding format. The bootstub requires version 2 or
newer. A release signing certificate must correspond to the fixed
`board/certs/release.pub` key or the built application will fail verification.

This trust check covers the application at `0x08020000`, not the Panda bootstub
itself. The ROM-recovery code writes the raw bootstub image; this repository does
not ask STM32 ROM to authenticate that bootstub before programming it.

Running `scons` builds the common H7 bootstub and debug-signed application by
default, including:

```text
board/obj/bootstub.panda_h7.bin
board/obj/panda_h7.bin.signed
```

For a non-`RELEASE` build, `DEBUG=1` additionally enables runtime debug logging.
The absence of `RELEASE` is what selects the bundled debug certificate and
`ALLOW_DEBUG`; `RELEASE=1 DEBUG=1` does not add `-DDEBUG`. A release build also
requires an external `CERT` path.

## What `IR_PWM` means

`IR_PWM` is not a decoded infrared communication signal. It is a PWM power/
brightness command for the board's infrared illumination hardware.

- Pin: PC9
- Peripheral: `TIM3_CH4`, AF2
- Nominal PWM frequency: about 25 kHz
- Command: Panda control request `0xB0`, exposed as
  `Panda.set_ir_power(percentage)`
- Duty input: nominally 0-100 percent

Unlike fan power, IR power is not clamped in firmware. Values above 100 can
place the timer compare value above its period and effectively hold the PWM in
its active state, so callers should enforce the documented 0-100 range.

Any nonzero IR request sets `tres_ir_enabled` and raises the shared PD3 fan/IR
power gate. A zero request lowers PD3 only when the fan path no longer needs the
same gate. Firmware explicitly notes that the fan controller cannot be reset
through PD3 while IR remains enabled. Entering power save or losing the host
heartbeat forces IR power to zero.

Fan PWM shares TIM3 but uses channel 3 on PC8. Nonzero fan requests are clamped
to 20-100 percent. After a zero request, Tres keeps the shared power gate active
for a three-second fan cooldown. `fan_init()` also preloads this cooldown at
startup; if fan power remains zero, the first 23 subsequent 8 Hz fan ticks keep
PD3 asserted before the gate is released on tick 24.

## Fake-siren behavior

Tres generates its warning/siren waveform with DAC1 and DMA rather than a
dedicated siren GPIO:

- PA4/DAC1_OUT1 receives a 360-sample, DMA-driven sine lookup table.
- PA5/DAC1_OUT2 is enabled at midscale.
- TIM7 triggers DAC samples at about 896 kHz; traversing the 360-sample table
  produces a waveform of roughly 2.5 kHz.
- I2C5 at codec address `0x10` routes the analog input to both speaker paths.

`main.c` calls `set_siren(false)` during every application boot. That first call
performs the otherwise lazy DAC, DMA, TIM7, and I2C initialization even though
the siren starts disabled. While the siren is requested, the 8 Hz main tick
alternates it on and off, producing 4 Hz gating of codec INA and DAC DMA. On
disable, firmware clears the codec INA enable and stops DMA; it does not restore
the codec's global-shutdown bit after that bit has once been cleared.

If a heartbeat timeout occurs while controls were recently allowed, firmware
sets a three-count siren timer, producing an alert of approximately three
seconds.

## Harness orientation and ignition detection

PA1 alone does not determine orientation. Firmware briefly samples both SBU
signals with ADC1:

- PC4 = `PANDA_SBU1`, ADC1 channel 4
- PA1 = `PANDA_SBU2`, ADC1 channel 17
- Tres detection threshold = `1800 mV / 2` = **900 mV**

The `1800 mV` board value only sets this detection threshold. ADC millivolt
conversion separately calibrates the actual ADC supply against VREFINT.

The algorithm is equivalent to:

```c
if ((sbu1_mV < 900U) || (sbu2_mV < 900U)) {
  if (sbu1_mV < sbu2_mV) {
    status = HARNESS_STATUS_FLIPPED;
  } else {
    status = HARNESS_STATUS_NORMAL;
  }
} else {
  status = HARNESS_STATUS_NC;
}
```

With no harness, both voltages remain above the threshold. A connected harness
pulls its relay-side SBU lower; the lower reading identifies orientation. The
pins are immediately returned to digital-input mode because the source warns
that they are not 5 V tolerant while in ADC mode.

Ignition is active-low and follows the detected orientation:

| Harness state | Ignition input |
| --- | --- |
| Normal | PC4 / `PANDA_SBU1` |
| Flipped | PA1 / `PANDA_SBU2` |
| Not connected | Ignition false |

Orientation also swaps the two relay roles, the logical CAN bus mapping, and
which FDCAN2 physical path represents normal versus OBD CAN.

Relay assignment is:

| Harness state | PA8 / relay SBU1 | PA3 / relay SBU2 |
| --- | --- | --- |
| Normal | Ignition-test relay | Drive/intercept relay |
| Flipped | Drive/intercept relay | Ignition-test relay |
| Not connected | Uses flipped assignment, but drive/intercept is forced off | Uses flipped assignment, but drive/intercept is forced off |

Orientation sampling runs from the 8 Hz harness tick. Firmware skips the ADC
measurement while either relay is driven and retains the previous orientation,
preventing the relay network from disturbing its own detection measurement.

FDCAN1 and FDCAN3 also exchange logical Panda bus numbers when flipped:

| Harness state | Logical bus 0 | Logical bus 2 |
| --- | --- | --- |
| Normal or not connected | FDCAN1, PB8/PB9 | FDCAN3, PG9/PG10 |
| Flipped | FDCAN3, PG9/PG10 | FDCAN1, PB8/PB9 |

## FDCAN2 routing detail

FDCAN2 can use either of two pin/transceiver pairs:

- PB5/PB6 with active-low enable PB10
- PB12/PB13 with active-low enable PB11

Before switching, `tres_set_can_mode()` disables both associated transceiver
controls, places the unused pin pair in analog mode, muxes the selected pair to
AF9, and enables its transceiver. Selection depends on both CAN mode and harness
orientation.

| Requested mode | Harness normal/not connected | Harness flipped |
| --- | --- | --- |
| Normal CAN | PB5/PB6, enable PB10 | PB12/PB13, enable PB11 |
| OBD CAN2 | PB12/PB13, enable PB11 | PB5/PB6, enable PB10 |

One implementation nuance is that normal startup later calls
`enable_can_transceivers(true)`, which can drive both PB10 and PB11 low even
though only one GPIO pair is muxed to FDCAN2. Transceiver-enable state and active
MCU pin mux are therefore not always one-to-one.

## SOM boot, reset, and debug behavior

Tres has explicit controls for its attached system-on-module (SOM):

| Firmware state | PA0 `BOOTKICK` | PC12 `RESET` |
| --- | --- | --- |
| `BOOT_STANDBY` | High | High |
| `BOOT_BOOTKICK` | Low | High |
| `BOOT_RESET` | High | Low |

At 1 Hz, the bootkick state machine reacts to ignition rising or harness
insertion by asserting bootkick. A recent host heartbeat returns it to standby.
Only a later `BOOT_STANDBY` to `BOOT_BOOTKICK` transition starts the 20-tick
recovery countdown; the initial power-on bootkick state deliberately does not.
If neither a change in the SOM UART transmit-queue pointer nor a high PC2
SOM-status input is then observed, firmware makes one reset attempt lasting five
ticks. The watched pointer represents bytes queued by Panda/host toward the SOM,
not bytes received from the SOM. Firmware avoids repeatedly resetting the SOM
during the same Panda boot.

UART7 on PE7/PE8 provides the 115200-baud SOM debug connection. Panda's serial
ring number 4 maps to this UART, so either the USB or SPI host transport can act
as a serial bridge. This is different from the nonfunctional USART2 pin mux in
the soft flasher.

Normal firmware `print()` output is also not a physical USART2 console. It is
placed in software ring 0 and read through the Panda USB/SPI protocol.

UART7 remains fixed at 115200 baud in this firmware. The Python API still
exposes legacy parity/baud/callback requests `0xE2`-`0xE4`, but the current
firmware control switch implements none of those cases, so those setters do not
reconfigure Tres UART7.

Thus Tres can request that its attached SOM boot or reset through PA0/PC12. That
board-specific mechanism is separate from USB remote wakeup.

## Power saving, sleep, and wake behavior

After host heartbeat loss, firmware waits:

- 2 seconds when ignition is off; or
- 5 seconds when ignition is on.

It then selects `SAFETY_SILENT`, enters the reversible power-save policy, forces
IR off, and requests 30 percent fan only while PC2 says the SOM is active.

Normal Tres power save is **not STM32 deep STOP**. It:

- disables the secondary logical CAN IRQ paths and drives the two FDCAN2
  enables PB10/PB11 inactive;
- keeps the orientation-dependent main CAN path available for CAN-based
  ignition detection;
- turns off IR; and
- executes ordinary `__WFI()` in the main loop.

Tres's coupled enable logic is important here: retaining either logical
transceiver request 1 or 3 drives **both** PG11 and PD7 low. Power save therefore
does not leave only one of those two physical enable outputs asserted, even
though it retains only one logical main bus request.

Because `SLEEPDEEP` is clear, WFI pauses only the CPU until an enabled interrupt,
such as the 8 Hz tick, USB, or main CAN. RAM and peripherals remain available,
and execution resumes after the WFI. Tres therefore does sleep lightly, but it
does not automatically enter the destructive-to-runtime deep STOP path.

This policy does not lower the HSE/PLL/HSI48 clocks, stop the PB14/PB15 generated
clocks, disable USB/SPI/UART, turn off the fan, power down the SOM, or clear a
latched siren request. A host can explicitly enter or leave it with request
`0xE7`/`Panda.set_power_save()`, independently of heartbeat timeout.

`set_power_save_state()` performs work only when its Boolean state changes.
Consequently, re-requesting an already-enabled state does not force IR off
again. There is also a current edge case when harness orientation changes during
power save: `can_init_all()` re-enables all FDCAN IRQs, and the following
same-state power-save call returns early instead of disabling the secondary IRQs
again.

Automatic deep STOP is explicitly limited to Cuatro after its SOM is off. A
development build can force the generic STOP routine on Tres through the
`ALLOW_DEBUG` request, but this is a debug-only path. Wake is immediately
followed by an MCU reset rather than normal resume. The routine rechecks
active-low ignition immediately before WFI and resets instead of sleeping if
ignition appeared during setup.

The generic deep-STOP wake map is Cuatro-oriented:

- SBU: PA1 and PC4, both edges
- CAN: PB8, PB5, and PD12, falling edges

This is incomplete for Tres because Tres FDCAN3 RX is PG9, not PD12, and the
alternate FDCAN2 RX may be PB12 rather than PB5. A debug-forced Tres STOP cannot
therefore wake from every Tres CAN route. PC2, UART7, fan tach PD2, and RTC are
not configured as deep-STOP wake sources.

The generic STOP routine does not call Tres's `set_siren(false)` or
`set_fan_enabled(false)` callbacks; Tres's `set_amp_enabled(false)` callback is a
no-op. Debug-forced STOP should therefore not be interpreted as a complete,
board-specific external fan/codec shutdown sequence.

## Red Panda versus Tres

Tres shares much of the H7 foundation with Red Panda, but it adds the SOM,
SPI, fan, IR, siren, and clock-source wiring and moves several control pins.

| Feature | Red Panda | Tres |
| --- | --- | --- |
| Hardware ID | `ID1 == 0` | `ID1 == 2` and `ID2 != 3` |
| Host transports | USB; `has_spi = false` | USB and SPI4; `has_spi = true` |
| SBU inputs | PC4/ADC1_IN4 and PA1/ADC1_IN17 | Same |
| Orientation threshold | 1650 mV | 900 mV |
| SBU relay controls | PC10 and PC11 | PA8 and PA3 |
| FDCAN1 pins | PB8/PB9 | Same |
| FDCAN2 selectable pins | PB5/PB6 or PB12/PB13 | Same |
| FDCAN3 pins | PG9/PG10 | Same |
| FDCAN2 enable pins | PB3 and PB4 | PB10 and PB11 |
| Other CAN enables | PG11 and PD7 independently driven | PG11 and PD7 driven together from combined logical state |
| PB14 | Obsolete Red USB load-switch control, released | `TIM1_CH2N` clock-source output |
| PB15 | No Red-specific runtime role | `TIM8_CH3N` clock-source output |
| PC10/PC11 | Harness relays | Codec I2C5 SDA/SCL |
| PB1 | `5VOUT_S`, analog but not sampled by Red callback | No current Tres role |
| SOM control/debug | None | PA0, PC12, PC2, and UART7 PE7/PE8 |
| Fan and IR | None | PC8, PC9, PD2, and shared PD3 gate |
| Siren | None | DAC1 PA4/PA5 plus I2C5 codec control |
| LEDs | PE4 red, PE3 green, PE2 blue | Same |
| Voltage sense | PF11, ADC1 channel 2, multiplied by 11 | Same |
| Current sense | Not implemented | Not implemented |
| Automatic CPU sleep | Reversible policy plus shallow WFI | Same CPU behavior; deep STOP remains Cuatro-only |
| Main-side CAN enables in power save | Independently retains the orientation-selected PG11 or PD7 output | Coupled logic keeps both PG11 and PD7 outputs asserted |

## Important review caveats

- PA4/PA5 are enabled through DAC1 registers, but current code never explicitly
  changes their GPIO mode to analog. This document records the implied DAC pads;
  it does not claim that the GPIO setup is complete.
- PD2 fan tach relies on early initialization leaving the pin as an input with no
  pull. The fan driver only configures EXTI routing and edges.
- Codec I2C5 is open-drain with no internal pull-ups; hardware pull-ups are
  expected.
- PG11/PD7 combined transceiver control means logical FDCAN1/FDCAN3 enable state
  does not map independently to those two physical outputs.
- The repository does not contain the Tres schematic, so names such as the exact
  PD3 load-switch net or external DAC routing cannot be proven from firmware
  alone.

## Primary source files

- `board/boards/tres.h`: Tres board callbacks, SOM controls, CAN routing,
  harness mapping, fan/IR gate, codec I2C, and board properties
- `board/stm32h7/board.h`: H7 board-ID detection
- `board/stm32h7/peripherals.h`: USB, SPI4, UART7, ADC, and FDCAN GPIO setup
- `board/stm32h7/clock.h`: HSE, PLL, USB, and FDCAN clocks
- `board/drivers/harness.h`: orientation, ignition, and relay algorithm
- `board/main_comms.h`: host control requests, including IR, power save, clock,
  serial, and reset commands
- `board/drivers/spi.h` and `board/stm32h7/llspi.h`: Panda SPI transport
- `board/drivers/usb.h` and `board/stm32h7/llusb.h`: Panda USB device transport
- `board/flasher.h`, `board/bootstub.c`, and `board/early_init.h`: soft flasher,
  signature gate, and factory-ROM entry
- `board/crypto/sign.py` and `board/crypto/rsa.c`: signed-image format and
  SHA-1/RSA verification
- `board/drivers/fan.h` and `board/stm32h7/llfan.h`: fan PWM and tachometer
- `board/drivers/pwm.h`: shared approximately 25 kHz fan/IR PWM setup
- `board/drivers/fake_siren.h`: DAC/DMA waveform and I2C codec control
- `board/drivers/clock_source.h`: PB14/PB15 generated clocks
- `board/drivers/bootkick.h`: SOM bootkick/reset state machine
- `board/drivers/uart.h` and `board/stm32h7/lluart.h`: software UART rings and
  fixed UART7 initialization
- `board/sys/power_saving.h` and `board/main.c`: heartbeat, power save, WFI, and
  deep-STOP behavior
- `python/__init__.py` and `python/spi.py`: USB/SPI host selection and wrappers
- `python/serial.py`: host-side serial wrapper and legacy UART setters
- `python/dfu.py`: STM32 ROM USB/SPI recovery and bootstub programming
- `scripts/som_debug.sh`: UART7/SOM serial bridge selection
- `scripts/reflash_internal_panda.py`: host-controlled `NRST`/`BOOT0` recovery
- `SConscript`: H7 build, debug/release key selection, and output images
- [ST AN2606](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-on-stm32-mcus-stmicroelectronics.pdf):
  STM32 system-memory bootloader interfaces and pin assignments
