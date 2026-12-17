"""Export only the ESP32-S3 application for Launcher, with no flash layout."""
from pathlib import Path
import hashlib
import subprocess

Import("env")

if any(target.startswith("upload") or target == "erase" for target in COMMAND_LINE_TARGETS):
    Exit("Use Launcher WebUI or Install.command. Direct upload would replace Launcher.")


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
    binary, checksum = (Path(str(t)) for t in target)
    binary.parent.mkdir(exist_ok=True)
    binary.write_bytes(data)
    checksum.write_text(f"{hashlib.sha256(data).hexdigest()}  {binary.name}\n")


package = env.Command(
    ["$PROJECT_DIR/dist/Kopeika.bin", "$PROJECT_DIR/dist/Kopeika.sha256"],
    "$BUILD_DIR/${PROGNAME}.bin",
    package_app,
)
env.Default(package)
