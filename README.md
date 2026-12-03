# STM32L496 USB Bootloader

Demo video: https://youtube.com/shorts/1c4jDRNo6_M

This repository contains the STM32L496 bootloader and a minimal blink
application for a USB CDC firmware update demonstration.

## How it works

**Update mode.** After reset the bootloader enumerates as a USB CDC virtual COM
port and waits 10 seconds for an update. If no transfer starts and a valid
application is installed, it launches it. Pressing B1 while waiting launches
the installed application immediately.

**Receiving and flashing.** The host sends a 12-byte `FWUP` header (magic,
payload length, CRC32) followed by the raw `.bin`. The length prefix tells the
bootloader where the image ends, so there is no fixed image size. On a valid
header it erases only the application region (480 pages, `0x08010000`
onward, never the bootloader) and replies `R`. Incoming USB bytes go into a
ring buffer in `CDC_Receive_FS()` and are drained in the main loop, which
collects them into aligned 8-byte double words and programs each one. The last
partial double word is padded with `0xFF`. When the whole payload has arrived,
the bootloader recomputes the CRC32 from flash and replies `K` if it matches
or `E` if not. If the ring fills, the USB endpoint is not re-armed, so the host
is NAKed and slows down.

**Jumping to the application.** B1 (after a verified update, or any time the
bootloader is waiting) checks that the application's initial stack pointer and
reset vector are valid. It then sets `SCB->VTOR` to `0x08010000`, loads `MSP`
from the application's first vector, and branches to its reset handler.

**Python script.** `tools/firmware_sender.py` finds the bootloader's serial
port, builds the header from the file's size and CRC32, and sends it. It waits
for `R`, streams the payload in 1 KB chunks, and then waits for `K` or `E`.

## Flash layout

| Region | Address | Size |
|---|---:|---:|
| Bootloader | `0x08000000` | 64 KB |
| Application | `0x08010000` | 960 KB |

The application linker script starts the image at `0x08010000`. The bootloader
uses `VTOR`, `MSP`, and the application's reset vector to transfer control.

## Firmware update

1. Build and flash `Lab3_Bootloader`.
2. Build and initially flash `Lab3_Application` with `FAST_BLINK` set to `0`.
3. Reset the board. The bootloader opens a 10-second update window.
4. Run:
   ```powershell
   python tools/firmware_sender.py Lab3_Application\build\Debug\Lab3_Application.bin
   ```
5. Wait for `OK: image verified in flash`.
6. Press B1 to launch the new application.

Set `FAST_BLINK` to `1`, rebuild, and repeat steps 3-6 to demonstrate an
over-the-air update.

Use `--port COM5` or `--wait 30` when the host port needs to be selected or
waited for explicitly.

## Update protocol

The host sends a 12-byte `FWUP` frame containing payload length and CRC32,
followed by the raw `.bin` payload. The bootloader responds with:

- `R`: erase completed and payload programming is ready
- `K`: complete image passed read-back CRC32 verification
- `E`: verification failed

Status bytes are queued and retried while USB CDC's transmit endpoint is busy.
The detailed wire contract is in [docs/PROTOCOL.md](docs/PROTOCOL.md).

## Tests

Host-side protocol tests:

```powershell
gcc -std=c11 -Wall -Wextra -I Lab3_Bootloader/Core/Inc Lab3_Bootloader/tests/test_boot_proto.c Lab3_Bootloader/Core/Src/boot_proto.c -o boot_proto_test.exe
.\boot_proto_test.exe
python -m unittest tools/test_firmware_sender.py
```
