"""Build the Launcher app, sharing archive and separate M5Burner image."""
from pathlib import Path
import hashlib
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile

Import("env")

if any(target.startswith("upload") or target == "erase" for target in COMMAND_LINE_TARGETS):
    Exit("Use Launcher WebUI or Install.command. Direct upload would replace Launcher.")


VERSION = "0.2.6"
DIST = Path(env.subst("$PROJECT_DIR")) / "dist"
BURNER = DIST / "M5Burner"
# Keep existing download paths in sync without creating extra copies on a fresh checkout.
APP_DIRS = [DIST] + [d for d in (DIST / "wifi", DIST / "refresh") if d.is_dir()]
EXTRAS = env["FLASH_EXTRA_IMAGES"]
ASSETS = {
    "NOTICES.txt": "NOTICES.txt",
    "cover.png": "preview/pay.png",
    "description.txt": "m5burner/description.txt",
    "changelog.txt": "m5burner/changelog.txt",
}


def write_checksum(path, data):
    path.with_suffix(".sha256").write_text(f"{hashlib.sha256(data).hexdigest()}  {path.name}\n")


def readme(folder):
    return (DIST.parent / folder / "README.txt").read_text(encoding="utf-8").format(version=VERSION)


def package_app(source, target, env):
    app = Path(str(source[0]))
    data = app.read_bytes()
    # ESP image, chip ID 9, esp_app_desc magic at the first segment's start.
    if data[0] != 0xE9 or data[12:14] != b"\x09\x00" or data[32:36] != b"2T\xcd\xab":
        raise ValueError("Expected an ESP32-S3 application image")
    if data[23] != 1 or hashlib.sha256(data[:-32]).digest() != data[-32:]:
        raise ValueError("Invalid ESP application digest")
    subprocess.run([env.subst("$PYTHONEXE"), env.subst("$OBJCOPY"),
                    "--chip", "esp32s3", "image_info", str(app)], check=True)
    BURNER.mkdir(parents=True, exist_ok=True)
    full = BURNER / "Salary-ADV-FULL.bin"
    images = []
    for offset, path in EXTRAS:
        images.extend([offset, env.subst(str(path))])
    subprocess.run([env.subst("$PYTHONEXE"), env.subst("$OBJCOPY"), "--chip", "esp32s3",
                    "merge_bin", "-o", str(full), *images, env.subst("$ESP32_APP_OFFSET"),
                    str(app)], check=True)
    firmware = full.read_bytes()
    if firmware[0x10000:] != data:
        raise ValueError("M5Burner image does not contain Salary at 0x10000")
    write_checksum(full, firmware)
    for name, path in ASSETS.items():
        (BURNER / name).write_bytes((DIST.parent / path).read_bytes())
    (BURNER / "README.txt").write_text(readme("m5burner"), encoding="utf-8")

    for folder in APP_DIRS:
        binary = folder / "Salary.bin"
        binary.write_bytes(data)
        write_checksum(binary, data)
    with ZipFile(DIST / "Salary-Cardputer.zip", "w", ZIP_DEFLATED) as archive:
        archive.writestr("README.txt", readme("launcher"))
        for name in ("Salary.bin", "Salary.sha256"):
            archive.write(DIST / name, name)
        archive.write(DIST.parent / "NOTICES.txt", "NOTICES.txt")
    legacy = DIST / "Salary-Cardputer-ADV.zip"
    if legacy.exists():
        legacy.write_bytes((DIST / "Salary-Cardputer.zip").read_bytes())


outputs = [d / name for d in APP_DIRS for name in ("Salary.bin", "Salary.sha256")]
outputs.append(DIST / "Salary-Cardputer.zip")
outputs.extend(BURNER / name for name in
               ("Salary-ADV-FULL.bin", "Salary-ADV-FULL.sha256", "README.txt", *ASSETS))
package = env.Command(
    [str(path) for path in outputs],
    ["$BUILD_DIR/${PROGNAME}.bin", *(path for _, path in EXTRAS), "build_launcher.py",
     "launcher/README.txt", "m5burner/README.txt", *ASSETS.values()],
    package_app,
)
env.Default(package)
