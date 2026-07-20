/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   ApplXcpUserService backing CC_USER_CMD - lets an XCP master
|                 ask the running Application to reboot into the Bootloader
|                 (which does not run the Application code, so a running
|                 Application can never itself accept CC_PROGRAM_*).
----------------------------------------------------------------------------*/
#include "stm32g0xx_hal.h"
#include "XcpBasic.h"
#include "boot_handoff.h"
#include "xcp_user.h"

#define XCP_USER_RESET_DELAY_MS 20U
#define USER_CMD_ENTER_BOOTLOADER 0x01U

static volatile uint8_t  s_resetPending = 0U;
static volatile uint32_t s_resetArmedTick;

vuint8 ApplXcpUserService(const BYTEPTR pCmd)
{
  switch (pCmd[1])
  {
    case USER_CMD_ENTER_BOOTLOADER:
      BootFlag_Set();
      s_resetArmedTick = HAL_GetTick();
      s_resetPending = 1U;
      return (vuint8)XCP_CMD_OK;

    default:
      return (vuint8)XCP_CMD_SYNTAX;
  }
}

void XcpUser_Poll(void)
{
  if ((s_resetPending != 0U) && ((HAL_GetTick() - s_resetArmedTick) >= XCP_USER_RESET_DELAY_MS))
  {
    NVIC_SystemReset();
  }
}
