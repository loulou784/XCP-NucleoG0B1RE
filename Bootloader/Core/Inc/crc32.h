#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* CRC-32/ISO-HDLC (poly 0xEDB88320, reflected, init/xorout 0xFFFFFFFF) -
   bit-identical to Python's zlib.crc32()/binascii.crc32(), so a host script
   and this device always agree on the same image without any HW CRC
   peripheral configuration to keep in sync. */
uint32_t Crc32_Compute(const void *data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* CRC32_H */
