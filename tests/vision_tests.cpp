#include "frame.hpp"

#include <windows.h>
#include <array>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Action>
void expect_failure(Action action) {
    try { action(); }
    catch (const std::exception&) { return; }
    throw std::runtime_error("预期操作报错，但实际成功");
}

struct Sample {
    wchar_t path[MAX_PATH]{};
    Sample() {
        wchar_t directory[MAX_PATH]{};
        const DWORD length = GetTempPathW(MAX_PATH, directory);
        check(length && length < MAX_PATH && GetTempFileNameW(directory, L"wow", 0, path),
              "创建测试样本路径失败");
    }
    ~Sample() { DeleteFileW(path); }
};

void test_frame_and_files() {
    Sample sample;
    wow::Frame original(2, 2);
    original.data()[0] = {0x56, 0x34, 0x12, 0};
    original.data()[3] = {0x44, 0x55, 0x66, 0};
    wow::save_bmp(original, sample.path);
    auto restored = wow::load_bmp(sample.path);
    check(restored.width() == 2 && restored.height() == 2, "图片尺寸错误");
    check(restored.at(0, 0).red == 0x12 && restored.at(0, 0).green == 0x34 &&
          restored.at(0, 0).blue == 0x56 && restored.at(1, 1).red == 0x66, "取色或行顺序错误");
    expect_failure([&] { restored.at(-1, 0); });
    expect_failure([&] { restored.at(0, 2); });
    expect_failure([] { wow::Frame invalid(0, 1); });
    expect_failure([] { wow::Frame invalid(std::numeric_limits<int>::max(), 2); });

    // 模拟目标文件正在被使用，失败的覆盖操作应保留原样本。
    {
        const auto handle = CreateFileW(sample.path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        check(handle != INVALID_HANDLE_VALUE, "锁定测试样本失败");
        std::unique_ptr<void, decltype(&CloseHandle)> lock(handle, CloseHandle);
        expect_failure([&] { wow::save_bmp(wow::Frame(1, 1), sample.path); });
    }
    check(wow::load_bmp(sample.path).at(0, 0).red == 0x12, "原样本遭到破坏");

    // 使用独立构造的自下而上 BMP，避免读写器同时颠倒行顺序而掩盖错误。
    const std::array<unsigned char, 62> bottom_up = {
        0x42,0x4d,62,0,0,0,0,0,0,0,54,0,0,0,
        40,0,0,0,1,0,0,0,2,0,0,0,1,0,32,0,
        0,0,0,0,8,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0x33,0x22,0x11,0,0xcc,0xbb,0xaa,0
    };
    auto write_sample = [&](std::size_t length) {
        std::unique_ptr<FILE, decltype(&std::fclose)> file(_wfopen(sample.path, L"wb"), std::fclose);
        check(file && std::fwrite(bottom_up.data(), length, 1, file.get()) == 1, "写入测试样本失败");
    };
    write_sample(bottom_up.size());
    const auto converted = wow::load_bmp(sample.path);
    check(converted.at(0, 0).red == 0xaa && converted.at(0, 1).blue == 0x33, "正高度 BMP 解析错误");
    write_sample(bottom_up.size() - 1);
    expect_failure([&] { wow::load_bmp(sample.path); });
    write_sample(10);
    expect_failure([&] { wow::load_bmp(sample.path); });
}

} // 匿名命名空间

int main() {
    try {
        test_frame_and_files();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
