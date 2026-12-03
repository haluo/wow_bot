#include "frame.hpp"

#include <windows.h>
#include <atomic>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>

namespace wow {
namespace {

using File = std::unique_ptr<FILE, decltype(&std::fclose)>;
constexpr DWORD header_size = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

// 在目标目录中写完临时样本再替换，写入中断时保留原来的截图。
class PendingBmp {
public:
    explicit PendingBmp(const std::wstring& target) {
        static std::atomic<unsigned long> sequence{0};
        do {
            path_ = target + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
                    std::to_wstring(sequence++) + L".tmp";
            file_ = CreateFileW(path_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
        } while (file_ == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS);
        if (file_ == INVALID_HANDLE_VALUE)
            throw std::runtime_error("无法在目标目录创建临时 BMP 文件");
    }
    PendingBmp(const PendingBmp&) = delete;
    PendingBmp& operator=(const PendingBmp&) = delete;

    ~PendingBmp() {
        if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
        if (!path_.empty()) DeleteFileW(path_.c_str());
    }

    void write(const void* data, DWORD size) {
        DWORD written{};
        if (!WriteFile(file_, data, size, &written, nullptr) || written != size)
            throw std::runtime_error("写入 BMP 文件失败");
    }

    void commit(const std::wstring& target) {
        if (!CloseHandle(file_))
            throw std::runtime_error("关闭临时 BMP 文件失败");
        file_ = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(path_.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("无法替换目标 BMP 文件");
        path_.clear();
    }

private:
    std::wstring path_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
};

std::size_t pixel_count(int width, int height) {
    if (width <= 0 || height <= 0)
        throw std::invalid_argument("画面宽高必须为正数");
    auto count = static_cast<std::uint64_t>(width) * height;
    if (count > (std::numeric_limits<DWORD>::max() - header_size) / sizeof(Pixel))
        throw std::length_error("画面尺寸超过 BMP 容量");
    return static_cast<std::size_t>(count);
}

} // 匿名命名空间

Frame::Frame(int width, int height)
    : width_(width), height_(height), pixels_(pixel_count(width, height)) {}

const Pixel& Frame::at(int x, int y) const {
    if (!contains(x, y))
        throw std::out_of_range("取色坐标超出截图范围");
    return pixels_[static_cast<std::size_t>(y) * width_ + x];
}

void save_bmp(const Frame& frame, const std::wstring& path) {
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = frame.width();
    info.biHeight = -frame.height();
    info.biPlanes = 1;
    info.biBitCount = 32;
    info.biCompression = BI_RGB;
    info.biSizeImage = static_cast<DWORD>(frame.width()) * frame.height() * sizeof(Pixel);
    BITMAPFILEHEADER header{};
    header.bfType = 0x4d42;
    header.bfOffBits = header_size;
    header.bfSize = header_size + info.biSizeImage;

    PendingBmp file(path);
    file.write(&header, sizeof(header));
    file.write(&info, sizeof(info));
    file.write(frame.data(), info.biSizeImage);
    file.commit(path);
}

Frame load_bmp(const std::wstring& path) {
    File file(_wfopen(path.c_str(), L"rb"), std::fclose);
    if (!file)
        throw std::runtime_error("无法打开 BMP 文件");

    BITMAPFILEHEADER header{};
    BITMAPINFOHEADER info{};
    if (std::fread(&header, sizeof(header), 1, file.get()) != 1 ||
        std::fread(&info, sizeof(info), 1, file.get()) != 1 ||
        header.bfType != 0x4d42 || info.biSize != sizeof(info) ||
        header.bfOffBits < header_size || info.biPlanes != 1 ||
        info.biBitCount != 32 || info.biCompression != BI_RGB ||
        info.biHeight == std::numeric_limits<LONG>::min())
        throw std::runtime_error("需要 32 位无压缩 BMP 样本（BITMAPINFOHEADER）");

    const int height = info.biHeight < 0 ? -info.biHeight : info.biHeight;
    const auto bytes = pixel_count(info.biWidth, height) * sizeof(Pixel);
    if (_fseeki64(file.get(), 0, SEEK_END) != 0 ||
        _ftelli64(file.get()) < static_cast<__int64>(header.bfOffBits) + static_cast<__int64>(bytes) ||
        _fseeki64(file.get(), header.bfOffBits, SEEK_SET) != 0)
        throw std::runtime_error("BMP 像素数据不完整");

    Frame frame(info.biWidth, height);
    for (int row = 0; row < height; ++row) {
        int y = info.biHeight < 0 ? row : height - row - 1;
        auto* dest = frame.data() + static_cast<std::size_t>(y) * frame.width();
        if (std::fread(dest, sizeof(Pixel), frame.width(), file.get()) != static_cast<std::size_t>(frame.width()))
            throw std::runtime_error("读取 BMP 像素失败");
    }
    return frame;
}

} // wow 命名空间
