#pragma once

#include "board_declarations.h"

// ///////////////////////////// //
// Red Panda (STM32H7) + Harness //
// ///////////////////////////// //

// Each transceiver has a separate active-low enable. Passing enabled=true
// therefore writes a 0 to the GPIO; passing false drives 1 to disable it.
// Transceivers 2 and 4 are the two physical paths available to FDCAN2.
static void red_enable_can_transceiver(uint8_t transceiver, bool enabled) {
  switch (transceiver) {
    case 1U:
      set_gpio_output(GPIOG, 11, !enabled);
      break;
    case 2U:
      set_gpio_output(GPIOB, 3, !enabled);
      break;
    case 3U:
      set_gpio_output(GPIOD, 7, !enabled);
      break;
    case 4U:
      set_gpio_output(GPIOB, 4, !enabled);
      break;
    default:
      break;
  }
}

static void red_set_can_mode(uint8_t mode) {
  // Never switch the FDCAN2 pin mux while either associated transceiver is on.
  red_enable_can_transceiver(2U, false);
  red_enable_can_transceiver(4U, false);
  switch (mode) {
    case CAN_MODE_NORMAL:
    case CAN_MODE_OBD_CAN2:
      // FDCAN2 can reach the harness through PB5/PB6 (transceiver 2) or
      // PB12/PB13 (transceiver 4). Harness orientation reverses which physical
      // path represents normal versus OBD CAN. The boolean inequality below
      // selects the required pair for both the requested mode and orientation.
      if ((bool)(mode == CAN_MODE_NORMAL) != (bool)(harness.status == HARNESS_STATUS_FLIPPED)) {
        // Disable the PB12/PB13 path.
        set_gpio_pullup(GPIOB, 12, PULL_NONE);
        set_gpio_mode(GPIOB, 12, MODE_ANALOG);

        set_gpio_pullup(GPIOB, 13, PULL_NONE);
        set_gpio_mode(GPIOB, 13, MODE_ANALOG);

        // Select PB5/PB6 and transceiver 2 for FDCAN2.
        set_gpio_pullup(GPIOB, 5, PULL_NONE);
        set_gpio_alternate(GPIOB, 5, GPIO_AF9_FDCAN2);

        set_gpio_pullup(GPIOB, 6, PULL_NONE);
        set_gpio_alternate(GPIOB, 6, GPIO_AF9_FDCAN2);
        red_enable_can_transceiver(2U, true);
      } else {
        // Disable the PB5/PB6 path.
        set_gpio_pullup(GPIOB, 5, PULL_NONE);
        set_gpio_mode(GPIOB, 5, MODE_ANALOG);

        set_gpio_pullup(GPIOB, 6, PULL_NONE);
        set_gpio_mode(GPIOB, 6, MODE_ANALOG);
        // Select PB12/PB13 and transceiver 4 for FDCAN2.
        set_gpio_pullup(GPIOB, 12, PULL_NONE);
        set_gpio_alternate(GPIOB, 12, GPIO_AF9_FDCAN2);

        set_gpio_pullup(GPIOB, 13, PULL_NONE);
        set_gpio_alternate(GPIOB, 13, GPIO_AF9_FDCAN2);
        red_enable_can_transceiver(4U, true);
      }
      break;
    default:
      break;
  }
}

static uint32_t red_read_voltage_mV(void){
  // VOLT_S is behind an 11:1 divider, so recover connector voltage from the
  // voltage measured on ADC1 channel 2.
  return adc_get_mV(&(const adc_signal_t) ADC_CHANNEL_DEFAULT(ADC1, 2)) * 11U;
}

static void red_init(void) {
  common_init_gpio();

  // G11,B3,D7,B4: active-low transceiver enables for CAN 1,2,3,4.
  set_gpio_pullup(GPIOG, 11, PULL_NONE);
  set_gpio_mode(GPIOG, 11, MODE_OUTPUT);

  set_gpio_pullup(GPIOB, 3, PULL_NONE);
  set_gpio_mode(GPIOB, 3, MODE_OUTPUT);

  set_gpio_pullup(GPIOD, 7, PULL_NONE);
  set_gpio_mode(GPIOD, 7, MODE_OUTPUT);

  set_gpio_pullup(GPIOB, 4, PULL_NONE);
  set_gpio_mode(GPIOB, 4, MODE_OUTPUT);

  //B1: 5VOUT_S
  set_gpio_pullup(GPIOB, 1, PULL_NONE);
  set_gpio_mode(GPIOB, 1, MODE_ANALOG);

  // B14: active-low USB load-switch control on early revisions. Current Red
  // Panda hardware biases the switch on, so leave this obsolete open-drain
  // output released (ODR=1); the MCU pull-up provides a defined idle level.
  set_gpio_output_type(GPIOB, 14, OUTPUT_TYPE_OPEN_DRAIN);
  set_gpio_pullup(GPIOB, 14, PULL_UP);
  set_gpio_mode(GPIOB, 14, MODE_OUTPUT);
  set_gpio_output(GPIOB, 14, 1);
}

static harness_configuration red_harness_config = {
  // PANDA_SBU1 is PC4/ADC1_IN4; PANDA_SBU2 is PA1/ADC1_IN17. The two signals
  // are measured as analog voltages to detect orientation, then used as an
  // active-low ignition input (PC4 normal, PA1 flipped). PC10 and PC11 are the
  // active-low open-drain relay controls whose roles swap with orientation.
  .GPIO_SBU1 = GPIOC,
  .GPIO_SBU2 = GPIOA,
  .GPIO_relay_SBU1 = GPIOC,
  .GPIO_relay_SBU2 = GPIOC,
  .pin_SBU1 = 4,
  .pin_SBU2 = 1,
  .pin_relay_SBU1 = 10,
  .pin_relay_SBU2 = 11,
  .adc_signal_SBU1 = ADC_CHANNEL_DEFAULT(ADC1, 4),
  .adc_signal_SBU2 = ADC_CHANNEL_DEFAULT(ADC1, 17)
};

board board_red = {
  .set_bootkick = unused_set_bootkick,
  .harness_config = &red_harness_config,
  // Shared H7 code implements SPI4 on PE11-PE14, but standalone Red Panda uses
  // USB as its host interface and deliberately leaves SPI uninitialized.
  .has_spi = false,
  .has_fan = false,
  .avdd_mV = 3300U,
  .fan_enable_cooldown_time = 0U,
  .init = red_init,
  .init_bootloader = unused_init_bootloader,
  .enable_can_transceiver = red_enable_can_transceiver,
  .led_GPIO = {GPIOE, GPIOE, GPIOE},
  .led_pin = {4, 3, 2},
  .set_can_mode = red_set_can_mode,
  .read_voltage_mV = red_read_voltage_mV,
  .read_current_mA = unused_read_current,
  .set_fan_enabled = unused_set_fan_enabled,
  .set_ir_power = unused_set_ir_power,
  .set_siren = unused_set_siren,
  .read_som_gpio = unused_read_som_gpio,
  .set_amp_enabled = unused_set_amp_enabled
};
