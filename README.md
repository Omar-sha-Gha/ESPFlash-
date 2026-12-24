<div align="center">
<img src="docs/icon.png" width="84" alt="">
<h1>ESPFlash 2.0.2</h1>
<p><strong>Check a firmware image, then flash it over USB or send it to an ESP32 over Wi-Fi.</strong></p>
<p>Windows x64 · macOS Intel · Apple Silicon</p>
</div>

<p align="center"><img src="docs/windows.png" width="440" alt="ESPFlash profile selection, GitHub release picker and firmware check"></p>

**Hardware preview.** Tested on Windows with simulated bootloaders and a local WebUpdate test server. No physical flash tests or Mac runtime tests have been performed. Use a spare board first. The Windows executable uses system DLLs only. The Mac apps target macOS 12+ and are ad hoc signed. Gatekeeper may block them. The source builds on the native platform using the instructions below.

## 2.0.2 release candidate

- Paste a public repository link, including a copied .git URL. If the latest stable release is missing or has no firmware, Fetch searches recent pre-releases and then the default branch. Explicit tag links stay on that release.
- Drop a ZIP or browse for it. **Check firmware** can inspect a ZIP before connecting a board. Open **Show log** to see the contents. Connect the board and check again for compatibility.
- The app selects a single USB serial device even if other Bluetooth ports are present. In the default ESP profile it automatically queries recognized Espressif USB and Uno R3 devices once per port selection, which can reset the board. **Detect** can retry. If multiple USB ports are present, select the intended port. Generic CP210x, CH340 and FTDI adapters do not identify the attached chip. Select the family and click **Detect**.

### ZIP support

ZIPs must contain compiled firmware. The app reads stored and deflated entries in memory and checks their CRC. It does not run build scripts or install dependencies. Source-only projects require a separate build for the intended board. Limits are 64 MiB for the archive, 64 MiB total extracted firmware, 128 firmware files and 10,000 entries. Password-protected firmware and nested ZIPs are unsupported.

For ESP serial, prefer a complete merged image at offset zero. The checker looks for a single matching image. For split ESP32-family builds it can combine one bootloader.bin, partitions.bin or partition-table.bin, and application .bin in the same folder, with optional boot_app0.bin. Standard layouts only, with the table at 0x8000 and the first application at 0x10000. A merged write also erases gaps between components, including settings stored there. Back up first. A standalone app needs a known partition offset or a compatible Wi-Fi receiver. AVR and STM32 ZIPs should contain one matching .hex or .bin respectively. If several candidates match, extract the intended file manually.

## Changes in 2.0.1

- **Check firmware** remembers the SHA-256, profile, offset and serial device or Wi-Fi address for this session. ESP serial checks also compare reported chip information including the MAC when available. A change stops Flash until you run Check again. An adapter or network address cannot prove which physical board is attached.
- Merged ESP32-family images must include a standard [partition table](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/partition-tables.html) at 0x8000. The checker validates bounds, alignment, overlap, the table MD5 when present and every populated app image. Custom table locations are unsupported. Flash blocks full erase with a standalone ESP32 application.

## First update

1. Select a profile. For serial boards, select the port that appears when you plug the board in. **Detect** resets an ESP or AVR and queries its bootloader. STM32 must already be in ROM UART mode.
2. Drop a local image, browse, or paste a public GitHub link and click **Fetch**. Use a project you trust. The source ZIP of a project is not firmware.
3. Click **Check firmware**. This runs the same validation as Flash without erasing or writing. It may reset the board and load a temporary ESP helper into RAM. Wi-Fi checks use the chip you selected and do not contact the board.
4. Review **Show log** for the file SHA-256, device information and write range where available. Resolve mismatches before writing. Confirm the exact hardware, flash layout and any board-specific wiring or memory requirements with the firmware publisher.
5. Click **Flash** or **Send update**. Keep power connected through the final result. A successful transfer does not guarantee a successful boot.

> [!WARNING]
> Back up important data first. Serial writes erase the affected pages or sectors, including unused bytes in the last sector. ESP full erase removes all settings, partitions and user data. Never interrupt an erase or write.

## GitHub release picker

Paste `owner/repository`, a public HTTPS repository URL, `/releases/latest`, a tagged release or an exact release download URL. For example, enter `wled/WLED` to browse release assets. Fetch lists .bin, .hex and .zip assets up to 64 MiB. Choose a file explicitly if there is more than one. Check or Flash downloads that asset into memory. The app validates the size and compares GitHub’s SHA-256 digest when provided. No downloaded file is executed on your computer.

Use public GitHub repositories with simple ASCII path components and tags. Pre-release search covers ten recent releases. Default-branch results use the recursive Git tree listing and show up to 250 matches. Large trees may be truncated. Repository files may include unrelated examples or individual flash components. Check the full path and publisher before flashing. No private tokens or web-page scraping. GitHub may limit unauthenticated requests. A matching digest is an integrity check, not a publisher signature.

## Board profiles

| Profile | Firmware and connection | What is checked |
| --- | --- | --- |
| ESP serial | ESP32, S2, S3, C2, C3, C5, C6, H2 and additional targets in the supplied Espressif library · .bin | Image header, chip ID, available revision, segment bounds, XOR checksum, appended SHA-256 when present, boot or app offset and detected capacity |
| ESP8266 serial | Classic 0xE9 ESP8266 .bin · 115200 baud | Legacy checksum and bounds only. This format lacks the extended chip ID. Other legacy image layouts may be rejected. |
| Arduino Uno R3 | ATmega328P · STK500v1 at 115200 · 32,256 bytes | Bootloader-reported signature, HEX records, reset vector, page limit, readback |
| Arduino Nano / Pro Mini | 328P old bootloader at 57600 or Nano Optiboot at 115200 · 30,720 bytes | Same AVR checks. Select the actual bootloader speed. |
| Arduino Nano / Pro Mini 168 | ATmega168 at 19200 · 14,336 bytes | Same AVR checks |
| STM32 UART | F030 C8, F103 C8/CB, F401 B/C or D/E, F411 C/E, F405/407 | ROM product ID, command support, initial stack and reset vectors, profile cap, sector erase and readback |

### ESP serial

Use a merged image at 0x0 or a bootloader at the address prescribed by the chip’s ROM. A standalone ESP-IDF application normally needs a 64 KiB-aligned app partition such as 0x10000. Set its actual address under **Advanced**. An app-only image requires an existing bootloader and partition table. Leave full erase off. This tool does not provision encrypted or secure-boot devices, validate signatures or write eFuses. Standalone data partitions and unrecognized binaries are intentionally rejected.

### Arduino

Export the compiled sketch as Intel HEX without the bootloader. Use a USB serial adapter with automatic reset or tap Reset during connection. The bootloader signature cannot identify the exact board, clock or sketch pin mapping. These profiles exclude Uno R4, Mega, Leonardo, Nano Every and UPDI boards. A board programmed with Arduino IDE may instead be an ESP32. In that case choose ESP and export its .bin.

### STM32

Use the board documentation for the supported ROM UART pins, voltage and boot straps. Select system-memory boot, reset, then connect at 115200, 8E1. Reset into the bootloader again before a new operation if sync fails. Use a raw .bin linked at 0x08000000. The app overwrites from the flash base and erases only the covered sectors. It does not support ST-Link, USB DFU, protected devices or preserving a custom bootloader at that address. After a write, restore normal boot and reset.

Conservative profile limits in KiB are F030 C8 64, F103 C8/CB 64, F401 B/C 128, F401 D/E 384, F411 C/E 256 and F405/407 512. Some parts share a product ID. Verify the actual part number and flash size yourself.

## Wi-Fi updates

The device must already run an [ESP32 WebUpdate-compatible receiver](https://github.com/espressif/arduino-esp32/tree/master/libraries/WebServer/examples/WebUpdate) with an OTA partition layout. USB is required for initial provisioning on a blank board. Select the matching Wi-Fi profile, enter a private IPv4 address or a .local hostname, optionally with a port, and choose a standalone ESP-IDF application .bin. Example URL `http://board.local/update`. An omitted scheme defaults to HTTP and an omitted path becomes /update.

The app posts multipart form data in field `update`. HTTPS uses normal system certificate checks. Use plain HTTP only on an isolated trusted network. The app sends no passwords and follows no OTA redirects. Only explicit supported success replies are accepted. Confirm the new version on the board after it reboots. A failed or missing acknowledgment may mean the board rebooted before replying. Check it before retrying. This protocol cannot query the remote chip, revision or available space. It differs from ArduinoOTA, ESPHome’s native OTA and bespoke APIs.

## Troubleshooting

- **Missing port** — check the USB data cable and the CP210x, CH340, FTDI or native USB driver. Close other serial monitors.
- **ESP sync failed** — hold BOOT, tap RESET, retry and release BOOT once connected. Native USB may change ports.
- **Verification failed** — check power, baud and the cable. Recover over serial using known-good firmware.
- **Wi-Fi failure** — check the local network permission, receiver path and device logs. Do not send an app image to a different chip.

## Build and test

Windows requires CMake 3.22+, a recent Windows SDK and Visual Studio 2022 with C++ desktop tools. Release uses /MT. The build translates the vendor’s GCC packed declarations in a build-only copy for cl.exe.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The supplied Windows release was built with LLVM-MinGW 20250417, CMake and Ninja. MSVC was not run.

```powershell
cmake -S . -B out -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_RC_COMPILER=windres
cmake --build out
ctest --test-dir out --output-on-failure
```

Mac builds need current Xcode command line tools and CMake. For a native build use the following commands. Add `-DCMAKE_OSX_ARCHITECTURES=arm64` or `-DCMAKE_OSX_ARCHITECTURES=x86_64` for a specific target.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
codesign --verify --strict --verbose=2 build/ESPFlash.app
```

## Protocol reference and license

Original ESPFlash code © 2026 Omar Ghazala, [MIT](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md) for esp-serial-flasher, its bundled stubs, picojson, miniz and Windows toolchain notices.

- [ESP image format](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/firmware-image-format.html) and [ESP-IDF image declarations](https://github.com/espressif/esp-idf/blob/master/components/bootloader_support/include/esp_app_format.h). esptool is a behavioral reference only.
- [STM32 USART bootloader protocol AN3155](https://www.st.com/resource/en/application_note/an3155-usart-protocol-used-in-the-stm32-bootloader-stmicroelectronics.pdf)
- [Arduino AVR board definitions](https://github.com/arduino/ArduinoCore-avr/blob/master/boards.txt)
- [GitHub Releases API](https://docs.github.com/en/rest/releases/releases)
