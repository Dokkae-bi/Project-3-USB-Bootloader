# STM32L496 USB Bootloader

Demo video: https://youtube.com/shorts/1c4jDRNo6_M

This repository contains the STM32L496 bootloader and a minimal blink
application for a USB CDC firmware update demonstration.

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
