// CCID peer: a simulated card that answers APDUs and Escapes with recognisable
// transforms, so the host side can tell which handler a message reached.
#include "EspUsbDevice.h"

EspUsbDevice device;
EspUsbDeviceCcid card(device);

static const uint8_t ATR[] = {0x3b, 0x80, 0x01, 0x81};
static volatile uint32_t apdus = 0;
static volatile uint32_t escapes = 0;

void setup()
{
  Serial.begin(115200);
  delay(500);

  card.onApdu([](const uint8_t *data, size_t length, uint8_t *reply, size_t capacity)
              {
                if (length + 2 > capacity)
                {
                  return size_t(0);
                }
                for (size_t i = 0; i < length; ++i)
                {
                  reply[i] = data[i] ^ 0x31;
                }
                reply[length] = 0x90;
                reply[length + 1] = 0x00;
                apdus++;
                return length + 2;
              });
  card.onEscape([](const uint8_t *data, size_t length, uint8_t *reply, size_t capacity)
                {
                  if (length > capacity)
                  {
                    return size_t(0);
                  }
                  for (size_t i = 0; i < length; ++i)
                  {
                    reply[i] = data[i] ^ 0x57;
                  }
                  escapes++;
                  return length;
                });

  EspUsbCcidConfig ccidConfig;
  ccidConfig.name = "EspUsbHost test card";
  bool ok = card.configure(ccidConfig) == ESP_OK && card.insertCard(ATR, sizeof(ATR));

  EspUsbDeviceConfig config;
  config.vid = 0x303a;
  config.pid = 0x4035;
  config.manufacturer = "EspUsbDevice";
  config.product = "EspUsbDevice CCID";
  config.serialNumber = "espusb-ccid";
  ok = ok && device.begin(config);
  Serial.printf("DEVICE_STARTED ok=%u\n", ok ? 1 : 0);
}

void loop()
{
  if (Serial.available() > 0)
  {
    const char command = Serial.read();
    if (command == '?')
    {
      Serial.printf("DEVICE_READY apdu=%lu escape=%lu\n",
                    static_cast<unsigned long>(apdus),
                    static_cast<unsigned long>(escapes));
    }
  }
  delay(1);
}
