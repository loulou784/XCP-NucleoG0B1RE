/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   XCP on CAN transport layer glue for the STM32 FDCAN peripheral.
----------------------------------------------------------------------------*/
#include <string.h>
#include "xcp_can.h"
#include "XcpBasic.h"

static FDCAN_HandleTypeDef *s_hfdcan;

void XcpCan_Init(FDCAN_HandleTypeDef *hfdcan)
{
  FDCAN_FilterTypeDef filter = {0};

  s_hfdcan = hfdcan;

  /* Accept only the CRO id, route it to RX FIFO0 */
  filter.IdType = FDCAN_STANDARD_ID;
  filter.FilterIndex = 0;
  filter.FilterType = FDCAN_FILTER_MASK;
  filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
  filter.FilterID1 = XCP_CAN_CRO_ID;
  filter.FilterID2 = 0x7FFu; /* exact-match mask */
  HAL_FDCAN_ConfigFilter(hfdcan, &filter);

  /* Reject anything that doesn't match a filter, reject remote frames */
  HAL_FDCAN_ConfigGlobalFilter(hfdcan, FDCAN_REJECT, FDCAN_REJECT, FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE);

  /* RX FIFO0 and protocol-error (incl. Bus_Off) notifications both go to
     line 0, the only FDCAN line wired to an enabled NVIC IRQ here (see
     stm32g0xx_it.c). */
  HAL_FDCAN_ConfigInterruptLines(hfdcan, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, FDCAN_INTERRUPT_LINE0);
  HAL_FDCAN_ConfigInterruptLines(hfdcan, FDCAN_IT_GROUP_PROTOCOL_ERROR, FDCAN_INTERRUPT_LINE0);
  HAL_FDCAN_ActivateNotification(hfdcan, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);
  HAL_FDCAN_ActivateNotification(hfdcan, FDCAN_IT_BUS_OFF, 0);

  HAL_FDCAN_Start(hfdcan);

  XcpInit();
}

void XcpCan_OnRxMessage(const FDCAN_RxHeaderTypeDef *header, const uint8_t *data)
{
  if (header->Identifier != XCP_CAN_CRO_ID)
  {
    return;
  }
  XcpCommand((const vuint32 *)(const void *)data);
}

void XcpCan_Event(uint8_t event)
{
  XcpEvent(event);
}

/*****************************************************************************
| NAME:             HAL_FDCAN_ErrorStatusCallback
| CALLED BY:        HAL_FDCAN_IRQHandler
| DESCRIPTION:      Recover from Bus_Off. Repeated unacknowledged frames
|                    (e.g. no CAN adapter on the bus) raise the transmit
|                    error counter until the peripheral goes Bus_Off, after
|                    which it will not transmit or receive again on its own.
|                    Cycling Stop/Start re-requests Normal mode and lets the
|                    hardware run its Bus_Off recovery sequence (waiting for
|                    128 x 11 consecutive recessive bits on the bus).
******************************************************************************/
void HAL_FDCAN_ErrorStatusCallback(FDCAN_HandleTypeDef *hfdcan, uint32_t ErrorStatusITs)
{
  if ((ErrorStatusITs & FDCAN_IT_BUS_OFF) != 0U)
  {
    HAL_FDCAN_Stop(hfdcan);
    HAL_FDCAN_Start(hfdcan);
  }
}

/*****************************************************************************
| NAME:             ApplXcpInterruptDisable / ApplXcpInterruptEnable
| CALLED BY:        XCP Protocol Layer (XcpEvent)
| DESCRIPTION:      Guard the DAQ sampling critical section in XcpEvent()
|                    against a concurrent XcpCommand() call from the FDCAN
|                    RX ISR (TIM16_FDCAN_IT0_IRQn).
******************************************************************************/
void ApplXcpInterruptDisable(void)
{
  HAL_NVIC_DisableIRQ(TIM16_FDCAN_IT0_IRQn);
}

void ApplXcpInterruptEnable(void)
{
  HAL_NVIC_EnableIRQ(TIM16_FDCAN_IT0_IRQn);
}

/*****************************************************************************
| NAME:             ApplXcpSend
| CALLED BY:        XCP Protocol Layer
| DESCRIPTION:      Transmit one CTO/DTO message on the CAN bus.
******************************************************************************/
void ApplXcpSend(vuint8 len, const BYTEPTR msg)
{
  FDCAN_TxHeaderTypeDef txHeader = {0};
  uint8_t txData[8] = {0};

  if (len > sizeof(txData))
  {
    len = (vuint8)sizeof(txData);
  }
  memcpy(txData, msg, len);

  txHeader.Identifier = XCP_CAN_DTO_ID;
  txHeader.IdType = FDCAN_STANDARD_ID;
  txHeader.TxFrameType = FDCAN_DATA_FRAME;
  txHeader.DataLength = FDCAN_DLC_BYTES_8;
  txHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
  txHeader.BitRateSwitch = FDCAN_BRS_OFF;
  txHeader.FDFormat = FDCAN_CLASSIC_CAN;
  txHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
  txHeader.MessageMarker = 0;

  if (HAL_FDCAN_GetTxFifoFreeLevel(s_hfdcan) > 0)
  {
    HAL_FDCAN_AddMessageToTxFifoQ(s_hfdcan, &txHeader, txData);
  }
}

/*****************************************************************************
| NAME:             ApplXcpGetPointer
| CALLED BY:        XCP Protocol Layer
| DESCRIPTION:      Convert an XCP MTA (address extension + 32 bit address)
|                   into a C pointer. This project uses flat, byte addressed
|                   RAM, so the address is used directly - it is simply the
|                   address of the variable to calibrate/measure.
******************************************************************************/
MTABYTEPTR ApplXcpGetPointer(vuint8 addr_ext, vuint32 addr)
{
  (void)addr_ext;
  return (MTABYTEPTR)addr;
}
