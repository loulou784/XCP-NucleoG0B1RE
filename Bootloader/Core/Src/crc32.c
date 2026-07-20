#include "crc32.h"
#include "crc.h"

/* Delegates to the STM32 hardware CRC peripheral (crc.c/hcrc), configured in
   MX_CRC_Init() with byte + word inversion so it computes CRC-32/ISO-HDLC -
   bit-identical to Python's zlib.crc32() (Scripts/flash_app.py,
   Scripts/append_crc.py). The peripheral has no XorOut register, so the
   final 0xFFFFFFFF XOR that zlib applies is done here in software.
   HAL_CRC_Calculate() resets the unit to its configured init value on every
   call, so this is a stateless one-shot computation. */
uint32_t Crc32_Compute(const void *data, uint32_t length)
{
  uint32_t crc = HAL_CRC_Calculate(&hcrc, (uint32_t *)(uintptr_t)data, length);
  return crc ^ 0xFFFFFFFFUL;
}
