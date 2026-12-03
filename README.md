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

## 怪物与采集物检测

`wow_detect` 从本地 BMP 读入画面，输出候选框、选中坐标和控制器产生的动作请求。可以只传一张图片，也可以按采集顺序传入多张，逐帧观察选中目标的变化。回放以每帧 100 毫秒的模拟时间驱动控制器，点击请求仅输出到终端。

### 构建检测工具

默认构建会生成 `wow_detect`，可直接回放或实时运行固定位置判色。启用 `WOW_WITH_YOLO` 会额外提供 `reference` 和 `yolo` 检测方式，需要与编译器和体系结构匹配的 OpenCV 4，包含 core、imgproc、dnn 组件。本机验证使用 MSVC x64 和 OpenCV 4.6。以下命令在已初始化 MSVC x64 开发环境的 PowerShell 中执行，将 `$opencv` 改为自己的 OpenCV 安装目录。

```powershell
$opencv = 'D:\dev\opencv\opencv\build\x64\vc15'
$env:PATH = "$opencv\bin;$env:PATH"
cmake -S . -B build/msvc-yolo -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DWOW_WITH_YOLO=ON "-DOpenCV_DIR=$opencv/lib"
cmake --build build/msvc-yolo
ctest --test-dir build/msvc-yolo --output-on-failure
```

### 用瑟银矿样本试跑

仓库中的 [小型瑟银矿样本](samples/thorium/small-thorium.bmp) 由原图转换为项目使用的 32 位 BMP。图片为 358 × 328 像素，人工标注框为左 101、上 36、宽 150、高 239。旁边的 [YOLO 标注](samples/thorium/small-thorium.txt) 采用归一化中心坐标和宽高，此样本的类别 0 表示小型瑟银矿。游戏画面版权归 Blizzard Entertainment，Warcraft Wiki 文件记录的上传者为 Yuvalal。[原始图片与来源记录](https://warcraft.wiki.gg/wiki/File:Small_Thorium_Vein.png)

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
.\build\msvc-yolo\wow_detect.exe reference $sample 101 36 150 239 $sample
```

`reference` 从第一张图裁出参考块，在后续各帧中查找相关系数最高的位置，最低相似度为 0.85。用原图回放，框中心应为 `(176,155)`。这种方式适合复现相同视角和尺寸下的定位。自动化测试还将矿脉图块移到新坐标，并检查空白帧。

### 用 YOLO 模型检测

将自己的检测权重导出为固定 640 × 640 输入的 ONNX。命令参数依次为模型路径、模型类别总数、目标类别编号、一个或多个 BMP 路径。例如，若训练集有怪物和矿脉两个类别，且矿脉的编号为 1，可以运行：

```powershell
.\build\msvc-yolo\wow_detect.exe yolo .\models\wow.onnx 2 1 .\samples\thorium\small-thorium.bmp
```

示例模型路径由调用者提供。检测器支持 YOLOv5 的 `[1,N,5+C]` 和 YOLOv8 的 `[1,4+C,N]` 浮点检测输出，要求坐标已解码为模型输入像素，框格式为中心坐标和宽高，抑制重复框由程序完成。程序等比缩放并填边，将同类候选框映射回原图，置信度门槛为 0.25，重复框抑制的 IoU 阈值为 0.45。怪物和矿脉的识别效果取决于模型训练时的类别和样本。[OpenCV YOLO 模型说明](https://docs.opencv.org/4.x/da/d9d/tutorial_dnn_yolo.html)

`TargetSelector` 首次选取得分最高的目标。后续优先跟踪上一中心点 80 像素内最近的同类候选，连续两帧找不到才报告目标消失，之后才重新选取。临近的同类目标相互交叉时可能交换身份。切换采集区域或视角时可调用 `reset()` 清除跟踪记录。

## 场景运行与扩展

基础库 `wow_vision` 负责采集、找色、跟踪和场景运行。内置场景编译在独立的 `wow_scenes` 库中，链接它时会一并链接基础库。仅复用采集或运行器的程序可以只链接 `wow_vision`，单独构建该目标可运行 `cmake --build build --target wow_vision`。

命令行根据场景名调用组装函数。判色场景使用像素规则，采矿场景组合目标观察器和采集完成规则。使用模板或 YOLO 时，组装函数使用可选的 `wow_yolo` 库创建检测器。入口负责提供 BMP 序列或窗口帧源、运行时钟和观察记录，将动作请求打印到终端。

| 位置 | 职责 |
| --- | --- |
| [运行器](src/runtime/scene_runner.hpp) | 为每份有效帧调用一次场景，分发本轮动作请求并返回观察记录。暂停时冻结场景时间，画面尺寸变化时重置场景 |
| [帧输入](src/runtime/frame_source.hpp) | BMP 序列提供间隔 100 毫秒的模拟时间，窗口输入使用单调时钟，每次采集至少间隔约 100 毫秒 |
| [目标观察器](src/scenes/target_observer.hpp) | 在同一帧上检测候选并跟踪选中位置，供需要目标坐标的场景复用 |
| [检测场景](src/scenes/detection_scene.cpp) | 实现原有 `reference` 和 `yolo` 命令的点击请求、消失确认、超时逻辑 |
| [采矿场景](src/scenes/mining/mining_scene.cpp) | 寻找矿脉、请求交互、等待独立的采集结果提示。场景自己保存等待状态和时限 |
| [判色场景](src/scenes/color_scene.cpp) | 按配置的采样点读取颜色，输出是否匹配。可用于观察技能栏等位置固定的界面元素 |

### 试跑纯判色

在默认构建中用两个已知像素验证场景。每个 `--point` 后面依次为 X、Y、红、绿、蓝和容差。所有点都满足时输出 `selected=(172,151) color-match`，坐标取自第一个点。颜色不符时输出 `color-mismatch`，采样点越界时输出 `color-out-of-frame`。该场景只记录观察结果。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
.\build\wow_detect.exe colors --point 172 151 29 159 119 0 --point 150 100 32 170 135 0 $sample
```

要观察实时技能栏，把采样点换成游戏客户区中标定的位置，并将最后的 BMP 路径换为 `--window "游戏窗口的完整标题" 50`。

### 试跑采矿

用同一张瑟银矿图回放两帧，第一帧应输出 `click-request mining-interact`，第二帧应输出 `awaiting-mining-result`。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
$detect = '.\build\msvc-yolo\wow_detect.exe'
& $detect mining reference $sample 101 36 150 239 $sample $sample
```

将输入改为 `--window`、完整窗口标题和采集次数，即可观察真实窗口。目标区域需要可见。窗口最小化或暂时不可用时输出 `unavailable` 及原因，保留等待状态并继续下一次采集。全部尝试均失败时命令以非零状态退出。

```powershell
& $detect mining reference $sample 101 36 150 239 --window "游戏窗口的完整标题" 50
```

使用自训练模型时，改用 `mining yolo 模型.onnx 类别总数 矿脉类别编号`，后面接相同的场景选项和输入。完成提示需要在实际客户端上标定。用 `--success-pixel X Y R G B 容差` 指定采样点，可重复传入多个点。所有点须在同一帧命中。采样坐标相对于输入帧，应选择本轮采集成功后出现的独立提示。启动时已经亮起的提示须先消退，再开始新交互。

以下参数仅演示格式，坐标和颜色需要替换为自己的标定值。

```powershell
& $detect mining reference $sample 101 36 150 239 --success-pixel 12 8 220 180 60 8 --timeout-ms 8000 --window "游戏窗口的完整标题" 100
```

未配置完成提示时仍可验证发现矿脉和发起交互。矿脉消失、采集失败都不会产生 `mining-complete`。默认确认时限为 8 秒，超时后输出 `mining-timeout`。同一矿脉持续可见期间只请求一次交互。

### 添加另一个场景

1. 在 `src/scenes/` 下实现 `Scene::tick(frame, now)` 和 `reset()`。例如打怪场景可同时观察目标位置、姓名板和技能栏，自行判断何时请求选中、何时确认成功。
2. 将源文件加入 CMake 的 `wow_scenes` 目标。在 [命令组装模块](src/cli/scene_commands.cpp) 编写返回 `std::unique_ptr<Scene>` 的组装函数，消费该场景的选项，然后在 `scenes` 表登记名称、函数和用法。余下参数由入口统一解析成帧源。C++ 宿主也可直接构造场景并调用 `run_frames(scene, source, trace)`。
3. 为场景构造确定的帧和时间序列，断言动作请求和状态事件。动作坐标相对于本帧，后续接入实际执行器时可通过运行器的 `ActionSink` 接收。
