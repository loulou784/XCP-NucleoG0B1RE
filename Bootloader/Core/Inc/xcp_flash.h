#ifndef XCP_FLASH_H
#define XCP_FLASH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Call once per main-loop iteration. Performs the MCU reset requested by
   CC_PROGRAM_RESET (via ApplXcpProgramReset), deferred until the XCP
   response for that command has had time to actually be transmitted. */
void XcpFlash_Poll(void);

#ifdef __cplusplus
}
#endif

#endif /* XCP_FLASH_H */
