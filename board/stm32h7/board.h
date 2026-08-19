// ///////////////////////////////////////////////////////////// //
// Hardware abstraction layer for all different supported boards //
// ///////////////////////////////////////////////////////////// //
#include "board/boards/board_declarations.h"
#include "board/boards/unused_funcs.h"

// ///// Board definition and detection ///// //
#include "board/stm32h7/lladc.h"
#include "board/stm32h7/lldts.h"
#include "board/drivers/harness.h"
#include "board/drivers/fan.h"
#include "board/stm32h7/llfan.h"
#include "board/stm32h7/sound.h"
#include "board/drivers/fake_siren.h"
#include "board/drivers/clock_source.h"
#include "board/boards/red.h"
#include "board/boards/tres.h"
#include "board/boards/cuatro.h"


void detect_board_type(void) {
  // TRES_FORCE: intentionally bypass the PF7-PF10 and PD4-PD7 board-ID
  // straps. Both the bootstub and application call this function, so keeping
  // the override here guarantees that they use the same TRES pin/peripheral
  // configuration. Do not run this build on Red Panda or Cuatro hardware.
  hw_type = HW_TYPE_TRES;
  current_board = &board_tres;
}
