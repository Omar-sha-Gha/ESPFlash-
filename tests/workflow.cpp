// Test the real file handling and job sequencing without opening any Windows port.
#include "windows_port.hpp"
#include <cstdio>
using namespace flash;
namespace {
Device board{L"COM12", L"Test", L"instance", L""};
std::string steps;
bool failVerify = false;
bool skip = false;
std::vector<uint8_t> written;
} // namespace
namespace flash {
std::vector<Device> devices() { return {board}; }
Serial::Serial(const Device &, const Report &r) : report(r), native(false) {}
Serial::~Serial() = default;
} // namespace flash
extern "C" {
esp_loader_error_t esp_loader_init_serial(esp_loader_t *, esp_loader_port_t *) {
    steps += "I";
    return ESP_LOADER_SUCCESS;
}
void esp_loader_deinit(esp_loader_t *) { steps += "D"; }
esp_loader_error_t esp_loader_connect_with_stub(esp_loader_t *, esp_loader_connect_args_t *) {
    steps += "C";
    return ESP_LOADER_SUCCESS;
}
target_chip_t esp_loader_get_target(esp_loader_t *) { return ESP32S3_CHIP; }
esp_loader_error_t esp_loader_flash_detect_size(esp_loader_t *, uint32_t *size) {
    *size = 8192;
    return ESP_LOADER_SUCCESS;
}
esp_loader_error_t esp_loader_get_chip_revision(esp_loader_t *, uint16_t *) {
    return ESP_LOADER_ERROR_FAIL;
}
esp_loader_error_t esp_loader_read_mac(esp_loader_t *, uint8_t *) { return ESP_LOADER_ERROR_FAIL; }
esp_loader_error_t esp_loader_change_transmission_rate(esp_loader_t *, uint32_t) {
    steps += "B";
    return ESP_LOADER_SUCCESS;
}
esp_loader_error_t esp_loader_flash_erase(esp_loader_t *) {
    steps += "E";
    return ESP_LOADER_SUCCESS;
}
esp_loader_error_t esp_loader_flash_start(esp_loader_t *, esp_loader_flash_cfg_t *cfg) {
    steps += "S";
    skip = cfg->skip_verify;
    return cfg->offset == 4096 && cfg->image_size == 1028 ? ESP_LOADER_SUCCESS : ESP_LOADER_ERROR_FAIL;
}
esp_loader_error_t esp_loader_flash_write(esp_loader_t *, esp_loader_flash_cfg_t *, const void *block,
                                          uint32_t n) {
    steps += "W";
    auto p = static_cast<const uint8_t *>(block);
    written.insert(written.end(), p, p + n);
    return ESP_LOADER_SUCCESS;
}
esp_loader_error_t esp_loader_flash_finish(esp_loader_t *, esp_loader_flash_cfg_t *) {
    steps += "F";
    return failVerify ? ESP_LOADER_ERROR_INVALID_MD5 : ESP_LOADER_SUCCESS;
}
void esp_loader_reset_target(esp_loader_t *) { steps += "R"; }
}
#define CHECK(x)                                                                                        \
    if (!(x)) {                                                                                         \
        std::fprintf(stderr, "Failed line %d: %s\n", __LINE__, #x);                                     \
        return 1;                                                                                       \
    }
int main() {
    wchar_t name[80];
    swprintf(name, 80, L"test-%lu.bin", GetCurrentProcessId());
    auto h = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    CHECK(h != INVALID_HANDLE_VALUE)
    struct Remove {
        const wchar_t *path;
        ~Remove() { DeleteFileW(path); }
    } remove{name};
    uint8_t data[1025]{};
    DWORD n;
    BOOL ok = WriteFile(h, data, sizeof(data), &n, nullptr);
    CloseHandle(h);
    CHECK(ok && n == sizeof(data))
    Job j{board, name, 8192, 460800, true, true};
    Kind last = Kind::log;
    Report report = [&](Kind k, wstring, int) { last = k; };
    run(j, report);
    CHECK(last == Kind::error && steps == "ICD")
    steps.clear();
    j.address = 4096;
    run(j, report);
    CHECK(last == Kind::done && steps == "ICBESWWFRD" && !skip)
    CHECK(written.size() == 1028 && written[1024] == 0 && written.back() == 255)
    steps.clear();
    j.erase = false;
    failVerify = true;
    run(j, report);
    CHECK(last == Kind::error && steps == "ICBSWWFD")
    steps.clear();
    failVerify = false;
    j.verify = false;
    j.baud = 115200;
    run(j, report);
    CHECK(last == Kind::done && steps == "ICSWWFRD" && skip)
    steps.clear();
    j.device.id = L"changed";
    run(j, report);
    CHECK(last == Kind::error && steps.empty())
}
