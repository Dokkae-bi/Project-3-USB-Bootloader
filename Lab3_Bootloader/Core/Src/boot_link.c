#include "boot_link.h"

#include "boot_proto.h"
#include "stm32l4xx_hal.h"
#include "usbd_cdc_if.h"

#define BOOT_LINK_MPS   64u    /* USB full-speed max packet size */

static boot_ring s_ring;
static uint8_t   s_paused;
static uint8_t   s_tx_pending;
static uint8_t   s_tx_byte;

/* The ST HAL unmasks the OUT-endpoint "NAK sent" interrupt on every USB bus
   reset. While the ring is full we deliberately stop re-arming the endpoint,
   so the host retries the packet and the device NAKs every retry - with the
   interrupt unmasked that is an interrupt per retry, which starves the main
   loop (it then cannot drain the ring or re-arm). We never use that event, so
   keep it masked. Cheap enough to redo from the loop, which also covers a
   bus reset after init. */
static void mask_out_nak_irq(void)
{
  USB_OTG_DeviceTypeDef *dev =
      (USB_OTG_DeviceTypeDef *)((uint32_t)USB_OTG_FS + USB_OTG_DEVICE_BASE);
  dev->DOEPMSK &= ~USB_OTG_DOEPMSK_NAKM;
}

void boot_link_init(void)
{
  mask_out_nak_irq();
  boot_ring_init(&s_ring);
  s_paused = 0;
  s_tx_pending = 0;
  s_tx_byte = 0;
}

/* Whole packets only. The endpoint is re-armed only while the ring still has a
   full max-packet of room, so a packet can never arrive with nowhere to go.
   When it does run out we simply stop re-arming: the host then sees NAKs and
   its write() blocks, which is the flow control this protocol depends on. */
void boot_link_on_rx(const uint8_t *buf, uint32_t len)
{
  boot_ring_push(&s_ring, buf, (uint16_t)len);

  if (boot_ring_room(&s_ring) < (int)BOOT_LINK_MPS) {
    s_paused = 1;
    return;
  }
  boot_cdc_rearm();
}

int boot_link_pop(uint8_t *b)
{
  return boot_ring_pop(&s_ring, b);
}

void boot_link_service(void)
{
  mask_out_nak_irq();

  if (s_paused && boot_ring_room(&s_ring) >= (int)BOOT_LINK_MPS) {
    s_paused = 0;
    boot_cdc_rearm();
  }

  if (s_tx_pending) {
    if (CDC_Transmit_FS(&s_tx_byte, 1u) == USBD_OK) {
      s_tx_pending = 0;
    }
  }
}

int boot_link_send(uint8_t b)
{
  /* Keep the status byte pending until CDC confirms it accepted it. This
     prevents a busy IN endpoint from silently losing R/K/E status bytes. */
  s_tx_byte = b;
  s_tx_pending = 1;

  if (CDC_Transmit_FS(&s_tx_byte, 1u) == USBD_OK) {
    s_tx_pending = 0;
    return 1;
  }
  return 0;
}
