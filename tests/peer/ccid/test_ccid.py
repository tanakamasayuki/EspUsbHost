"""CCID: power on, an APDU and an Escape against a simulated card.

The peer card answers an APDU with every byte XORed with 0x31 and an Escape with
every byte XORed with 0x57, so the host can tell that each message reached the
handler it was meant for.

ccidEscape() used to send message type 0x6E. CCID 1.1 section 6.1 defines
PC_to_RDR_Escape as 0x6B; 0x6E is PC_to_RDR_IccClock. A reader that follows the
specification (a real one, TinyUSB, EspUsbDevice after its fix) took the Escape
for an IccClock, so it never reached the reader's Escape handling. A Sony RC-S300
failed every Escape for this reason.
"""
from pexpect.exceptions import TIMEOUT

import pytest


def _poll_state(dut, pattern, attempts=100):
    for _ in range(attempts):
        dut.write("Q")
        try:
            return dut.expect(pattern, timeout=2)
        except TIMEOUT:
            continue
    raise AssertionError(f"the host never reported {pattern!r}")


@pytest.fixture(autouse=True)
def usb_host(dut, peers):
    """Start the host after the peer is flashed, and stop it however the test ends.

    See peer/usb_vendor/test_usb_vendor.py for why the host is gated and why
    `peers` is requested.
    """
    _poll_state(dut, r"HOST_STATE (?:idle|running) devices=\d+")
    dut.write("G")
    yield
    dut.write("H")
    dut.expect_exact("HOST_STATE idle devices=0")


def test_ccid_apdu_and_escape_reach_their_handlers(dut, peers):
    """
    Expected result (pass):  the card powers on with its 4-byte ATR, and both the
                             APDU and the Escape come back with their own
                             transform.
    Expected result (fail):  escape=0 -- the Escape went out under another
                             message type and the reader did not treat it as one.
    """
    _poll_state(dut, r"HOST_STATE running devices=[1-9]\d* ccid=1")
    dut.write("x")
    dut.expect_exact("CCID_EXCHANGE open=1 power=1 atr=4 apdu=1 escape=1", timeout=15)

    device = peers["device"]
    device.write("?")
    device.expect_exact("DEVICE_READY apdu=1 escape=1", timeout=5)
