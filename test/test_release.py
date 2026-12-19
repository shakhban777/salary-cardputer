"""Check the files that users actually install or share."""
from hashlib import sha256
import unittest
from zipfile import ZipFile

from install_usb import APP, read_app


class ReleaseTest(unittest.TestCase):
    def test_same_application_in_every_package(self):
        app = read_app()
        dist = APP.parent
        checksum = f"{sha256(app).hexdigest()}  Salary.bin\n".encode()
        self.assertEqual(APP.with_suffix(".sha256").read_bytes(), checksum)
        for folder in (dist / "wifi", dist / "refresh"):
            if folder.is_dir():
                self.assertEqual((folder / "Salary.bin").read_bytes(), app)
                self.assertEqual((folder / "Salary.sha256").read_bytes(), checksum)
        with ZipFile(dist / "Salary-Cardputer.zip") as archive:
            self.assertEqual(archive.read("Salary.bin"), app)
            self.assertEqual(archive.read("Salary.sha256"), checksum)
            instructions = archive.read("README.txt").decode()
            self.assertIn("Launcher", instructions)
            self.assertIn("Cardputer и Cardputer ADV", instructions)
        full = dist / "M5Burner" / "Salary-ADV-FULL.bin"
        image = full.read_bytes()
        self.assertEqual(image[0], 0xe9)
        self.assertEqual(image[0x8000:0x8002], b"\xaa\x50")
        self.assertEqual(image[0x10000:], app)
        self.assertEqual(full.with_suffix(".sha256").read_text(),
                         f"{sha256(image).hexdigest()}  {full.name}\n")
