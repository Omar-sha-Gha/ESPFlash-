#pragma once
#include <esp_loader.h>
#include <string>
#include <optional>
#include <cwchar>
#include <vector>
#include <functional>

namespace flash {
using std::to_wstring;
using std::wstring;
using std::wstring_view;
inline wstring portName(wstring_view text) {
    if (text.ends_with(L")")) {
        auto i = text.rfind(L'(');
        if (i == text.npos)
            return {};
        text = text.substr(i + 1, text.size() - i - 2);
    }
    if (text.starts_with(L"\\\\.\\"))
        text.remove_prefix(4);
    if (text.size() < 4 || text.size() > 8 || (text[0] != L'c' && text[0] != L'C') ||
        (text[1] != L'o' && text[1] != L'O') || (text[2] != L'm' && text[2] != L'M') ||
        text[3] == L'0' || text.find_first_not_of(L"0123456789", 3) != text.npos)
        return {};
    return L"COM" + wstring(text.substr(3));
}
inline std::optional<uint32_t> offset(wstring_view text) {
    auto base = 10u;
    if (text.starts_with(L"0x") || text.starts_with(L"0X")) {
        text.remove_prefix(2);
        base = 16;
    }
    if (text.empty())
        return {};
    uint32_t n = 0;
    for (auto c : text) {
        unsigned d = c >= L'0' && c <= L'9'   ? c - L'0'
                     : c >= L'A' && c <= L'F' ? c - L'A' + 10
                     : c >= L'a' && c <= L'f' ? c - L'a' + 10
                                              : 99;
        if (d >= base || n > (UINT32_MAX - d) / base)
            return {};
        n = n * base + d;
    }
    if (n % 4096)
        return {};
    return n;
}
inline wstring metadata(target_chip_t chip, uint32_t bytes, int rev, const uint8_t *mac, bool stub) {
    static constexpr const wchar_t *names[] = {
        L"ESP8266",  L"ESP32",    L"ESP32-S2", L"ESP32-C3",  L"ESP32-S3",  L"ESP32-C2",  L"ESP32-C5",
        L"ESP32-H2", L"ESP32-C6", L"ESP32-P4", L"ESP32-C61", L"ESP32-S31", L"ESP32-H21", L"ESP32-H4"};
    static_assert(std::size(names) == ESP_MAX_CHIP);
    wstring s = unsigned(chip) < ESP_MAX_CHIP ? names[chip] : L"Unknown chip";
    if (rev >= 0)
        s += L"  rev " + to_wstring(rev / 100) + L"." + to_wstring(rev % 100);
    s += L"   ·   ";
    s += !bytes            ? L"Flash unknown"
         : bytes % 1048576 ? to_wstring(bytes / 1024) + L" KiB"
                           : to_wstring(bytes / 1048576) + L" MiB";
    s += stub ? L"   ·   RAM stub" : L"   ·   ROM";
    if (mac) {
        wchar_t buf[48];
        swprintf(buf, 48, L"\r\nMAC   %02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3],
                 mac[4], mac[5]);
        s += buf;
    }
    return s;
}
struct Device {
    wstring name, label, id, usb;
    bool operator==(const Device &) const = default;
};
std::vector<Device> devices();
struct Job {
    Device device;
    wstring file;
    uint32_t address = 0, baud = 115200;
    bool erase = false, verify = true;
};
enum class Kind { log, info, status, error, done };
using Report = std::function<void(Kind, wstring, int)>;
void run(const Job &, const Report &);
} // namespace flash
