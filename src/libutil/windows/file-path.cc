#include <algorithm>
#include <cctype>
#include <codecvt>
#include <iostream>
#include <locale>

#include <windows.h>

#include "nix/util/file-path.hh"
#include "nix/util/file-path-impl.hh"
#include "nix/util/util.hh"

namespace nix {

std::optional<std::filesystem::path> maybePath(PathView path)
{
    if (path.length() >= 3 && (('A' <= path[0] && path[0] <= 'Z') || ('a' <= path[0] && path[0] <= 'z'))
        && path[1] == ':' && WindowsPathTrait<char>::isPathSep(path[2])) {
        std::filesystem::path::string_type sw = std::wstring{L"\\\\?\\"} + std::wstring{path};
        std::replace(sw.begin(), sw.end(), '/', '\\');
        return sw;
    }
    if (path.length() >= 7 && path[0] == '\\' && path[1] == '\\' && (path[2] == '.' || path[2] == '?')
        && path[3] == '\\' && ('A' <= path[4] && path[4] <= 'Z') && path[5] == ':'
        && WindowsPathTrait<char>::isPathSep(path[6])) {
        std::filesystem::path::string_type sw{path};
        std::replace(sw.begin(), sw.end(), '/', '\\');
        return sw;
    }
    return std::optional<std::filesystem::path::string_type>();
}

std::filesystem::path toOwnedPath(PathView path)
{
    std::optional<std::filesystem::path::string_type> sw = maybePath(path);
    if (!sw) {
        // FIXME why are we not using the regular error handling?
        std::wcerr << L"invalid path for WinAPI call [" << path << L"]" << std::endl;
        _exit(111);
    }
    return *sw;
}

const std::string & getStoreDrive()
{
    static std::string drive = []() {
        char buf[MAX_PATH];
        if (GetSystemWindowsDirectoryA(buf, MAX_PATH) > 0
            && strlen(buf) >= 2 && buf[1] == ':') {
            return std::string(buf, 2);  // "C:"
        }
        return std::string("C:");
    }();
    return drive;
}

std::string osPathToCanonString(std::string_view osPath)
{
    // Case 1: Windows style with drive letter, e.g. "C:\Users\foo" or "C:/Users/foo"
    if (osPath.size() >= 3
        && std::isalpha((unsigned char) osPath[0])
        && osPath[1] == ':'
        && (osPath[2] == '/' || osPath[2] == '\\'))
    {
        // Check if the drive matches the store drive
        const std::string & storeDriveStr = getStoreDrive();
        char inputDrive = std::toupper((unsigned char) osPath[0]);
        char storeDrive = std::toupper((unsigned char) storeDriveStr[0]);
        if (inputDrive != storeDrive) {
            throw Error("path '%s' is not on the configured store drive '%s'",
                       std::string(osPath), storeDriveStr);
        }

        // Remove the drive letter and convert to / separators
        std::string result;
        for (size_t i = 2; i < osPath.size(); ++i) {
            char c = osPath[i];
            result += (c == '\\' ? '/' : c);
        }

        return result;
    }

    // Case 2: Already in Unix format
    if (!osPath.empty() && osPath[0] == '/') {
        return std::string(osPath);
    }

    throw Error("path '%s' is not absolute", std::string(osPath));
}


std::filesystem::path canonStringToOSPath(std::string_view canonStr)
{
    if (canonStr.empty() || canonStr[0] != '/')
        throw Error("not a canonical path: '%s'", std::string(canonStr));

    // TODO: getStoreDrive() currently returns the system drive. 
    // Make it configurable via a Setting<> for explicit user control.
    std::string result = getStoreDrive();

    for (char c : canonStr) {
        result += (c == '/' ? '\\' : c);
    }

    return std::filesystem::path(result);
}

} // namespace nix
