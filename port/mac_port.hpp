#pragma once
#include "core.hpp"
#include <termios.h>
namespace flash {
struct Serial : esp_loader_port_t {
    int fd = -1;
    int64_t deadline = 0;
    termios original{};
    const Report &report;
    bool native;
    Serial(const Device &, const Report &);
    ~Serial();
    Serial(const Serial &) = delete;
    Serial &operator=(const Serial &) = delete;
};
std::vector<uint8_t> loadImage(const wstring &);
} // namespace flash
