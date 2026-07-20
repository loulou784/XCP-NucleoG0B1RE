/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   ApplXcpProgram* hooks backing the CC_PROGRAM_* commands
|                 (see XcpBasic.c) with real STM32G0 flash writes, scoped to
|                 the Application partition only.
----------------------------------------------------------------------------*/
#include <string.h>
#include "stm32g0xx_hal.h"
#include "XcpBasic.h"
#include "boot_handoff.h"
#include "xcp_flash.h"

#define XCP_FLASH_RESET_DELAY_MS 20U

/* Doubleword staging: STM32G0 only programs 8-byte-aligned 64-bit words, but
   CC_PROGRAM chunks are up to 6 bytes (kXcpMaxCTO-2) and not necessarily
   aligned. Bytes are accumulated here and committed to flash once a full
   doubleword is available. Writes within one run must be contiguous (the
   host streams linearly from a single SET_MTA); a new/non-contiguous
   address flushes the previous run (padding any trailing partial bytes with
   0xFF, the erased-flash value) and starts a new one. */
static uint32_t s_stageAddr;
static uint8_t  s_stageBuf[8];
static uint8_t  s_stageLen;
static uint32_t s_nextExpectedAddr;
static uint8_t  s_haveStage;

static volatile uint8_t  s_resetPending = 0U;
static volatile uint32_t s_resetArmedTick;

static int IsWithinAppRegion(uint32_t addr, uint32_t size)
{
  if (addr < APP_START_ADDRESS)
  {
    return 0;
  }
  if (size > (APP_FLASH_END - APP_START_ADDRESS))
  {
    return 0;
  }
  if ((addr - APP_START_ADDRESS) > (APP_FLASH_END - APP_START_ADDRESS - size))
  {
    return 0;
  }
  return 1;
}

static int FlashProgramDoubleword(uint32_t addr, const uint8_t *bytes8)
{
  uint64_t data;

  memcpy(&data, bytes8, sizeof(data));
  return HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr, data) == HAL_OK;
}

/* Diagnostic aid: XCP_CMD_DENIED/XCP_CMD_SYNTAX is all the vocabulary
   ApplXcpProgram() has to report a HAL_FLASH_Program failure back up
   through CC_PROGRAM's fixed error mapping (DENIED -> CRC_WRITE_PROTECTED,
   SYNTAX -> CRC_CMD_SYNTAX). Reserve DENIED/WRITE_PROTECTED for what it
   actually means (write-protected, i.e. destination wasn't erased) and
   report anything else as SYNTAX, so a genuinely different failure shows up
   as a different XCP error code on the host instead of always looking like
   the same thing. */
static vuint8 FlashFailureCode(void)
{
  return ((HAL_FLASH_GetError() & HAL_FLASH_ERROR_WRP) != 0U) ? (vuint8)XCP_CMD_DENIED : (vuint8)XCP_CMD_SYNTAX;
}

static int FlushStage(void)
{
  if (s_stageLen == 0U)
  {
    return 1;
  }

  while (s_stageLen < 8U)
  {
    s_stageBuf[s_stageLen] = 0xFFU;
    s_stageLen++;
  }

  if (!FlashProgramDoubleword(s_stageAddr, s_stageBuf))
  {
    return 0;
  }

  s_stageLen = 0U;
  s_haveStage = 0U;
  return 1;
}

vuint8 ApplXcpProgramStart(void)
{
  HAL_FLASH_Unlock();
  s_stageLen = 0U;
  s_haveStage = 0U;
  return (vuint8)XCP_CMD_OK;
}

/* STM32G0B1 supports dual-bank flash: FLASH_BANK_NB (resolved at runtime
   from the DUAL_BANK option byte) is 2 whenever dual-bank is active, and
   then each of the two banks is its own independent 128-page array with
   page numbers restarting at 0 for Bank 2 at FLASH_BASE+FLASH_BANK_SIZE.
   Erase requests must specify the right Banks + bank-relative page number;
   HAL_FLASH_Program doesn't need this (a plain memory-mapped write, the bus
   routes it to the correct bank from the address alone), which is why a
   write can silently "succeed" via bit-clearing even into a page that was
   never actually erased because it was erased in the wrong bank. Splits a
   range that straddles both banks into two erases. FLASH_BANK_SIZE equals
   FLASH_SIZE when single-bank, so the Bank 2 path is simply never taken on
   a single-bank part. */
static vuint8 EraseRange(uint32_t addr, uint32_t size)
{
  uint32_t bankBoundary = FLASH_BASE + FLASH_BANK_SIZE;
  FLASH_EraseInitTypeDef eraseInit;
  uint32_t pageError;
  uint32_t bankBase;

  if ((addr < bankBoundary) && ((addr + size) > bankBoundary))
  {
    uint32_t firstPart = bankBoundary - addr;
    vuint8 err = EraseRange(addr, firstPart);

    if (err != (vuint8)XCP_CMD_OK)
    {
      return err;
    }
    return EraseRange(bankBoundary, size - firstPart);
  }

  if (addr >= bankBoundary)
  {
    eraseInit.Banks = FLASH_BANK_2;
    bankBase = bankBoundary;
  }
  else
  {
    eraseInit.Banks = FLASH_BANK_1;
    bankBase = FLASH_BASE;
  }

  eraseInit.TypeErase = FLASH_TYPEERASE_PAGES;
  eraseInit.Page = (addr - bankBase) / FLASH_PAGE_SIZE;
  eraseInit.NbPages = ((addr - bankBase) + size + FLASH_PAGE_SIZE - 1U) / FLASH_PAGE_SIZE - eraseInit.Page;

  if (HAL_FLASHEx_Erase(&eraseInit, &pageError) != HAL_OK)
  {
    return ((HAL_FLASH_GetError() & HAL_FLASH_ERROR_WRP) != 0U) ? (vuint8)XCP_CMD_DENIED : (vuint8)XCP_CMD_SYNTAX;
  }

  return (vuint8)XCP_CMD_OK;
}

vuint8 ApplXcpProgramClear(MTABYTEPTR addr, vuint32 size)
{
  uint32_t a = (uint32_t)addr;
  vuint8 err;

  if (!IsWithinAppRegion(a, size))
  {
    return (vuint8)XCP_CMD_DENIED;
  }

  /* Runs synchronously inside the FDCAN RX interrupt on purpose: flash
     erase/program must not be interleaved with other interrupt activity on
     this part (see xcp_flash.c history - an earlier version deferred this
     to the main loop, which let the FDCAN RX interrupt preempt an
     in-progress erase). The host caps each CC_PROGRAM_CLEAR to a few pages
     (see ERASE_CHUNK_PAGES in Scripts/flash_app.py) specifically so this
     stays short enough to not blow past the host's response timeout. */
  err = EraseRange(a, size);
  if (err != (vuint8)XCP_CMD_OK)
  {
    return err;
  }

  s_stageLen = 0U;
  s_haveStage = 0U;

  return (vuint8)XCP_CMD_OK;
}

vuint8 ApplXcpProgram(MTABYTEPTR addr, vuint8 size, const BYTEPTR data)
{
  uint32_t a = (uint32_t)addr;

  if (!IsWithinAppRegion(a, size))
  {
    return (vuint8)XCP_CMD_DENIED;
  }

  if ((s_haveStage == 0U) || (a != s_nextExpectedAddr))
  {
    /* First CC_PROGRAM of a session, or a SET_MTA jump to a new run (e.g.
       main image -> trailer): flush whatever was staged for the previous
       run, then resync to the new address. */
    if (!FlushStage())
    {
      return FlashFailureCode();
    }
    if ((a & 0x7UL) != 0UL)
    {
      return (vuint8)XCP_CMD_SYNTAX; /* a run must start doubleword-aligned */
    }
    s_stageAddr = a;
    s_nextExpectedAddr = a;
    s_haveStage = 1U;
  }

  while (size > 0U)
  {
    s_stageBuf[s_stageLen] = *data;
    s_stageLen++;
    data++;
    size--;
    s_nextExpectedAddr++;

    if (s_stageLen == 8U)
    {
      if (!FlashProgramDoubleword(s_stageAddr, s_stageBuf))
      {
        s_haveStage = 0U;
        s_stageLen = 0U;
        return FlashFailureCode();
      }
      s_stageAddr += 8U;
      s_stageLen = 0U;
    }
  }

  return (vuint8)XCP_CMD_OK;
}

void ApplXcpProgramReset(void)
{
  (void)FlushStage();
  HAL_FLASH_Lock();

  s_resetArmedTick = HAL_GetTick();
  s_resetPending = 1U;
}

void XcpFlash_Poll(void)
{
  if ((s_resetPending != 0U) && ((HAL_GetTick() - s_resetArmedTick) >= XCP_FLASH_RESET_DELAY_MS))
  {
    NVIC_SystemReset();
  }
}
