#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wow {

struct Point {
    int x, y;
};

// 像素矩形由左上角坐标和宽高表示。
struct Region {
    int x, y, width, height;
};

// 与 Windows 的 32 位无压缩位图共用内存布局，第四字节不参与颜色判断。
struct Pixel {
    std::uint8_t blue, green, red, reserved;
};
static_assert(sizeof(Pixel) == 4);

class Frame {
public:
    Frame(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }
    bool contains(int x, int y) const { return x >= 0 && x < width_ && y >= 0 && y < height_; }
    Pixel* data() { return pixels_.data(); }
    const Pixel* data() const { return pixels_.data(); }
    const Pixel& at(int x, int y) const;

private:
    int width_, height_;
    std::vector<Pixel> pixels_;
};

void save_bmp(const Frame& frame, const std::wstring& path);
Frame load_bmp(const std::wstring& path);

} // wow 命名空间
