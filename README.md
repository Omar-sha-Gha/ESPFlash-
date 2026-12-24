<div align="center">
  <img src="docs/icon.png" width="88" alt="">
  <h1>ESPFlash</h1>
  <p><strong>Flash an ESP32 or ESP8266 over USB from a single window.</strong></p>
  <p>Windows x64 &nbsp; · &nbsp; macOS Intel &nbsp; · &nbsp; Apple Silicon</p>
  <p><a href="#quick-start">Quick start</a> &nbsp; · &nbsp; <a href="#build">Build</a> &nbsp; · &nbsp; <a href="#troubleshooting">Troubleshooting</a> &nbsp; · &nbsp; <a href="LICENSE">MIT license</a></p>
</div>

<p align="center">
  <img src="docs/windows.png" width="482" alt="ESPFlash on Windows with a serial port picker, firmware drop area and Flash button">
</p>

ESPFlash detects your board, writes a local <code>.bin</code> image and checks the result with MD5. The app uses native Windows and macOS controls. No Python environment or command-line tools are required to flash a board.

| Platform | Application | Minimum system |
| --- | --- | --- |
| Windows x64 | **ESPFlash.exe** · portable | Windows 10 version 1703 |
| Mac with an M-series chip | **ESPFlash.app** · arm64 | macOS 12 |
| Mac with an Intel processor | **ESPFlash.app** · x86_64 | macOS 12 |

> [!NOTE]
> **1.0 preview** · Windows UI and simulated workflow tests passed. Physical board flashing and Mac launch testing are still pending. The Mac builds are ad hoc signed and Gatekeeper may block them.

## Boards and controls

- **Detect** reads the chip family, flash capacity, revision and MAC address when available.
- **Advanced** keeps offsets, baud rate, full erase and verification settings out of the way until you need them.
- **Show log** reveals the serial loader messages for troubleshooting.

The bundled Espressif loader supports ESP32, ESP32-S2, S3, C2, C3, C5, C6, H2 and ESP8266. Each operation runs on a worker thread, so the window stays responsive.

## Quick start

1. Connect the board with a USB data cable and select its serial port. **Detect** resets the board, loads the Espressif stub into RAM, reads available chip, revision, flash capacity and MAC details, then resets it. The details describe the last connection. The port is released between operations.
2. Browse for one `.bin` or drop it on the window. The default **0x0** is for an image merged for that address. Check the firmware publisher's board model and address. The app does not validate image compatibility or authenticity.
3. Open **Advanced** to change address or speed. Enter decimal bytes or hexadecimal with a `0x` prefix. Addresses must be 4 KiB sector aligned. Presets include `0x1000`, `0x8000` and `0x10000`. Collapsing Advanced keeps the selections. Baud starts at 115200. ESP8266 stays at 115200.
4. **Flash** connects automatically. Writing replaces the sectors covered by the image. **Erase flash before writing** clears the entire chip, including settings, partitions and user data. Back up anything important first. Full erase requires confirmation. The file is read before erase, padded with up to three 0xFF bytes for four-byte alignment and checked against detected capacity.
5. Leave USB connected until the final status appears. MD5 verification defaults to on and checks the written bytes. **Verified & Done** means the comparison passed. **Done · verification off** means verification was skipped. Press RESET if the board does not restart.

## Troubleshooting

- **No port** — check Device Manager, the cable and the manufacturer's driver for your USB bridge (CP210x, CH340, FTDI or Espressif USB CDC/Serial-JTAG). Windows may also list Bluetooth COM ports. Choose the port that appears when you plug in the board.
- **Cannot open** — close serial monitors and other programs using that port. Check the driver and reconnect.
- **Cannot connect** — hold BOOT, tap RESET or EN, then retry while holding BOOT. Release it once connected. Native USB can re-enumerate with another COM number. Re-select it if needed.
- **Write or verification error** — expand **Show log** for loader messages. Retry at 115200 with a short cable and stable power. After an interrupted write, reflash a known-good image before booting.
- **Scope** — the serial stub path covers ESP32, S2, S3, C2, C3, C5, C6, H2 and ESP8266 through the bundled library. Other targets use the library's detection and stub selection. Metadata availability varies. Boards that prohibit RAM stubs, secure download workflows and encrypted image provisioning are outside v1.0.

## Build

### macOS editions

Choose **Apple Silicon (arm64)** for a Mac with an Apple M-series chip, or **Intel (x86_64)** for a Mac with an Intel processor. Both target macOS 12 Monterey or newer. Unzip the matching archive and drag **ESPFlash.app** into Applications. Both editions have the same bundle name, so install just the matching one.

The native AppKit interface follows the system appearance. Select the serial port that appears when connecting the board, typically `cu.usbserial…`, `cu.usbmodem…` or `cu.SLAB_USBtoUART`. The app uses the macOS callout device under `/dev`. Close other serial monitors. If no port appears, check the data cable and whether the adapter requires a vendor driver for your Mac. The Windows Device Manager instructions above apply only to Windows.

The Mac bundles are ad hoc signed. They have no Developer ID certificate or Apple notarization. Gatekeeper may block downloaded copies. For a locally built app, use the steps below. Both binaries were cross-compiled on Windows. The architecture, deployment target, system imports, code page and resource hashes, and ZIP permissions were checked. Launch, appearance, Gatekeeper acceptance and serial operation on real Macs remain untested.

### Build on a Mac

Install Xcode with the macOS SDK and CMake 3.22 or newer. Run these commands in the source directory using a current Apple Clang toolchain. The default build targets the current Mac architecture.

```sh
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release
cmake --build build-mac --parallel
ctest --test-dir build-mac --output-on-failure
codesign --verify --strict --verbose=2 build-mac/ESPFlash.app
open build-mac/ESPFlash.app
```

To target a specific processor, add `-DCMAKE_OSX_ARCHITECTURES=arm64` or `-DCMAKE_OSX_ARCHITECTURES=x86_64` when configuring a fresh build directory. Run tests on the matching host. The default Makefiles build signs locally using the system codesign tool. The simulated workflow test currently uses Windows file APIs. The parser and metadata tests are portable.

The Mac UI is in `mac/main.mm`. The IOKit and termios serial adapter in `port/mac_port.mm` implements the Espressif callbacks. Both platforms share the C++ flash workflow and the original Espressif sources.


### Windows with MSVC

Use Visual Studio 2022 with current Desktop development with C++ tools, a Windows 10/11 SDK and CMake 3.22 or newer. Run in the source directory.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The executable is `build/Release/ESPFlash.exe`. Release uses the static MSVC CRT (/MT). For cl.exe the build translates GCC packed declarations into pragmas and byte types in a build-directory copy. Original vendor files stay intact. Visual Studio with LLVM can also use a separate build directory with `-T ClangCL`.

### Windows with LLVM-MinGW

Put LLVM-MinGW x86_64 UCRT, CMake and Ninja on PATH. The supplied binary was built with LLVM-MinGW 20250417 and Clang 20.1.3.

```powershell
cmake -S . -B out -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_RC_COMPILER=windres
cmake --build out
ctest --test-dir out --output-on-failure
```

The result is `out/ESPFlash.exe`. C++ and threading support are linked statically. The remaining imports are Windows components. All library sources and stubs needed for the build are included. Set `-DBUILD_TESTING=OFF` to omit test executables.

## Code and validation

- `port/windows_port.cpp` implements SetupAPI enumeration, VID/PID handling, serial configuration, DTR/RTS reset, timed I/O and the esp_loader_io.h callback table.
- `src/backend.cpp` runs detection and programming. `src/core.hpp` holds parsing, metadata, job and event types. `src/main.cpp` owns the window. `src/future.hpp` declares interfaces only for v1.2 Wi-Fi OTA and v2.0 GitHub release fetching.
- `tests/core.cpp` covers port names, offsets and metadata. `tests/workflow.cpp` uses a simulated loader to exercise file loading, capacity checks, device identity, baud, erase order, padding and verification failures.
- Both suites passed on LLVM-MinGW. Startup, COM enumeration, panels, About and shutdown were checked on Windows. MSVC compilation and physical board operations remain unverified. Before distribution, test auto-reset, manual BOOT, Detect, writing and MD5 on representative UART and native USB boards with disposable test firmware. Test full erase only on a board whose contents can be discarded.

## Licensing

Original ESPFlash code is [MIT licensed](LICENSE). Copyright (c) 2026 Omar Ghazala.

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for Espressif's Apache-2.0 esp-serial-flasher 2.2.0, the Apache-2.0 OR MIT esp-flasher-stub 2.1.0 binaries and toolchain notices. **About** embeds the notices and license texts.

## Protocol Reference

[espressif/esptool](https://github.com/espressif/esptool) is a behavioral and protocol reference only. No esptool GPL source or executables were added. Protocol operations use the supplied Espressif C library.


