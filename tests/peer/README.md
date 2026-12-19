# Peer Tests

> 日本語版: [README.ja.md](README.ja.md)

`tests/peer` contains two-board tests. One ESP32-S3 runs an EspUsbHost sketch as
the USB host, and the peer ESP32-S3 runs a matching USB Device sketch.

Most tests are kept as the baseline that checks Host interoperability with the
Arduino Core standard Device stack. A test pairs with the sibling
`EspUsbDevice` library only when Arduino Core cannot express the device at all
(`usb_vendor`, `usb_ncm`, `usb_ncm_throughput`, `hid_keyboard_composite`,
`hid_keyboard_nkro`, `usb_audio_uac2`); see [../TEST_PLAN.md](../TEST_PLAN.md).

Each directory here is one module and holds **one test**, whose parts are written
as named checks. Adding coverage means adding a check to the existing test, not a
new test. The reasoning, the two exceptions and the reversed-checks audit are in
[../TEST_PLAN.md](../TEST_PLAN.md), *How the tests are structured*.

Run from `tests`:

```sh
uv run --env-file .env pytest peer/

# Same run with every module's checks back to front. A check that passes in only
# one order is a design error; this costs no extra upload, so run it often.
ESPUSBHOST_REVERSE_CHECKS=1 uv run --env-file .env pytest peer/
```

## Verification on 2026-10-16

Two ESP32-S3 boards ran arduino-esp32 3.3.12 at full speed. With capture and
pull playback active together, `usb_audio` received 127,954 bytes over the
peer's 2,000 ms stream (about 63,977 B/s), with zero PCM sequence errors.
Both ordinary and USB-callback-triggered playback delivered the finite source's
expected sum, 8,390,656; extra received bytes were silence. Capture stopped,
stayed stopped, and restarted. `usb_video_bulk`, using the pinned EspUsbDevice
2.5.1 peer, passed five start/stop cycles with complete 8,192-byte pattern
frames and no header, payload or packet errors. These checks do not establish
microphone + camera concurrency or high-speed behavior.

The existing isochronous UVC and UAC2 regressions also passed (10 tests),
including five attach/detach cycles each with constant free heap. Together with
the audio, bulk-video and HID vendor delivery checks, 13 hardware tests passed;
the host unit suite passed all 15 tests.

## Hardware wiring

The host board and the peer board must be connected via USB.

Connecting them with a standard USB cable also shares the VBUS (5 V) line between the two boards, which can be problematic when both boards are already powered from separate USB connections (e.g., both plugged into a PC). In that case, connecting only the data lines is safer.

On ESP32-S3, the USB D− and D+ signals are on GPIO19 and GPIO20. Wire only these two pins between the two boards (and a shared GND) and leave the VBUS line unconnected:

| Host board | Peer board |
|------------|------------|
| GPIO19 (D−) | GPIO19 (D−) |
| GPIO20 (D+) | GPIO20 (D+) |
| GND | GND |

> **Note:** If you use a USB cable with the VBUS line cut, or a data-only cable, you can connect normally without worrying about power conflicts.

Peer tests use these Arduino CLI profile names:

- `s3_host` / `s3_device`: the S3 <-> S3 pair (combo `s3`)
- `s3b_host` / `s3b_device`, `s2_host` / `s2_device`: the second S3 and the S2 (combos `s3_s2`, `s2_s3`)
- `p4_hs_host` / `p4_hs_device`, `p4x_hs_host` / `p4x_hs_device`: the P4 and P4X wired OTG HS to OTG HS (combos `p4_p4x_hs`, `p4x_p4_hs`)
- `s31_host` / `p4xb_hs_device`: an ESP32-S31 whose USB-A host port is wired to a second P4X's OTG HS (combo `s31_p4x_hs`; arduino-esp32 4.0.0 and later)

The names match EspUsbDevice's tests, so the same `.env` port names apply.

Set matching serial ports in `.env`:

```sh
TEST_SERIAL_PORT_S3_HOST=/dev/ttyACM0
TEST_SERIAL_PORT_PEER_DEVICE_S3_DEVICE=/dev/ttyUSB0
```

Current coverage:

- `hid_logic`: HID helper logic checks that do not require a peer device.
- `custom_hid`: pairs with an Arduino Core standard Custom HID-style device.
- `hid_keyboard`: pairs with an Arduino Core standard USB keyboard device. Also verifies HID listener coexistence with the single callback, capacity and invalid-operation failures, removal, registration order, persistent mutable callback state, and next-event mutation semantics.
- `hid_mouse`: pairs with an Arduino Core standard USB mouse device.
- `hid_mouse_report`: pairs with a custom HID device declaring the report-protocol mouse layout issue #39 reports for a Logitech G502 HERO (16 buttons, 16-bit X/Y, wheel and AC Pan in 8 bytes, no report ID). Verifies the fields are located from the report descriptor rather than assumed to be the boot layout: 16-bit deltas, a Y-only report producing an event instead of looking idle, X movement not leaking into the wheel, AC Pan, and button 16 in the high byte of `buttonMask`. The Arduino Core `USBHIDMouse` used by `hid_mouse` can only produce the boot layout, which is the one layout that works without reading the descriptor.
- `hid_keyboard_mouse`: pairs with an Arduino Core standard keyboard + mouse composite device.
- `hid_keyboard_nkro`: pairs with an `EspUsbDeviceHidKeyboard` NKRO keyboard from the sibling `EspUsbDevice` library. Verifies bitmap-report decoding (8-key chord) and that `setKeyboardLeds()` reaches the keyboard in report protocol.
- `hid_keyboard_composite`: pairs with an `EspUsbDevice` composite HID device (keyboard + consumer control + mouse in one interface with report IDs, no boot interface). Verifies each input reaches its host callback and that `setKeyboardLeds()` delivers the LED output report by report ID.
- `hid_consumer_control`: pairs with an Arduino Core standard consumer control device.
- `hid_system_control`: pairs with an Arduino Core standard system control device, including delivery with listeners only and no single callback.
- `hid_gamepad`: pairs with an Arduino Core standard gamepad device.
- `hid_vendor`: pairs with an Arduino Core standard vendor HID device.
- `usb_serial`: pairs with an Arduino Core standard USB CDC device.
- `usb_midi`: pairs with an Arduino Core standard USB MIDI device. Also covers the MIDI and device-lifecycle listener APIs; one test reboots the peer on purpose, because the device core has no USB detach API and a reboot is the only way to hand the host a real disconnect.
- `usb_msc`: pairs with an Arduino Core standard `USBMSC` device backed by a 16-block x 512-byte RAM disk. Covers capacity queries (32- and 64-bit variants), Inquiry, Max LUN and LUN selection, Request Sense, Test Unit Ready / wait-ready, Synchronize Cache, single-block, multi-block and chunked write/read round trips verified against the peer's memory, rejection of out-of-range accesses, and a failed write being reported (the peer fails one write on request). It also covers `end()`/restart twice: with the device attached, and with the device list empty because the peer is rebooting, which is the case that left the host library installed (issue #42).
- `usb_msc_fat`: pairs with an Arduino Core standard `USBMSC` device whose 256-block x 512-byte RAM disk the peer formats itself with `f_mkfs()` and populates with `PEER.TXT` before USB comes up, so the volume is produced by the same FatFs the host mounts it with. Covers `mscMount()` / `mscUnmount()` / `mscMounted()`, reading the peer's file through the VFS path, the reported sequence of mount, unmount, `end()`, `begin()` and mount again, and `end()` releasing a volume that is still mounted (issue #42) rather than stranding the FatFs drive slot and VFS path. Note that this peer answers SYNCHRONIZE CACHE inconsistently — the same command passes once and comes back with CSW status 1 the next time — so the `y` command is a diagnostic probe and is deliberately not asserted on; the library degrades to skipping it per device, and an unmount stays successful either way.
- `usb_audio`: pairs with a UAC1 `USBAudioCard` headset. Checks simultaneous microphone capture and pull playback, PCM sequence continuity and output sample sum, records capture throughput, and verifies capture stop/restart.
- `usb_audio_uac2`: pairs with an `EspUsbAudioFunction` headset from the sibling `EspUsbDevice` library, selected as UAC2. `USBAudioCard` is UAC1 only, so this is the one audio configuration the Arduino Core device stack cannot produce. Covers the class revision, the Clock Source sample rates (read with a `SAM_FREQ` `RANGE` request, since UAC2 descriptors do not carry them), the 4-byte / 2-bit Feature Unit controls with the volume `RANGE` request, the feedback IN endpoint being kept out of the stream list and instead polled to pace the OUT packets (`f`: the reported rate near 48 kHz, the pacing rate following it, and updates continuing to arrive), OUT/IN streaming, and — not UAC2-specific — starting with zeroed format arguments so the library resolves the best format itself.
- `usb_vendor`: pairs with `EspUsbDeviceVendor` from the sibling `EspUsbDevice` library.
- `usb_vendor_read`: the same pairing, for the shape of the bulk IN transfers underneath. The peer streams a 0..255 ramp of a requested length instead of echoing, so the host can check that the same bytes arrive in the same order whether they come one packet at a time, in one 8 KB transfer, or over a read queue with two transfers in flight. Covers the default read size, `vendorOpen()`'s read transfer size and its refusal to be re-opened with a different one, `vendorReadQueueBegin()` / `vendorReadQueueEnd()`, the rejection of invalid queue shapes, and `vendorReadSync()` being refused while the queue owns the endpoint. It is a correctness test: the throughput sweep is `manual/vendor_bulk_in_throughput`, because a full-speed S3 pairing cannot show what the transfer shape is worth on a high-speed bus.
- `ccid`: an EspUsbDevice simulated card. The host powers it on and sends one APDU and one Escape; the card answers each with its own transform, so the test sees which handler each message reached. Written for `ccidEscape()` sending message type 0x6E (IccClock) instead of 0x6B (Escape). EspUsbDevice 3.4.1 and earlier still take 0x6E as the Escape, so against them the Escape check fails; use a `*_local` device profile until a release with the matching fix is in the catalog.
- `usb_video_bulk`: uses the same patterned camera as `usb_video`, configured for bulk streaming with a 128-byte payload buffer. Checks multi-packet UVC payload assembly and stop/restart.
- `usb_video`: pairs with an `EspUsbDeviceVideo` camera from the sibling `EspUsbDevice` library, advertising one MJPEG format at 320x240, 15 fps. Covers UVC end to end: the VideoControl header, the VideoStreaming input header, the Format/Frame descriptor tree flattened into one stream per format/frame pair, `espUsbHostSelectVideoStream()` resolving a caller's request and refusing a size, rate or format the camera does not offer, then Probe/Commit, alternate selection, frame assembly and a clean stop and restart. Also that a camera unplugged mid-stream is enumerated again when it comes back, which is a claim the disconnect path has to release even though the device is already gone. The peer's frames carry `buffer[i] = i + n`, so the host checks the reassembled bytes rather than only their count — a payload header left in the image data, a dropped payload or two frames joined together each break the pattern and none would show up in a byte count. Every descriptor value is compared against a number the peer prints from its own descriptor builder rather than against a constant written into the test, so a decoding mistake shows up as the two boards disagreeing. The peer is deliberately small in two ways, both forced by the core rather than by the library: its configuration descriptor must stay under `CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE` (256 bytes on arduino-esp32 3.3.11) or the host cannot enumerate it at all, and it configures its isochronous payload to 112 bytes because a full-speed host cannot receive isochronous IN packets much above 120 bytes. The first check asserts the descriptor limit, so the day it stops fitting is reported as a size failure rather than as a decoding failure.
- `usb_ncm`: pairs with an `EspUsbDeviceNet` (CDC-NCM) device from the sibling `EspUsbDevice` library. The host attaches the USB NIC as a DHCP-client lwIP netif, gets a `192.168.7.x` lease from the device's DHCP server, and fetches a fixed page over HTTP.
- `usb_ncm_throughput`: the same pairing under sustained load, driving a TCP sink (port 9000) and a TCP source (port 9001) on the device for 5 s each and checking that both directions keep moving, that the bulk OUT reports no failures, and that no NTB is dropped for exceeding the negotiated size. The peer configures an 8192-byte IN NTB (`EspUsbNetConfig::ntbInBytes`) with three transmit buffers, and the device writes in bursts, so it batches several datagrams per NTB the way a real USB NIC does — the configuration that exposed the host dropping every NTB above its formerly fixed 3200-byte buffer. Keep that peer configuration: `usb_ncm` produces one datagram per NTB and cannot see the regression. The test checks the negotiated size and fails loudly if the peer advertises 3200 or less.

Planned coverage:

- Host-side regression tests that can be reproduced with the Arduino Core standard Device stack.
- Minimal Host-side reproductions for issues first found in EspUsbDevice tests.
