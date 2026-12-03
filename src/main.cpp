#include "capture.hpp"

#include <windows.h>
#include <cerrno>
#include <cstdio>
#include <cwchar>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

constexpr char usage[] =
    "按完整窗口标题截取客户区，或读取已保存样本的颜色：\n"
    "  wow_probe capture \"窗口标题\" 输出.bmp [左 上 宽 高]\n"
    "  wow_probe pixel 样本.bmp X Y [X Y ...]\n";

void print_utf8(FILE* stream, const char* message) {
    const HANDLE device = GetStdHandle(stream == stdout ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);
    DWORD mode{};
    if (!GetConsoleMode(device, &mode)) {
        std::fputs(message, stream);
        return;
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, message, -1, nullptr, 0);
    if (length <= 0) return;
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, message, -1, wide.data(), length);
    DWORD written{};
    WriteConsoleW(device, wide.c_str(), length - 1, &written, nullptr);
}

int integer(const wchar_t* text) {
    wchar_t* end{};
    errno = 0;
    const long value = std::wcstol(text, &end, 10);
    if (end == text || *end || errno == ERANGE || value < 0 || value > std::numeric_limits<int>::max())
        throw std::invalid_argument("坐标和尺寸应为非负整数");
    return static_cast<int>(value);
}

} // 匿名命名空间

int wmain(int argc, wchar_t** argv) {
    try {
        const std::wstring_view command = argc > 1 ? argv[1] : L"";
        if ((argc == 1 || command == L"--help") && argc <= 2) {
            print_utf8(stdout, usage);
            return 0;
        }
        if (command == L"capture" && (argc == 4 || argc == 8)) {
            std::optional<wow::Region> region;
            if (argc == 8)
                region = wow::Region{integer(argv[4]), integer(argv[5]), integer(argv[6]), integer(argv[7])};
            const auto frame = wow::capture_client(argv[2], region);
            wow::save_bmp(frame, argv[3]);
            std::printf("%d x %d\n", frame.width(), frame.height());
            return 0;
        }
        if (command == L"pixel" && argc >= 5 && argc % 2 == 1) {
            const auto frame = wow::load_bmp(argv[2]);
            for (int i = 3; i < argc; i += 2) {
                int x = integer(argv[i]);
                int y = integer(argv[i + 1]);
                const auto& p = frame.at(x, y);
                std::printf("(%d, %d) #%02X%02X%02X\n", x, y,
                            unsigned(p.red), unsigned(p.green), unsigned(p.blue));
            }
            return 0;
        }
        print_utf8(stderr, usage);
        return 2;
    } catch (const std::exception& error) {
        print_utf8(stderr, error.what());
        print_utf8(stderr, "\n");
        return 1;
    }
}
