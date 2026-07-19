/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   Implementation of XCP Protocol Layer parameters
----------------------------------------------------------------------------*/
#include "XcpBasic.h"

/* Slave device id, reported by CC_GET_ID */
#if defined ( kXcpStationIdLength )
  V_MEMROM0 MEMORY_ROM vuint8 kXcpStationId[kXcpStationIdLength] = kXcpStationIdString;
#endif
