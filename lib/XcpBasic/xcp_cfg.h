/*----------------------------------------------------------------------------
| Project: XCPBasicExample (STM32G0B1 + FDCAN)
|
| Description:   XCP Configuration
|                Customization of the Vector XCP Basic slave driver for this
|                project: XCP on CAN, calibration-only (no DAQ/STIM), used to
|                read/write application RAM variables (e.g. the onboard LED
|                state) from a PC master such as pyxcp.
----------------------------------------------------------------------------*/
#if defined ( __XCP_CFG_H__ )
#else
#define __XCP_CFG_H__

#include <string.h>

/*----------------------------------------------------------------------------*/
/* Data types required by XcpBasic.h/.c, provided by the application/platform */

typedef unsigned char  vuint8;
typedef signed char    vsint8;
typedef unsigned short vuint16;
typedef signed short   vsint16;
typedef unsigned long  vuint32;
typedef signed long    vsint32;

/*----------------------------------------------------------------------------*/
/* XCP slave device identification (optional, answers CC_GET_ID).
   The actual extern declaration lives in xcp_par.h / definition in xcp_par.c
   so the MEMORY_ROM qualifier stays consistent between the two. */
#define kXcpStationIdLength 15
#define kXcpStationIdString "XCPBasicExample"

/*----------------------------------------------------------------------------*/
/* XCP protocol parameters */

/* Copy routine */
#define xcpMemCpy memcpy

/* Byte order */
#define C_CPUTYPE_LITTLEENDIAN /* Cortex-M is little endian */

/* XCP on CAN uses classic CAN frames -> 8 byte CTO/DTO */
#define kXcpMaxCTO 8
#define kXcpMaxDTO 8

/* Enable bounds checking on incoming commands */
#define XCP_ENABLE_PARAMETER_CHECK

/* Enable COMM_MODE_INFO */
#define XCP_ENABLE_COMM_MODE_INFO

/* No service request / text messaging (XcpBasic.h has no built-in default
   for the "PRINT" variant, so it must be set explicitly) */
#define XCP_DISABLE_SERV_TEXT_PRINT

/*----------------------------------------------------------------------------*/
/* XCP Calibration Parameters */

/* Enable DOWNLOAD/DOWNLOAD_MAX so a master can write RAM variables
   (e.g. the LED state). UPLOAD/SHORT_UPLOAD are always available. */
#define XCP_ENABLE_CALIBRATION

/* Flash programming (CC_PROGRAM_START/CLEAR/PROGRAM/RESET) is opted into
   per-project via the XCP_ENABLE_PROGRAM compile definition (set only in
   Bootloader/CMakeLists.txt) rather than here, since only the Bootloader
   implements the backing ApplXcpProgram* hooks (see Bootloader/Core/Src/
   xcp_flash.c) - the Application must never accept a reflash while running
   normally. */

/* Page switching, checksum, seed & key: not needed for this demo */
#define XCP_DISABLE_CALIBRATION_PAGE

/*----------------------------------------------------------------------------*/
/* XCP Data Acquisition: stream RAM variables (e.g. XcpVar_Counter) to the
   master periodically, triggered by XcpEvent(0) in the main loop. Direct
   (synchronous) send keeps the CAN transport as simple as the calibration
   path - each DAQ DTO goes straight through ApplXcpSend(), no send queue or
   TX-complete callback required. */
#define XCP_ENABLE_DAQ
#define XCP_ENABLE_SEND_DIRECT
#define XCP_DISABLE_SEND_QUEUE

/* No Stimulation (bypassing) needed for this demo */
#define XCP_DISABLE_STIM

#endif /* __XCP_CFG_H__ */
