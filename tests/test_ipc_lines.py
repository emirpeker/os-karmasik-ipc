"""Birleşik demoda girdi sınırlarını, üç PID'yi ve kanal sırasını doğrula."""

import re
import subprocess
from pathlib import Path

demo = Path(__file__).resolve().parents[1] / "build" / "ipc-demo"
# CRLF sınırdaki mesajı büyütmemeli. Son satırda satır sonu yok.
data = "\n" + "ş" * 498 + "\r\n" + "ş" * 499 + "\n" + "a" * 9000 + "\nabc\nXYZ"
result = subprocess.run(
    [demo], input=data.encode("utf-8"), stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT, check=True, timeout=10,
)
output = result.stdout.decode("utf-8")
pids = list(dict.fromkeys(re.findall(r"PID (\d+)", output)))
assert len(pids) == 3, output
parent, a, b = pids
expected = []
for size in (0, 996, 998, 9000, 3, 3):
    if not 1 <= size <= 996:
        expected.append(f"Ana süreç | {size} bayt reddedildi")
        continue
    expected.extend([
        f"Pipe | Ana süreç (PID {parent}) -> İşçi A (PID {a}) | {size} bayt",
        f"Shared memory | İşçi A (PID {a}) -> İşçi B (PID {b}) | {size} bayt",
        f"Unix socket | İşçi B (PID {b}) -> Ana süreç (PID {parent}) | ALINDI {size} bayt",
    ])
expected.append("EOF |")
lines = output.splitlines()
assert len(lines) == len(expected), output
for line, prefix in zip(lines, expected):
    assert line.startswith(prefix), (prefix, line)
print("[PASS] UTF-8, CRLF, boş ve uzun satır, üç PID, kanal sırası ve son satır")
