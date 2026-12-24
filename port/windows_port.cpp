#include "windows_port.hpp"
#include <setupapi.h>
#include <devguid.h>
#include <algorithm>
#include <cstdio>
namespace flash {
std::vector<Device> devices() {
    std::vector<Device> result;
    auto set = SetupDiGetClassDevsW(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE)
        return result;
    SP_DEVINFO_DATA data{sizeof(data)};
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &data); ++i) {
        HKEY k = SetupDiOpenDevRegKey(set, &data, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (k == INVALID_HANDLE_VALUE)
            continue;
        wchar_t port[64]{}, friendly[512]{}, ids[2048]{}, instance[512]{};
        DWORD n = sizeof port;
        auto err = RegGetValueW(k, nullptr, L"PortName", RRF_RT_REG_SZ, nullptr, port, &n);
        RegCloseKey(k);
        if (err)
            continue;
        auto name = portName(port);
        if (name.empty())
            continue;
        auto prop = [&](DWORD p, auto &buf) {
            return SetupDiGetDeviceRegistryPropertyW(set, &data, p, nullptr, (BYTE *)buf, sizeof buf,
                                                     nullptr);
        };
        if (!prop(SPDRP_FRIENDLYNAME, friendly) && !prop(SPDRP_DEVICEDESC, friendly))
            friendly[0] = 0;
        SetupDiGetDeviceInstanceIdW(set, &data, instance, 512, nullptr);
        wstring key = prop(SPDRP_HARDWAREID, ids) ? ids : instance;
        CharUpperBuffW(key.data(), DWORD(key.size()));
        auto field = [&](wstring token) {
            auto pos = key.find(token);
            return pos == wstring::npos ? wstring() : key.substr(pos + 4, 4);
        };
        auto vid = field(L"VID_"), pid = field(L"PID_");
        wstring usb = vid.empty() || pid.empty() ? L"" : vid + L":" + pid;
        wstring f = friendly;
        if (f.ends_with(L" (" + name + L")"))
            f.resize(f.size() - name.size() - 3);
        if (usb == L"303A:1001")
            f = L"Espressif USB Serial/JTAG";
        else if (vid == L"303A")
            f = L"Espressif USB CDC";
        else if (vid == L"10C4" && pid == L"EA60")
            f = L"Silicon Labs CP210x";
        else if (usb == L"1A86:7523")
            f = L"CH340";
        else if (vid == L"0403" && !f.starts_with(L"FTDI"))
            f = L"FTDI " + f;
        result.push_back({name, name + L"   ·   " + f, instance, usb});
    }
    SetupDiDestroyDeviceInfoList(set);
    std::sort(result.begin(), result.end(),
              [](auto &a, auto &b) { return _wtoi(a.name.c_str() + 3) < _wtoi(b.name.c_str() + 3); });
    return result;
}
using P = esp_loader_port_t *;
static Serial &self(P p) { return *static_cast<Serial *>(p); }
static esp_loader_error_t baud(P p, uint32_t rate) {
    DCB d{};
    d.DCBlength = sizeof d;
    if (!GetCommState(self(p).h, &d))
        return ESP_LOADER_ERROR_FAIL;
    d.BaudRate = rate;
    d.ByteSize = 8;
    d.Parity = NOPARITY;
    d.StopBits = ONESTOPBIT;
    d.fBinary = TRUE;
    d.fParity = d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fInX = d.fOutX =
        d.fAbortOnError = d.fNull = d.fErrorChar = FALSE;
    d.fDtrControl = DTR_CONTROL_DISABLE;
    d.fRtsControl = RTS_CONTROL_DISABLE;
    return SetCommState(self(p).h, &d) ? ESP_LOADER_SUCCESS : ESP_LOADER_ERROR_FAIL;
}
static void lines(P p, std::initializer_list<DWORD> actions, DWORD delay) {
    for (auto a : actions)
        if (!EscapeCommFunction(self(p).h, a))
            self(p).report(Kind::log, L"Modem line unavailable. Use BOOT and RESET.", 0);
    Sleep(delay);
}
static void boot(P p) {
    if (self(p).native) {
        lines(p, {CLRDTR, CLRRTS}, 100);
        lines(p, {SETDTR, CLRRTS}, 100);
        lines(p, {SETRTS, CLRDTR}, 100);
    } else
        lines(p, {CLRDTR, SETRTS}, 100);
    lines(p, {SETDTR, CLRRTS}, 60);
    lines(p, {CLRDTR}, 50);
    PurgeComm(self(p).h, PURGE_RXCLEAR);
}
static void reset(P p) {
    lines(p, {CLRDTR, SETRTS}, 100);
    lines(p, {CLRRTS}, 50);
}
static esp_loader_error_t transfer(P p, void *buf, uint16_t size, uint32_t ms, bool writing) {
    if (!ms)
        return ESP_LOADER_ERROR_TIMEOUT;
    COMMTIMEOUTS t{0, 0, ms, 0, ms};
    HANDLE h = self(p).h;
    DWORD done = 0;
    if (!SetCommTimeouts(h, &t) ||
        !(writing ? WriteFile(h, buf, size, &done, nullptr) : ReadFile(h, buf, size, &done, nullptr))) {
        auto code = GetLastError();
        self(p).report(Kind::log, L"Serial I/O error " + to_wstring(code), 0);
        return ESP_LOADER_ERROR_FAIL;
    }
    return done == size ? ESP_LOADER_SUCCESS : ESP_LOADER_ERROR_TIMEOUT;
}
static const esp_loader_port_ops_t ops = {
    .enter_bootloader = boot,
    .reset_target = reset,
    .start_timer = [](P p, uint32_t ms) { self(p).deadline = GetTickCount64() + ms; },
    .remaining_time = [](P p) -> uint32_t {
        auto now = GetTickCount64();
        return now >= self(p).deadline ? 0 : uint32_t(self(p).deadline - now);
    },
    .delay_ms = [](P, uint32_t ms) { Sleep(ms); },
    .log =
        [](P p, esp_loader_log_level_t, const char *fmt, va_list args) {
            char line[1024]{};
            vsnprintf(line, sizeof line, fmt, args);
            wchar_t out[1024]{};
            MultiByteToWideChar(CP_UTF8, 0, line, -1, out, 1024);
            self(p).report(Kind::log, out, 0);
        },
    .change_transmission_rate = baud,
    .write = [](P p, const uint8_t *b, uint16_t n,
                uint32_t ms) { return transfer(p, const_cast<uint8_t *>(b), n, ms, true); },
    .read = [](P p, uint8_t *b, uint16_t n, uint32_t ms) { return transfer(p, b, n, ms, false); }};
Serial::Serial(const Device &d, const Report &r)
    : esp_loader_port_t{&flash::ops}, report(r), native(d.usb == L"303A:1001") {
    h = CreateFileW((L"\\\\.\\" + d.name).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                    OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        auto e = GetLastError();
        throw d.name + L" open failed (" + to_wstring(e) +
            L"). Close serial monitors and check the USB driver.";
    }
    SetupComm(h, 65536, 65536);
    if (baud(this, 115200) != ESP_LOADER_SUCCESS) {
        CloseHandle(h);
        throw wstring(L"Cannot configure 115200 baud. Check the USB serial driver.");
    }
    PurgeComm(h, PURGE_TXCLEAR | PURGE_RXCLEAR);
}
Serial::~Serial() { CloseHandle(h); }
} // namespace flash
