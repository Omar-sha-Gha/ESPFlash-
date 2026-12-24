#pragma once
#include <filesystem>
#include <string_view>
#include <system_error>
namespace flash {
struct OtaSender { // v1.2
    virtual ~OtaSender() = default;
    virtual std::error_code send(std::string_view endpoint, const std::filesystem::path &image) = 0;
};
struct ReleaseFetcher { // v2.0
    virtual ~ReleaseFetcher() = default;
    virtual std::error_code fetch(std::string_view githubRepoUrl, std::string_view assetName,
                                  const std::filesystem::path &destination) = 0;
};
} // namespace flash
