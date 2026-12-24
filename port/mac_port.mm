#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/serial/IOSerialKeys.h>
#import <IOKit/serial/ioss.h>
#include "mac_port.hpp"
#include "strings.hpp"
#include <algorithm>
#include <chrono>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <memory>
namespace flash {
std::vector<uint8_t> loadImage(const wstring &path) {
    NSString *file = ns(path);
    if ([file.pathExtension caseInsensitiveCompare:@"bin"] != NSOrderedSame)
        throw wstring(L"Choose a .bin firmware file.");
    struct File {
        int fd;
        ~File() {
            if (fd >= 0)
                close(fd);
        }
    } handle{open(file.fileSystemRepresentation, O_RDONLY | O_CLOEXEC | O_NONBLOCK)};
    struct stat st{};
    if (handle.fd < 0 || fstat(handle.fd, &st) || !S_ISREG(st.st_mode))
        throw wstring(L"Cannot open the image. Choose a readable .bin file.");
    if (st.st_size <= 0 || st.st_size > 256LL * 1024 * 1024)
        throw wstring(L"Empty or oversized image (maximum 256 MiB).");
    size_t n = st.st_size;
    std::vector<uint8_t> bytes((n + 3) & ~size_t(3), 0xff);
    for (size_t pos = 0; pos < n;) {
        ssize_t count = read(handle.fd, bytes.data() + pos, n - pos);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            throw wstring(L"Could not read the entire image.");
        pos += count;
    }
    return bytes;
}
static id property(io_service_t service, CFStringRef key) {
    return CFBridgingRelease(
        IORegistryEntrySearchCFProperty(service, kIOServicePlane, key, kCFAllocatorDefault,
                                        kIORegistryIterateRecursively | kIORegistryIterateParents));
}
std::vector<Device> devices() {
    std::vector<Device> result;
    io_iterator_t it = 0;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching(kIOSerialBSDServiceValue),
                                     &it) != KERN_SUCCESS)
        return result;
    while (io_service_t service = IOIteratorNext(it)) {
        NSString *path = property(service, CFSTR(kIOCalloutDeviceKey));
        NSNumber *vid = property(service, CFSTR("idVendor")),
                 *pid = property(service, CFSTR("idProduct"));
        NSString *product = property(service, CFSTR("USB Product Name"));
        uint64_t token = 0;
        IORegistryEntryGetRegistryEntryID(service, &token);
        IOObjectRelease(service);
        if (![path hasPrefix:@"/dev/cu."] || [path containsString:@"Bluetooth-Incoming-Port"] ||
            [path hasSuffix:@".debug-console"])
            continue;
        NSString *ids = vid && pid ? [NSString stringWithFormat:@"%04X:%04X", vid.unsignedIntValue,
                                                                pid.unsignedIntValue]
                                   : @"";
        if ([ids isEqualToString:@"303A:1001"])
            product = @"Espressif USB Serial/JTAG";
        else if ([ids isEqualToString:@"10C4:EA60"])
            product = @"Silicon Labs CP210x";
        else if ([ids isEqualToString:@"1A86:7523"])
            product = @"CH340";
        else if (vid.unsignedIntValue == 0x0403)
            product = @"FTDI";
        NSString *label = product.length
                              ? [NSString stringWithFormat:@"%@  ·  %@", product, path.lastPathComponent]
                              : path.lastPathComponent;
        result.push_back({toWide(path), toWide(label), to_wstring(token), toWide(ids)});
    }
    IOObjectRelease(it);
    std::sort(result.begin(), result.end(), [](auto &a, auto &b) { return a.name < b.name; });
    return result;
}
using P = esp_loader_port_t *;
static Serial &self(P p) { return *static_cast<Serial *>(p); }
static int64_t now() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
static void delay(P, uint32_t ms) {
    timespec t{time_t(ms / 1000), long(ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) && errno == EINTR) {
    }
}
static void lines(P p, int bits, int ms) {
    if (ioctl(self(p).fd, TIOCMSET, &bits) < 0)
        self(p).report(Kind::log, L"Modem lines unavailable. Use BOOT and RESET.", 0);
    delay(p, ms);
}
static void boot(P p) {
    if (self(p).native) {
        lines(p, 0, 100);
        lines(p, TIOCM_DTR, 100);
    }
    lines(p, TIOCM_RTS, 100);
    lines(p, TIOCM_DTR, 60);
    lines(p, 0, 50);
    tcflush(self(p).fd, TCIFLUSH);
}
static esp_loader_error_t transfer(P p, void *data, uint16_t length, uint32_t ms, bool writing) {
    auto end = now() + ms;
    auto buf = static_cast<uint8_t *>(data);
    pollfd f{self(p).fd, short(writing ? POLLOUT : POLLIN), 0};
    while (length) {
        auto left = end - now();
        if (left <= 0)
            return ESP_LOADER_ERROR_TIMEOUT;
        int ready = poll(&f, 1, int(std::min<int64_t>(left, INT_MAX)));
        if (!ready)
            return ESP_LOADER_ERROR_TIMEOUT;
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0 || (f.revents & (POLLHUP | POLLERR | POLLNVAL)))
            return ESP_LOADER_ERROR_FAIL;
        ssize_t n = writing ? write(f.fd, buf, length) : read(f.fd, buf, length);
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            continue;
        if (n <= 0)
            return ESP_LOADER_ERROR_FAIL;
        buf += n;
        length -= n;
    }
    return ESP_LOADER_SUCCESS;
}
static const esp_loader_port_ops_t callbacks = {
    .enter_bootloader = boot,
    .reset_target =
        [](P p) {
            lines(p, TIOCM_RTS, 100);
            lines(p, 0, 50);
        },
    .start_timer = [](P p, uint32_t ms) { self(p).deadline = now() + ms; },
    .remaining_time = [](P p) -> uint32_t {
        return uint32_t(std::max<int64_t>(0, self(p).deadline - now()));
    },
    .delay_ms = delay,
    .log =
        [](P p, esp_loader_log_level_t, const char *fmt, va_list args) {
            char s[1024]{};
            vsnprintf(s, sizeof s, fmt, args);
            self(p).report(Kind::log, toWide([NSString stringWithUTF8String:s]), 0);
        },
    .change_transmission_rate =
        [](P p, uint32_t rate) {
            speed_t speed = rate;
            return ioctl(self(p).fd, IOSSIOSPEED, &speed) == 0 ? ESP_LOADER_SUCCESS
                                                               : ESP_LOADER_ERROR_FAIL;
        },
    .write = [](P p, const uint8_t *b, uint16_t n,
                uint32_t ms) { return transfer(p, const_cast<uint8_t *>(b), n, ms, true); },
    .read = [](P p, uint8_t *b, uint16_t n, uint32_t ms) { return transfer(p, b, n, ms, false); }};
Serial::Serial(const Device &d, const Report &r)
    : esp_loader_port_t{&callbacks}, report(r), native(d.usb == L"303A:1001") {
    fd = open(ns(d.name).fileSystemRepresentation, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        throw wstring(L"Cannot open the port. Close serial monitors and check the USB driver.");
    if (ioctl(fd, TIOCEXCL) < 0 || tcgetattr(fd, &original) < 0) {
        close(fd);
        throw wstring(L"Port unavailable. Check the cable and driver.");
    }
    termios cfg = original;
    cfmakeraw(&cfg);
    cfg.c_cflag = CS8 | CLOCAL | CREAD;
    cfg.c_cc[VMIN] = 1;
    cfg.c_cc[VTIME] = 0;
    if (cfsetspeed(&cfg, B115200) || tcsetattr(fd, TCSANOW, &cfg)) {
        close(fd);
        throw wstring(L"Cannot configure 115200 baud.");
    }
    tcflush(fd, TCIOFLUSH);
}
Serial::~Serial() {
    tcsetattr(fd, TCSANOW, &original);
    close(fd);
}
} // namespace flash
