"""Use the running Launcher 3.1.0 serial console to install a new app."""
import argparse
import hashlib
from pathlib import Path
import re
import time

import serial
from serial.tools import list_ports

APP = Path(__file__).parent / "dist" / "Salary.bin"
ALIGNMENT = 65536
CHUNK = 2048


def read_app():
    data = APP.read_bytes()
    if (data[:1] != b"\xe9" or data[12:14] != b"\x09\x00" or
            data[32:36] != b"2T\xcd\xab" or data[23] != 1 or
            hashlib.sha256(data[:-32]).digest() != data[-32:]):
        raise ValueError("Нужен файл приложения Salary.bin для ESP32-S3.")
    return data


def responses(port, timeout=5):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        line = port.readline().decode("utf-8", errors="replace").strip()
        if line.startswith("ERR"):
            raise ValueError(line)
        if line:
            yield line
    raise ValueError("Нет ответа. Открой главное меню Launcher 3.1.0 клавишей Enter.")


def expect(port, pattern, timeout=5):
    for line in responses(port, timeout):
        if re.fullmatch(pattern, line):
            return
        if line.startswith(("Launcher ", "M5Stack ", "READY ", "ACK ")):
            raise ValueError(f"Неожиданный ответ устройства — {line}")


def align(size):
    return (size + ALIGNMENT - 1) // ALIGNMENT * ALIGNMENT


def check_launcher(port, size):
    port.write(b"version\n")
    expect(port, r"Launcher v?3\.1\.0")
    port.write(b"whoami\n")
    expect(port, r"M5Stack Cardputer(?: ADV)?")
    port.write(b"partitions\n")
    expect(port, "== Partition table ==")
    for line in responses(port):
        if line.startswith("Flash size:"):
            raise ValueError("Нет свободного участка для приложения. Установка отменена.")
        match = re.match(r"<free>\s+offset=(0x[0-9a-f]+) size=(0x[0-9a-f]+)", line, re.I)
        if match:
            offset, length = (int(value, 16) for value in match.groups())
            if align(offset) + align(size) <= offset + length:
                return


def install(port, data):
    size = len(data)
    check_launcher(port, size)
    # The firmware command allocates a new slot. Never use overwrite.
    port.write(f"flash firmware Salary {size}\n".encode())
    expect(port, f"READY {size}", 15)
    for start in range(0, size, CHUNK):
        chunk = data[start:start + CHUNK]
        if port.write(chunk) != len(chunk):
            raise ValueError("Передача прервана.")
        sent = start + len(chunk)
        expect(port, f"ACK {sent}/{size}", 10)
        if start % (CHUNK * 32) == 0 or sent == size:
            print(f"Передано {100 * sent // size}%", end="\r", flush=True)
    expect(port, "OK flashed, rebooting", 60)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    data = read_app()
    ports = [p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x303A, 0x1001)]
    print(f"Salary.bin — {len(data)} байт. Нужно {align(len(data)) // 1024} КиБ подряд.")
    if args.check:
        print("Порты ESP32-S3", ports)
        return
    if len(ports) != 1:
        raise ValueError("Подключи один Cardputer или Cardputer ADV и открой главное меню Launcher.")
    print(f"Открой главное меню Launcher 3.1.0 на Cardputer или Cardputer ADV ({ports[0]}).")
    if input("Установить Salary в новый слот и перезапустить? YES для установки > ") != "YES":
        return
    with serial.Serial(ports[0], 115200, timeout=0.5, write_timeout=5) as port:
        port.reset_input_buffer()
        install(port, data)
    print("\nLauncher подтвердил установку Salary и перезагрузку.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        raise SystemExit(str(error))
