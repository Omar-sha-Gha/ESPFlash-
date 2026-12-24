#pragma once
#include "core.hpp"
#include <windows.h>
namespace flash {
struct Serial : esp_loader_port_t {
    HANDLE h = INVALID_HANDLE_VALUE;
    ULONGLONG deadline = 0;
    const Report &report;
    bool native;
    Serial(const Device &, const Report &);
    ~Serial();
    Serial(const Serial &) = delete;
    Serial &operator=(const Serial &) = delete;
};
} // namespace flash
