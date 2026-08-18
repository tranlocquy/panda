#define VERS_TAG 0x53524556  // little-endian ASCII "VERS"
// Keep this compatible with VERSION in board/crypto/sign.py.
#define MIN_VERSION 2

// ********************* Includes *********************
#include "board/config.h"

#include "board/drivers/led.h"
#include "board/drivers/pwm.h"
#include "board/drivers/usb.h"

#include "board/early_init.h"
#include "board/provision.h"

#include "board/crypto/rsa.h"
#include "board/crypto/sha.h"

#include "board/obj/cert.h"
#include "board/obj/gitversion.h"
#include "board/flasher.h"

// cppcheck-suppress unusedFunction ; used in headers not included in cppcheck
void __initialize_hardware_early(void) {
  early_initialization();
}

void fail(void) {
  soft_flasher_start();
}

// The linker places the application at _app_start (0x08020000 on H7). Its first
// word contains the signed-region length; the RSA signature follows that region.
extern void *_app_start[];

int main(void) {
  // Init interrupt table
  init_interrupts(true);

  disable_interrupts();
  clock_init();
  detect_board_type();

#ifdef PANDA_JUNGLE
  current_board->set_panda_power(true);
#endif

  if (enter_bootloader_mode == ENTER_SOFTLOADER_MAGIC) {
    enter_bootloader_mode = 0;
    soft_flasher_start();
  }

  // The Panda bootstub, not the STM32 ROM DFU code, enforces this image format
  // and signature policy before transferring control to the application.
  // Validate the untrusted length before using it to locate the version/signature.
  int len = (int)_app_start[0];
  if ((len < 8) || (len > (0x1000000 - 0x4000 - 4 - RSANUMBYTES))) goto fail;

  // len includes the leading length word and authenticated VERS/version trailer,
  // but excludes the 128-byte signature. Skip word 0 because it stores len.
  uint8_t digest[SHA_DIGEST_SIZE];
  SHA_hash(&_app_start[1], len-4, digest);

  // The version trailer is inside the hashed region and is authenticated once
  // one of the RSA checks below succeeds.
  uint32_t vers[2] = {0};
  memcpy(&vers, ((void*)&_app_start[0]) + len - sizeof(vers), sizeof(vers));
  if (vers[0] != VERS_TAG || vers[1] < MIN_VERSION) {
    goto fail;
  }

  // Production bootstubs accept applications signed by comma's release key.
  if (RSA_verify(&release_rsa_key, ((void*)&_app_start[0]) + len, RSANUMBYTES, digest, SHA_DIGEST_SIZE)) {
    goto good;
  }

  // Non-RELEASE source builds define ALLOW_DEBUG and additionally trust the
  // repository debug key, allowing locally built debug-signed applications.
#ifdef ALLOW_DEBUG
  if (RSA_verify(&debug_rsa_key, ((void*)&_app_start[0]) + len, RSANUMBYTES, digest, SHA_DIGEST_SIZE)) {
    goto good;
  }
#endif

// Invalid images stay in the soft flasher rather than being executed. Red Panda
// exposes this flasher over USB; boards with has_spi=true also expose SPI.
fail:
  fail();
  return 0;
good:
  // The second vector-table word is the application's reset-handler address.
  ((void(*)(void)) _app_start[1])();
  return 0;
}
