#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* CRC-32/ISO-HDLC (poly 0xEDB88320, reflected, init/xorout 0xFFFFFFFF) -
   bit-identical to Python's zlib.crc32()/binascii.crc32(). Computed by the
   STM32 hardware CRC peripheral (see crc32.c/crc.c); MX_CRC_Init() must have
   been called before this is used. */
uint32_t Crc32_Compute(const void *data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* CRC32_H */
