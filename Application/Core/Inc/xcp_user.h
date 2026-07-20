#ifndef XCP_USER_H
#define XCP_USER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Call once per main-loop iteration. Performs the MCU reset requested by
   the ENTER_BOOTLOADER user command (see xcp_user.c), deferred until the
   XCP response for that command has had time to actually be transmitted. */
void XcpUser_Poll(void);

#ifdef __cplusplus
}
#endif

#endif /* XCP_USER_H */
