#include "awakening/cli/completion.h"
#include "awakening/cli/ability_names.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace awakening::cli {
namespace {
char lowerAscii(char ch) noexcept {
    return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
}

std::size_t commonPrefix(std::string_view a, std::string_view b) noexcept {
    std::size_t size = 0;
    while (size < a.size() && size < b.size() && lowerAscii(a[size]) == lowerAscii(b[size])) {
        ++size;
    }
    return size;
}

bool startsWith(std::string_view name, std::string_view prefix) noexcept {
    return commonPrefix(name, prefix) == prefix.size();
}

std::vector<std::string> suggestions(int argc, const char* const* argv) {
    if (argc == 0) {
        return {"list", "next", "plan", "status", "off", "help"};
    }
    if (!argv || !argv[0]) {
        return {};
    }
    if (_stricmp(argv[0], "list") == 0 && argc == 1) {
        return completionNames(true);
    }
    const bool next = _stricmp(argv[0], "next") == 0 && argc == 1;
    const bool plan = _stricmp(argv[0], "plan") == 0 && argc >= 1 && argc <= 5;
    return next || plan ? completionNames(false) : std::vector<std::string>{};
}

std::string safeCommonPrefix(const std::vector<std::string>& matches) {
    if (matches.size() < 2) {
        return {};
    }
    const auto& first = matches.front();
    std::size_t common = first.size();
    for (const auto& match : matches) {
        common = std::min(common, commonPrefix(first, match));
    }
    auto boundary = common;
    while (boundary > 0 && boundary < first.size() &&
           (static_cast<unsigned char>(first[boundary]) & 0xc0) == 0x80) {
        --boundary;
    }
    // The core extends a common prefix byte by byte. Emit a harmless boundary prefix when it
    // would otherwise split a Chinese character. A second Tab cycles to the real candidates.
    return boundary < common ? first.substr(0, boundary) : std::string{};
}
} // namespace

void __fastcall complete(const char*, int argc, const char* const* argv, const char* prefix,
                         MhwRngCompletionSinkFn add, void* sink, void*) noexcept {
    if (!add || !prefix || argc < 0) {
        return;
    }
    try {
        auto matches = suggestions(argc, argv);
        matches.erase(std::remove_if(matches.begin(), matches.end(),
                                     [prefix](const auto& name) { return !startsWith(name, prefix); }),
                      matches.end());
        const auto boundary = safeCommonPrefix(matches);
        if (!boundary.empty() && startsWith(boundary, prefix)) {
            add(boundary.c_str(), sink);
        }
        for (const auto& name : matches) {
            add(name.c_str(), sink);
        }
    } catch (...) {
    }
}
} // namespace awakening::cli
