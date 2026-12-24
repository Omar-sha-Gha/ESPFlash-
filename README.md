<div align="center">
  <img src="128.png" width="88" alt="">
  <h1>ESPFlash</h1>
  <p><strong>Flash an ESP32 or ESP8266 over USB from a single window.</strong></p>
  <p>Windows x64 &nbsp; · &nbsp; macOS Intel &nbsp; · &nbsp; Apple Silicon</p>
  <p><a href="#quick-start">Quick start</a> &nbsp; · &nbsp; <a href="#how-it-works">How it works</a> &nbsp; · &nbsp; <a href="#troubleshooting">Troubleshooting</a> &nbsp; · &nbsp; <a href="ESPFlash-1.0-source.zip">Source archive</a></p>
</div>

<p align="center">
  <img src="check.png" width="460" alt="ESPFlash on Windows showing the serial port picker, firmware drop area, Advanced controls and Flash button">
</p>

ESPFlash writes a local `.bin` file to an Espressif board and verifies the result with MD5. The native desktop app runs without Python, a terminal, or an internet connection.

## Quick start

1. **Connect your board.** Use a USB data cable. Select the port that appears when you plug it in, then click **Detect** to check the chip and flash capacity.
2. **Choose your firmware.** Drop one `.bin` onto the window or click **Browse**. Check that the image matches your board. Use `0x0` only for an image built for that address.
3. **Flash and verify.** Keep **Verify MD5** enabled and click **Flash**. Leave USB connected until you see **Verified & Done**.

> [!WARNING]
> Writing replaces the flash sectors covered by the image. **Erase flash before writing** clears the entire chip, including settings and user data. Back up anything you need before using it.

## How it works

| Stage | What ESPFlash does |
| :--- | :--- |
| **Detect** | Resets the board into its bootloader and loads a small helper into RAM. Reads the chip family, flash size, revision and MAC address when available. |
| **Prepare** | Reconnects for the write and checks that the file fits at the selected address before erasing anything. |
| **Write** | Sends the image in blocks over the serial port and updates the progress bar as each block completes. |
| **Verify** | Compares the MD5 of the bytes sent with the bytes stored on the chip, then resets the board. This checks the transfer. It cannot tell whether the firmware is trusted or compatible. |

Open **Advanced** to change the baud rate or enter a flash offset in hex or decimal. Addresses must be aligned to 4 KiB. For a standalone application or partition, follow the firmware publisher’s address instructions.

## Supported boards and platforms

**Boards** &nbsp; ESP32 · ESP32-S2 · ESP32-S3 · ESP32-C2 · ESP32-C3 · ESP32-C5 · ESP32-C6 · ESP32-H2 · ESP8266

| Computer | Application | Minimum OS |
| :--- | :--- | :--- |
| Windows x64 | `ESPFlash.exe` | Windows 10 version 1703 |
| Mac with an Apple M-series chip | `ESPFlash.app` · arm64 | macOS 12 Monterey |
| Mac with an Intel processor | `ESPFlash.app` · x86_64 | macOS 12 Monterey |

> [!NOTE]
> **Version 1.0 preview** · Windows interface checks and simulated flashing tests passed. Physical board testing and Mac launch testing are pending. The Mac builds are ad hoc signed and Gatekeeper may block them.

## Troubleshooting

Click **Show log** to see the loader messages.

| Symptom | What to try |
| :--- | :--- |
| No port appears | Check the USB data cable and the driver for the board’s USB bridge. |
| The port is busy | Close serial monitors and other apps using the same port. |
| Connection times out | Hold **BOOT**, tap **RESET**, then retry. Release **BOOT** once connected. |
| Verification fails | Check power and USB connections, then retry at **115200 baud**. |

## Build from source

Extract the [source archive](ESPFlash-1.0-source.zip) and open the enclosed `ESPFlash` directory. Its README includes CMake build and test commands for Windows and macOS. The C++20 app uses Win32 on Windows and AppKit on macOS.

## License

Copyright © 2026 Omar Ghazala. ESPFlash is MIT licensed. The source archive includes the license and notices for [esp-serial-flasher](https://github.com/espressif/esp-serial-flasher) and [esp-flasher-stub](https://github.com/espressif/esp-flasher-stub).
