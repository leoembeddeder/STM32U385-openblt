/*
 * TinyUSB device & WinUSB MS OS 2.0 descriptors for OpenBLT on STM32U385RGTxQ.
 * VID 0x1D50 / PID 0x60AC match Feaser OpenBLT MicroBoot.exe & BootCommander.exe.
 */
#include "tusb.h"
#include "stm32u3xx.h"

#define USB_VID   0x1D50
#define USB_PID   0x60AC
#if (CFG_TUD_WINUSB_ENABLED == 1)
#define USB_BCD   0x0201  /* >= 2.01 required for BOS descriptor */
#else
#define USB_BCD   0x0200
#endif

/* STM32U3 96-bit unique device identifier */
#define UID_STR_BYTE_LEN   (96U / 8U)
#define UID_STR_WORD_LEN   (UID_STR_BYTE_LEN / sizeof(uint32_t))

static char uniqueIdStr[(UID_STR_BYTE_LEN * 2U) + 1U] = "0123456789ABCDEF";

static void UniqueIdStrInit(void)
{
  static uint8_t initialized = 0U;
  uint8_t charIdx = 0U;
  union
  {
    uint8_t  b[UID_STR_BYTE_LEN];
    uint32_t w[UID_STR_WORD_LEN];
  } uidData;

  if (initialized == 0U)
  {
    uidData.w[0] = *(const volatile uint32_t *)(UID_BASE);
    uidData.w[1] = *(const volatile uint32_t *)(UID_BASE + 0x04U);
    uidData.w[2] = *(const volatile uint32_t *)(UID_BASE + 0x08U);
    initialized  = 1U;

    for (uint8_t idx = 0U; idx < UID_STR_BYTE_LEN; idx++)
    {
      uint8_t nibbles[2];
      nibbles[0] = (uint8_t)((uidData.b[idx] >> 4U) & 0x0FU);
      nibbles[1] = (uint8_t)(uidData.b[idx] & 0x0FU);
      for (uint8_t n = 0U; n < 2U; n++)
      {
        uniqueIdStr[charIdx++] = (char)((nibbles[n] < 10U) ? (nibbles[n] + '0')
                                                           : (nibbles[n] - 10U + 'A'));
      }
    }
    uniqueIdStr[charIdx] = '\0';
  }
}

tusb_desc_device_t const desc_device =
{
  .bLength            = sizeof(tusb_desc_device_t),
  .bDescriptorType    = TUSB_DESC_DEVICE,
  .bcdUSB             = USB_BCD,
  .bDeviceClass       = 0x00,
  .bDeviceSubClass    = 0x00,
  .bDeviceProtocol    = 0x00,
  .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
  .idVendor           = USB_VID,
  .idProduct          = USB_PID,
  .bcdDevice          = 0x0100,
  .iManufacturer      = 0x01,
  .iProduct           = 0x02,
  .iSerialNumber      = 0x03,
  .bNumConfigurations = 0x01
};

uint8_t const * tud_descriptor_device_cb(void)
{
  return (uint8_t const *)&desc_device;
}

enum
{
  ITF_NUM_VENDOR,
  ITF_NUM_TOTAL
};

#define CONFIG_TOTAL_LEN   (TUD_CONFIG_DESC_LEN + TUD_VENDOR_DESC_LEN)
#define EPNUM_VENDOR_OUT   0x01
#define EPNUM_VENDOR_IN    0x81

uint8_t const desc_fs_configuration[] =
{
  TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 150),
  TUD_VENDOR_DESCRIPTOR(ITF_NUM_VENDOR, 0, EPNUM_VENDOR_OUT, EPNUM_VENDOR_IN, 64),
};

uint8_t const * tud_descriptor_configuration_cb(uint8_t index)
{
  (void)index;
  return desc_fs_configuration;
}

#if (CFG_TUD_WINUSB_ENABLED == 1)
#define BOS_TOTAL_LEN             (TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN)
#define MS_OS_20_DESC_LEN         0x9E
#define VENDOR_REQUEST_MICROSOFT  1

uint8_t const desc_bos[] =
{
  TUD_BOS_DESCRIPTOR(BOS_TOTAL_LEN, 1),
  TUD_BOS_MS_OS_20_DESCRIPTOR(MS_OS_20_DESC_LEN, VENDOR_REQUEST_MICROSOFT)
};

uint8_t const * tud_descriptor_bos_cb(void)
{
  return desc_bos;
}

uint8_t const desc_ms_os_20[] =
{
  U16_TO_U8S_LE(0x000A), U16_TO_U8S_LE(MS_OS_20_SET_HEADER_DESCRIPTOR),
  U32_TO_U8S_LE(0x06030000), U16_TO_U8S_LE(MS_OS_20_DESC_LEN),

  U16_TO_U8S_LE(0x0014), U16_TO_U8S_LE(MS_OS_20_FEATURE_COMPATBLE_ID),
  'W', 'I', 'N', 'U', 'S', 'B', 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  U16_TO_U8S_LE(MS_OS_20_DESC_LEN - 0x0A - 0x14), U16_TO_U8S_LE(MS_OS_20_FEATURE_REG_PROPERTY),
  U16_TO_U8S_LE(0x0001), U16_TO_U8S_LE(0x0028),
  'D', 0x00, 'e', 0x00, 'v', 0x00, 'i', 0x00, 'c', 0x00, 'e', 0x00, 'I', 0x00, 'n', 0x00,
  't', 0x00, 'e', 0x00, 'r', 0x00, 'f', 0x00, 'a', 0x00, 'c', 0x00, 'e', 0x00, 'G', 0x00,
  'U', 0x00, 'I', 0x00, 'D', 0x00, 0x00, 0x00,

  U16_TO_U8S_LE(0x004E),
  '{', 0x00, '8', 0x00, '0', 0x00, '7', 0x00, '9', 0x00, '9', 0x00, '9', 0x00, 'C', 0x00,
  '3', 0x00, '-', 0x00, 'E', 0x00, '4', 0x00, 'E', 0x00, '0', 0x00, '-', 0x00, '4', 0x00,
  '0', 0x00, 'E', 0x00, 'A', 0x00, '-', 0x00, '8', 0x00, '1', 0x00, '8', 0x00, '8', 0x00,
  '-', 0x00, '4', 0x00, '8', 0x00, 'E', 0x00, '8', 0x00, '5', 0x00, '2', 0x00, 'B', 0x00,
  '5', 0x00, '4', 0x00, 'F', 0x00, '2', 0x00, 'B', 0x00, '}', 0x00, 0x00, 0x00
};

TU_VERIFY_STATIC(sizeof(desc_ms_os_20) == MS_OS_20_DESC_LEN, "Incorrect size");

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage,
                                tusb_control_request_t const *request)
{
  if (stage != CONTROL_STAGE_SETUP)
  {
    return true;
  }

  if ((request->bmRequestType_bit.type == TUSB_REQ_TYPE_VENDOR) &&
      (request->bRequest == VENDOR_REQUEST_MICROSOFT) &&
      (request->wIndex == 7U))
  {
    uint16_t total_len;
    memcpy(&total_len, desc_ms_os_20 + 8U, 2U);
    return tud_control_xfer(rhport, request, (void *)(uintptr_t)desc_ms_os_20, total_len);
  }

  return false;
}
#endif /* (CFG_TUD_WINUSB_ENABLED == 1) */

char const *string_desc_arr[] =
{
  (const char[]){ 0x09, 0x04 }, /* 0: English (0x0409) */
  "OpenBLT User",               /* 1: Manufacturer */
  "OpenBLT STM32U385",          /* 2: Product */
  uniqueIdStr,                  /* 3: Serial (96-bit MCU UID) */
};

static uint16_t _desc_str[32];

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
  uint8_t chr_count;
  (void)langid;

  UniqueIdStrInit();

  if (index == 0U)
  {
    memcpy(&_desc_str[1], string_desc_arr[0], 2U);
    chr_count = 1U;
  }
  else
  {
    if (index >= (sizeof(string_desc_arr) / sizeof(string_desc_arr[0])))
    {
      return NULL;
    }

    const char *str = string_desc_arr[index];
    chr_count = (uint8_t)strlen(str);
    if (chr_count > 31U)
    {
      chr_count = 31U;
    }

    for (uint8_t i = 0U; i < chr_count; i++)
    {
      _desc_str[1U + i] = (uint16_t)(unsigned char)str[i];
    }
  }

  _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8U) | ((2U * chr_count) + 2U));
  return _desc_str;
}
