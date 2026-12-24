#if defined(__APPLE__)
#include "mac_port.hpp"
#else
#include "windows_port.hpp"
#endif
#include <algorithm>
#include <memory>
namespace flash {
static void check(esp_loader_error_t err, wstring stage) {
    if (err == ESP_LOADER_SUCCESS)
        return;
    if (err == ESP_LOADER_ERROR_INVALID_MD5)
        throw wstring(L"MD5 mismatch. Check the cable and retry at 115200.");
    if (err == ESP_LOADER_ERROR_FLASH_AREA_PROTECTED)
        throw wstring(L"Protected flash area. Operation refused.");
    if (err == ESP_LOADER_ERROR_TIMEOUT)
        stage += L" timed out. Check USB and retry at 115200.";
    else
        stage += L" failed (loader " + to_wstring(err) + L"). See log.";
    throw stage;
}
#ifndef __APPLE__
static std::vector<uint8_t> loadImage(const wstring &path) {
    if (path.size() < 5 || _wcsicmp(path.c_str() + path.size() - 4, L".bin"))
        throw wstring(L"Choose a .bin firmware file.");
    std::unique_ptr<void, decltype(&CloseHandle)> file(
        CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                    FILE_FLAG_SEQUENTIAL_SCAN, nullptr),
        CloseHandle);
    if (file.get() == INVALID_HANDLE_VALUE) {
        file.release();
        throw wstring(L"Cannot open the image. Browse for a readable .bin file.");
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file.get(), &size) || size.QuadPart <= 0 || size.QuadPart > 256LL * 1024 * 1024)
        throw wstring(L"Empty or oversized image (maximum 256 MiB).");
    DWORD n = DWORD(size.QuadPart), read = 0;
    std::vector<uint8_t> image((n + 3u) & ~3u, 0xff);
    if (!ReadFile(file.get(), image.data(), n, &read, nullptr) || read != n)
        throw wstring(L"Could not read the entire image.");
    return image;
}
#endif
void run(const Job &j, const Report &report) {
    try {
        std::vector<uint8_t> image;
        if (!j.file.empty()) {
            report(Kind::log, j.file, 0);
            image = loadImage(j.file);
        }
        auto ports = devices();
        if (std::find(ports.begin(), ports.end(), j.device) == ports.end())
            throw wstring(L"Selected device changed. Select the board again.");
        report(Kind::log, j.device.label + L"  " + j.device.usb, 0);
        report(Kind::status, L"Connecting…", 0);
        Serial port(j.device, report);
        esp_loader_t loader{};
        check(esp_loader_init_serial(&loader, &port), L"Serial setup");
        struct Cleanup {
            esp_loader_t *l;
            ~Cleanup() { esp_loader_deinit(l); }
        } cleanup{&loader};
        esp_loader_connect_args_t args{150, 12};
        auto result = esp_loader_connect_with_stub(&loader, &args);
        if (result != ESP_LOADER_SUCCESS) {
            report(Kind::log, L"Stub connection failed, loader error " + to_wstring(result), 0);
            throw wstring(L"Hold BOOT, tap RESET and retry. Release BOOT once connected.");
        }
        auto chip = esp_loader_get_target(&loader);
        uint32_t capacity = 0;
        uint16_t rev = 0;
        uint8_t mac[6]{};
        if (esp_loader_flash_detect_size(&loader, &capacity) != ESP_LOADER_SUCCESS)
            capacity = 0;
        bool haveRev = esp_loader_get_chip_revision(&loader, &rev) == ESP_LOADER_SUCCESS;
        bool haveMac = esp_loader_read_mac(&loader, mac) == ESP_LOADER_SUCCESS;
        report(Kind::info, metadata(chip, capacity, haveRev ? rev : -1, haveMac ? mac : nullptr, true),
               0);
        if (image.empty()) {
            esp_loader_reset_target(&loader);
            report(Kind::done, L"Board detected", 0);
            return;
        }
        if (!capacity || j.address >= capacity || image.size() > capacity - j.address)
            throw wstring(L"Unknown flash size or image exceeds capacity. Check offset.");
        if (j.baud != 115200 && chip != ESP8266_CHIP) {
            report(Kind::log, L"Switching to " + to_wstring(j.baud) + L" baud", 0);
            check(esp_loader_change_transmission_rate(&loader, j.baud), L"Baud change");
        } else
            report(Kind::log, L"Using 115200 baud", 0);
        if (j.erase) {
            report(Kind::status, L"Erasing entire flash…", 0);
            check(esp_loader_flash_erase(&loader), L"Erase");
        }
        esp_loader_flash_cfg_t cfg{};
        cfg.offset = j.address;
        cfg.image_size = uint32_t(image.size());
        cfg.block_size = 1024;
        cfg.skip_verify = !j.verify;
        report(Kind::status, L"Preparing flash sectors…", 0);
        check(esp_loader_flash_start(&loader, &cfg), L"Flash setup");
        int previous = -1;
        for (uint32_t pos = 0; pos < cfg.image_size;) {
            auto count = std::min(cfg.block_size, cfg.image_size - pos);
            check(esp_loader_flash_write(&loader, &cfg, image.data() + pos, count), L"Write");
            pos += count;
            int percent = int(100ULL * pos / cfg.image_size);
            if (percent != previous) {
                report(Kind::status, L"Flashing " + to_wstring(percent) + L"%…", percent);
                previous = percent;
            }
        }
        report(Kind::status, j.verify ? L"Verifying MD5…" : L"Finishing…", 100);
        check(esp_loader_flash_finish(&loader, &cfg), L"Flash finish");
        esp_loader_reset_target(&loader);
        report(Kind::done, j.verify ? L"Verified & Done" : L"Done · verification off", 100);
    } catch (const wstring &error) {
        report(Kind::error, error, 0);
    } catch (...) {
        report(Kind::error, L"Operation failed. Check memory and the device.", 0);
    }
}
} // namespace flash
