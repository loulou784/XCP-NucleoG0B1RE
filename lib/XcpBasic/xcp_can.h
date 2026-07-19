/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   XCP on CAN transport layer glue for the STM32 FDCAN peripheral.
|                Bridges HAL_FDCAN callbacks to the Vector XCP Basic protocol
|                layer (XcpBasic.c).
----------------------------------------------------------------------------*/
#ifndef XCP_CAN_H
#define XCP_CAN_H

#include "stm32g0xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Standard CAN identifiers used for the XCP transport.
   CRO = Command Receive Object   (master -> slave, filtered into RX FIFO0)
   DTO = Data Transmission Object (slave -> master responses/events) */
#define XCP_CAN_CRO_ID 0x7E1u
#define XCP_CAN_DTO_ID 0x7E0u

/* Configures the RX filter/interrupt, starts the peripheral and initializes
   the XCP protocol layer. Call once after MX_FDCAN1_Init(). */
void XcpCan_Init(FDCAN_HandleTypeDef *hfdcan);

/* Feed a received CAN frame into the XCP command processor.
   Call from HAL_FDCAN_RxFifo0Callback() for frames on XCP_CAN_CRO_ID. */
void XcpCan_OnRxMessage(const FDCAN_RxHeaderTypeDef *header, const uint8_t *data);

/* Trigger XCP event channel `event`: services any DAQ list currently
   running on that channel, sampling and sending its measurements. Call
   periodically from the application (e.g. every 100ms from the main loop). */
void XcpCan_Event(uint8_t event);

#ifdef __cplusplus
}
#endif

#endif /* XCP_CAN_H */
