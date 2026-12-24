#include "core.hpp"
#include <cstdio>
using namespace flash;
#define CHECK(x)                                                                                        \
    if (!(x)) {                                                                                         \
        std::fprintf(stderr, "Failed line %d: %s\n", __LINE__, #x);                                     \
        return 1;                                                                                       \
    }
int main() {
    CHECK(portName(L"USB Serial (COM17)") == L"COM17")
    CHECK(portName(L"\\\\.\\com102") == L"COM102")
    CHECK(portName(L"COM1") == L"COM1")
    for (auto s : {L"", L"COM0", L"COM-1", L"COM1junk", L"LPT1", L"COM01", L"(COM3"}) {
        CHECK(portName(s).empty())
    }
    CHECK(offset(L"0x0") == 0)
    CHECK(offset(L"0X1000") == 4096)
    CHECK(offset(L"32768") == 0x8000)
    CHECK(offset(L"0x10000") == 65536)
    CHECK(offset(L"0xfffff000") == 0xfffff000)
    for (auto s : {L"0x", L"", L"-1", L"1", L"0x1004", L"0x100000000", L"4294967296", L"0x8000z"}) {
        CHECK(!offset(s))
    }
    uint8_t mac[] = {0, 1, 10, 255, 128, 66};
    CHECK(metadata(ESP32C3_CHIP, 4194304, 301, mac, true) ==
          L"ESP32-C3  rev 3.1   ·   4 MiB   ·   RAM stub\r\nMAC   00:01:0A:FF:80:42")
    CHECK(metadata(ESP8266_CHIP, 524288, -1, nullptr, false) == L"ESP8266   ·   512 KiB   ·   ROM")
    CHECK(metadata(ESP_UNKNOWN_CHIP, 0, -1, nullptr, false).starts_with(L"Unknown chip"))
}
