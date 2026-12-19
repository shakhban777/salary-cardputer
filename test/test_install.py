"""Test the Launcher protocol with the built app and a simulated USB port."""
from collections import deque
import unittest
from unittest.mock import patch

import install_usb as usb


class Launcher:
    def __init__(self, version="3.1.0", device="M5Stack Cardputer ADV", offset=0x170000,
                 length=0x180000):
        self.replies = deque([
            f"Launcher {version}", device, "== Partition table ==",
            "app0             type=app  subtype=test      offset=0x010000 size=0x150000",
            f"<free>           offset=0x{offset:06X} size=0x{length:06X}",
            "Flash size: 8 MB, free total: 1.5 MB",
        ])
        self.commands = []
        self.payload = bytearray()
        self.size = None

    def readline(self):
        if not self.replies:
            raise AssertionError("Unexpected read")
        return (self.replies.popleft() + "\r\n").encode()

    def write(self, buf):
        if self.size is None:
            self.commands.append(buf)
            if buf.startswith(b"flash firmware Salary "):
                self.size = int(buf.split()[-1])
                self.replies.append(f"READY {self.size}")
        else:
            if len(buf) != min(2048, self.size - len(self.payload)):
                raise AssertionError("Incorrect chunk size")
            self.payload.extend(buf)
            self.replies.append(f"ACK {len(self.payload)}/{self.size}")
            if len(self.payload) == self.size:
                self.replies.append("OK flashed, rebooting")
        return len(buf)


class InstallerTest(unittest.TestCase):
    @patch("builtins.print")
    def test_new_slot(self, _):
        app = usb.read_app()
        for device in ("M5Stack Cardputer", "M5Stack Cardputer ADV"):
            with self.subTest(device=device):
                self.check_new_slot(device, app)

    def check_new_slot(self, device, app):
        port = Launcher(device=device, length=usb.align(len(app)))
        usb.install(port, app)
        self.assertEqual(port.commands, [
            b"version\n", b"whoami\n", b"partitions\n",
            f"flash firmware Salary {len(app)}\n".encode(),
        ])
        self.assertEqual(port.payload, app)
        self.assertFalse(port.replies)

    def test_incompatible_device_or_no_aligned_space(self):
        for port in [Launcher(version="2.9.0"), Launcher(device="M5Stack CoreS3"),
                     Launcher(device="M5Stack Cardputer ADV Plus"),
                     Launcher(offset=0x171000), Launcher(length=0x170000)]:
            with self.assertRaises(ValueError):
                usb.install(port, bytes(0x170001))
            self.assertFalse(any(cmd.startswith(b"flash") for cmd in port.commands))

    def test_reject_invalid_file(self):
        with patch.object(usb.APP.__class__, "read_bytes", return_value=b"\xe9" + bytes(100)):
            with self.assertRaises(ValueError):
                usb.read_app()

    def test_failed_write_stops_stream(self):
        port = Launcher()
        port.replies.append("ERR flash failed")
        with self.assertRaisesRegex(ValueError, "flash failed"):
            usb.install(port, bytes(4096))
        self.assertFalse(port.payload)
