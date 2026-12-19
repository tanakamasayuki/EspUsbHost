// CCID host side: power the simulated card on, then send it an APDU and an
// Escape. The peer answers each with its own transform, so a message that
// reaches the wrong handler on the reader (or none) shows up here.
#include "EspUsbHost.h"

EspUsbHost usb;

static constexpr uint16_t CCID_VID = 0x303a;
static constexpr uint16_t CCID_PID = 0x4035;

static volatile uint8_t deviceAddress = 0;
static bool hostStarted = false;

// The host is started and stopped by the test (Q / G / H), as in the other peer
// sketches: a host running while the peer is flashed records those resets.
static void startHost()
{
  if (hostStarted)
  {
    return;
  }
  if (!usb.begin())
  {
    Serial.printf("HOST_BEGIN_FAILED %s\n", usb.lastErrorName());
    return;
  }
  hostStarted = true;
}

static void stopHost()
{
  usb.end();
  hostStarted = false;
  deviceAddress = 0;
  Serial.println("HOST_STATE idle devices=0");
}

static void exchange()
{
  const uint8_t address = deviceAddress;
  const bool opened = address != 0 && usb.ccidOpen(address);

  uint8_t atr[16];
  size_t atrLength = 0;
  const bool powered = opened &&
                       usb.ccidPowerOn(atr, sizeof(atr), &atrLength, ESP_USB_HOST_CCID_VOLTAGE_AUTO, 0, address);

  uint8_t tx[16];
  uint8_t rx[32];
  for (size_t i = 0; i < sizeof(tx); ++i)
  {
    tx[i] = static_cast<uint8_t>(i * 13 + 5);
  }

  size_t apduLength = 0;
  uint16_t status = 0;
  bool apduOk = powered && usb.ccidApdu(tx, sizeof(tx), rx, sizeof(rx), &apduLength, &status, 0, address) &&
                apduLength == sizeof(tx) && status == 0x9000;
  for (size_t i = 0; apduOk && i < sizeof(tx); ++i)
  {
    apduOk = rx[i] == static_cast<uint8_t>(tx[i] ^ 0x31);
  }

  size_t escapeLength = 0;
  bool escapeOk = powered && usb.ccidEscape(tx, sizeof(tx), rx, sizeof(rx), &escapeLength, 0, address) &&
                  escapeLength == sizeof(tx);
  for (size_t i = 0; escapeOk && i < sizeof(tx); ++i)
  {
    escapeOk = rx[i] == static_cast<uint8_t>(tx[i] ^ 0x57);
  }

  Serial.printf("CCID_EXCHANGE open=%u power=%u atr=%u apdu=%u escape=%u\n",
                opened ? 1 : 0,
                powered ? 1 : 0,
                static_cast<unsigned>(atrLength),
                apduOk ? 1 : 0,
                escapeOk ? 1 : 0);
}

void setup()
{
  Serial.setTxBufferSize(4096);
  Serial.begin(115200);
  delay(500);

  usb.onDeviceConnected([](const EspUsbHostDeviceInfo &device)
                        {
                          if (device.vid == CCID_VID && device.pid == CCID_PID)
                          {
                            deviceAddress = device.address;
                          }
                        });
  usb.onDeviceDisconnected([](const EspUsbHostDeviceInfo &device)
                           {
                             if (device.address == deviceAddress)
                             {
                               deviceAddress = 0;
                             }
                           });

  Serial.println("HOST_STATE idle devices=0");
}

void loop()
{
  if (Serial.available() > 0)
  {
    const char command = Serial.read();
    if (command == 'Q')
    {
      Serial.printf("HOST_STATE %s devices=%u ccid=%u\n",
                    hostStarted ? "running" : "idle",
                    static_cast<unsigned>(usb.deviceCount()),
                    deviceAddress != 0 ? 1 : 0);
    }
    else if (command == 'G')
    {
      startHost();
    }
    else if (command == 'H')
    {
      stopHost();
    }
    else if (command == 'x')
    {
      exchange();
    }
  }
  delay(1);
}
