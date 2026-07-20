#include "crc32.h"

/* Standard reflected CRC-32/ISO-HDLC table (poly 0xEDB88320), generated once
   at startup instead of embedded as a 1KB flash constant - the bootloader
   only needs this table for the few milliseconds it takes to validate the
   application image at boot. */
static uint32_t s_table[256];
static uint8_t  s_tableReady = 0U;

static void Crc32_BuildTable(void)
{
  for (uint32_t i = 0U; i < 256U; i++)
  {
    uint32_t c = i;
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
      c = ((c & 1U) != 0U) ? (0xEDB88320UL ^ (c >> 1)) : (c >> 1);
    }
    s_table[i] = c;
  }
  s_tableReady = 1U;
}

/* CRC-32/ISO-HDLC, init/xorout 0xFFFFFFFF - bit-identical to Python's
   zlib.crc32()/binascii.crc32(), so a host script and this device always
   agree on the same image without any HW CRC peripheral configuration to
   keep in sync. */
uint32_t Crc32_Compute(const void *data, uint32_t length)
{
  const uint8_t *p = (const uint8_t *)data;
  uint32_t crc = 0xFFFFFFFFUL;

  if (s_tableReady == 0U)
  {
    Crc32_BuildTable();
  }

  while (length > 0U)
  {
    crc = s_table[(crc ^ (uint32_t)(*p)) & 0xFFU] ^ (crc >> 8);
    p++;
    length--;
  }

  return crc ^ 0xFFFFFFFFUL;
}
