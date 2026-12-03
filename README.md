# 魔兽图色采集基础库

这是一个 Windows C++17 项目。静态库 `wow_vision` 提供窗口客户区截图、BMP 样本读写、像素读取和多点判色。命令行工具 `wow_probe` 用于采样和离线取色。每次采集得到一张独立的 `Frame`，多个识别规则可以读取同一帧。

## 构建与测试

在装有 CMake 和 MinGW-w64 的 Windows 环境中，从项目根目录运行以下命令。

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## 截图与取色

将示例中的标题改为目标窗口的完整标题。保持目标区域可见，再执行采集。以下命令分别保存整个客户区和其中一块矩形区域，再读取小图上的两个点。

```powershell
$title = "目标窗口的完整标题"
.\build\wow_probe.exe capture $title .\client.bmp
.\build\wow_probe.exe capture $title .\region.bmp 100 200 160 48
.\build\wow_probe.exe pixel .\region.bmp 0 0 159 47
```

裁剪参数依次为左、上、宽、高，以客户区左上角为原点，单位为物理像素。读样本时以样本左上角为原点。例如上面小图的 `(0, 0)` 对应客户区的 `(100, 200)`。取色输出为 `#RRGGBB`，整窗截图会输出客户区的实际宽高。

## 采集范围

GDI 后端读取屏幕上可见的像素。其他窗口遮挡采集区域时，结果会包含遮挡物。建议用窗口化或无边框模式，在目标客户端先保存一张样本，目视确认采集内容。窗口最小化、多个可见窗口同名、裁剪区域越界时，命令会报错并返回非零退出码。

样本采用 32 位无压缩 BMP。再次写入同一路径时，工具先在同目录完成新样本，再替换原文件。离线读取支持具有 40 字节信息头的同格式 BMP，包括自上而下和自下而上两种行顺序。

## C++ 接口

包含 `capture.hpp` 后可使用 `wow::capture_client`，传入完整窗口标题以及可选的 `wow::Region`。用 `Frame::at(x, y)` 获取像素的 `red`、`green`、`blue` 分量。`wow::load_bmp` 也返回 `Frame`，因此同一段识别代码既可读取现场截图，也可在固定样本上复现问题。

命令行工具的应用清单已启用逐显示器 DPI 感知。自行链接静态库时，宿主程序也应启用逐显示器 DPI 感知，以便在缩放桌面上使用物理像素坐标。

### 多点判色

包含 `match_points.hpp` 即可在同一帧上检查一组采样点。下例的坐标和颜色仅供演示，实际值可用 `wow_probe pixel` 从样本取得。

```cpp
#include "match_points.hpp"

bool matches_sample(const wow::Frame& frame) {
    static const std::vector<wow::PointRule> rules{
        {12, 8, {0xD8, 0xB4, 0x5A}, 8},
        {20, 8, {0x31, 0x28, 0x10}, 3}
    };
    return wow::match_points(frame, rules).matched();
}
```

每个点按红、绿、蓝顺序填写期望颜色。三个通道的绝对差值都小于或等于该点的容差时，该点命中。省略容差表示精确匹配。所有点命中时，`matched()` 才返回真。

调试时可保存返回值，遍历 `result.mismatches`。每条记录按输入顺序保留原始规则 `rule` 和实际颜色 `actual`。坐标超出当前帧时，`actual` 为空，其余点仍会检查。规则列表为空或容差超出 0～255 时，函数抛出 `std::invalid_argument`。

### 区域内多点找色

`wow::find_points` 用于图案位置会变化的情况。使用同一个 `match_points.hpp` 头文件，图案中每个点的坐标表示相对于锚点的像素偏移，可以为负数。下例在当前帧中搜索两个水平相距 8 像素的色点，以左侧色点为锚点。

```cpp
#include "match_points.hpp"

std::vector<wow::Point> locate_pattern(const wow::Frame& frame) {
    static const std::vector<wow::PointRule> pattern{
        {0, 0, {0xD8, 0xB4, 0x5A}, 8},
        {8, 0, {0x31, 0x28, 0x10}, 3}
    };
    return wow::find_points(frame, {0, 0, frame.width(), frame.height()}, pattern);
}
```

搜索区域按左、上、宽、高填写。锚点和所有采样点都须位于区域内，只有写入图案的点才检查颜色。结果按从上到下、从左到右排列，保留重叠命中。返回坐标相对于当前帧左上角，即使搜索区域从帧中部开始也沿用该原点。

没有命中或区域容不下整个图案时，返回空列表。区域越界或宽高小于等于零时抛出 `std::out_of_range`。空图案和非法容差的处理与 `match_points` 一致。
