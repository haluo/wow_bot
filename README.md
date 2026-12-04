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

### 图形标定工具

`wow_calibrate.exe` 使用原生 Windows 界面，可以直接打开项目支持的 32 位无压缩 BMP。默认构建即可取色和框选，下面的命令从项目根目录打开瑟银矿样本。

```powershell
cmake --build build --target wow_calibrate wow_colors
.\build\wow_calibrate.exe .\samples\thorium\small-thorium.bmp
```

1. 点击「打开样本 BMP」载入参考图，或填写目标窗口的完整标题并点击「截图并保存」。标定工具会短暂隐藏，截取目标的可见客户区，再让你选择 BMP 的保存位置。打开新的样本会重新开始标定。
2. 在样本上单击以添加采样点，右侧显示原图坐标、期望 RGB 和匹配状态。拖动可框选有明暗变化的矿脉模板，矩形尺寸包含起点和终点。取消「适应画布」可切换到原始像素，用滚动条浏览大图。
3. 点击「验证 BMP」载入另一帧，用原样本的期望颜色进行比较。拖动容差滑块可立即查看各点的命中、未命中和越界状态。「返回样本」可继续取色或修改模板框。
4. 点击「复制判色命令」或「复制采矿命令」，粘贴到 PowerShell 即可回放当前画面。采矿命令使用原样本和模板框作为参考。工具优先使用同目录的场景程序，也可以通过文件对话框选择其他构建目录的程序。采矿程序由启用 `WOW_WITH_YOLO` 的构建提供。

### 命令行工具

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

默认构建提供综合入口 `wow_detect`、独立判色入口 `wow_colors` 和小地图导航入口 `wow_navigation`。启用 `WOW_WITH_YOLO` 会额外生成 `wow_mining` 和 `wow_detection`，并为它们和综合入口提供 `reference` 和 `yolo` 检测方式，需要与编译器和体系结构匹配的 OpenCV 4，包含 core、imgproc、dnn 组件。本机验证使用 MSVC x64 和 OpenCV 4.6。以下命令在已初始化 MSVC x64 开发环境的 PowerShell 中执行，将 `$opencv` 改为自己的 OpenCV 安装目录。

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

基础库 `wow_vision` 负责采集、找色、跟踪和场景运行。每个场景在 `src/scenes/` 下有独立目录。C++ 宿主可链接单个场景目标，例如 `wow_scene_colors`，或链接包含所有内置场景实现的静态库 `wow_scenes`。仅复用采集或运行器的程序可以只链接 `wow_vision`，单独构建该目标可运行 `cmake --build build --target wow_vision`。

每个场景的 `command.cpp` 解析该场景的选项，`main.cpp` 选择要运行的场景。综合入口 `wow_detect` 按子命令选用同一个场景命令。所有入口共用帧源、键位绑定、动作执行和输出逻辑。采矿和检测通过 `src/cli/detector_args.cpp` 组装 `src/vision/` 下的模板或 YOLO 检测器。

### 单独构建一个场景

在已配置的构建目录执行对应命令，CMake 会同时构建该目标的依赖。

| 场景 | 构建命令 | 示例入口 |
| --- | --- | --- |
| 判色 | `cmake --build build --target wow_colors` | `wow_colors.exe --point ...` |
| 小地图导航 | `cmake --build build --target wow_navigation` | `wow_navigation.exe --minimap ...` |
| 采矿 | `cmake --build build/msvc-yolo --target wow_mining` | `wow_mining.exe reference ...` |
| 检测 | `cmake --build build/msvc-yolo --target wow_detection` | `wow_detection.exe yolo ...` |

判色可以使用默认配置。采矿和检测的独立程序使用上文启用了 `WOW_WITH_YOLO` 的配置。可用各程序的 `--help` 查看参数。综合入口也支持原有的 `wow_detect colors`、`wow_detect mining` 和 `wow_detect reference` 等命令。

### 源码位置

| 位置 | 职责 |
| --- | --- |
| [运行器](src/runtime/scene_runner.hpp) | 为每份有效帧调用一次场景，分发本轮动作请求并返回观察记录。暂停时冻结场景时间，画面尺寸变化时重置场景 |
| [动作执行](src/runtime/action_executor.hpp) | 接收点击、点按和限时按住请求，统一处理松键时限和取消 |
| [键位绑定](src/runtime/key_bindings.hpp) | 把场景中的逻辑动作映射到玩家的实际键位 |
| [帧输入](src/runtime/frame_source.hpp) | BMP 序列提供间隔 100 毫秒的模拟时间，窗口输入使用单调时钟，每次采集至少间隔约 100 毫秒 |
| [目标观察器](src/scenes/target_observer.hpp) | 在同一帧上检测候选并跟踪选中位置，供需要目标坐标的场景复用 |
| [导航计算](src/navigation/guidance.hpp) 和 [小地图观测](src/navigation/minimap.hpp) | 计算屏幕坐标中的带符号转角和像素距离，从标定区域提取箭头朝向、矿点中心 |
| [导航场景](src/scenes/navigation/navigation_scene.hpp) | 跟踪单个目标，发出限时移动请求，检查动作结果，到达后可交给另一个场景 |
| [检测场景](src/scenes/detection/detection_scene.cpp) | 实现原有 `reference` 和 `yolo` 命令的点击请求、消失确认、超时逻辑 |
| [采矿场景](src/scenes/mining/mining_scene.cpp) | 寻找矿脉、请求交互、等待独立的采集结果提示。场景自己保存等待状态和时限 |
| [判色场景](src/scenes/colors/color_scene.cpp) | 按配置的采样点读取颜色，输出是否匹配。可用于观察技能栏等位置固定的界面元素 |

### 试跑纯判色

在默认构建中用两个已知像素验证场景。每个 `--point` 后面依次为 X、Y、红、绿、蓝和容差。所有点都满足时输出 `selected=(172,151) color-match`，坐标取自第一个点。颜色不符时输出 `color-mismatch`，采样点越界时输出 `color-out-of-frame`。默认只记录观察结果。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
.\build\wow_colors.exe --point 172 151 29 159 119 0 --point 150 100 32 170 135 0 $sample
```

要观察实时技能栏，把采样点换成游戏客户区中标定的位置，并将最后的 BMP 路径换为 `--window "游戏窗口的完整标题" 50`。

### 快捷键与限时移动

在 `colors` 的采样点后加 `--tap 动作` 或 `--hold 动作 毫秒`。第一次命中触发一次，持续命中只记录颜色。观察到颜色不符后，下次命中可再次触发。以下示例回放同一张图四次，第一条点按一次技能键，第二条模拟按住前进键 300 毫秒。输出中的 `down` 和 `up` 可用来检查按下和松开，`vk` 是绑定后的 Windows 虚拟键码。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
$frames = @($sample) * 4
.\build\wow_colors.exe --point 172 151 29 159 119 0 --tap Skill1 --bind Skill1 F2 @frames
.\build\wow_colors.exe --point 172 151 29 159 119 0 --hold MoveForward 300 @frames
```

| 逻辑动作 | 默认键位 |
| --- | --- |
| `Interact`、`Skill1`、`Jump` | F、1、空格 |
| `MoveForward`、`MoveBackward` | W、S |
| `TurnLeft`、`TurnRight` | A、D |
| `StrafeLeft`、`StrafeRight` | Q、E |

用可重复的 `--bind 动作 单键` 匹配自己的游戏设置。支持字母、数字、F1 到 F12、Space 和 Up、Down、Left、Right。一次可按住一个键，时长为 1 到 2000 毫秒。新的不同动作会先松开原键。运行器在暂停、停止、遇到空帧或画面尺寸变化时取消按住状态，回放结束时也会松键。

要实际发送，把下例的颜色、坐标和标题换成客户端的标定值。目标窗口须可见并位于前台。程序按完整标题绑定一个窗口，后台等待期间会消耗采集帧数，方便从终端切回游戏。实时执行器独立于截图检查到期和失焦，按 Ctrl+C 可结束采集并松键。判色场景发送配置的快捷键，检测场景发送左键，采矿场景在矿脉位置发送右键。

```powershell
.\build\wow_colors.exe --point 12 8 220 180 60 8 --hold MoveForward 300 --bind MoveForward W --send-input --window "游戏窗口的完整标题" 100
```

窗口执行器使用定向的 Win32 按键和鼠标消息。投递成功表示消息已进入目标窗口的队列，游戏是否响应要通过实际画面确认。BMP 回放和省略 `--send-input` 的窗口采集均只记录动作。

### 用小地图导航到一个矿点

导航采用固定朝北、缩放不变的小地图。用 `wow_calibrate` 打开完整客户区截图，记下小地图内容区的左、上、宽、高，以及玩家箭头中心的整帧坐标。从箭尖和矿点各取一个能区分背景的颜色。箭尖采样环的内外半径以玩家中心为原点，调到转身时只有箭尖一侧命中。矿点取色须覆盖同一图标中至少两个相连像素。

下面是完整的离线回放。四张 48 × 48 的合成图依次表示玩家面北、转向右边的矿点、前进后靠近、进入到达半径。重复帧用于模拟动作持续时间和连续观测。

```powershell
$dir = 'samples/navigation'
$frames = @("$dir/turn.bmp") * 3 + @("$dir/aligned.bmp") * 7 + @("$dir/closer.bmp") * 5 + @("$dir/near.bmp") * 2
$nav = @('--minimap',0,0,48,48,'--player',24,24,'--tip',3,5,0,220,255,0,'--ore',255,194,30,0)
.\build\wow_navigation.exe @nav @frames
```

回放应看到 `TurnRight`、`nav-turn-confirmed`、`MoveForward`、`nav-move-confirmed` 和 `nav-arrived`。输出的 `turn-deg` 正值表示右转，负值表示左转，目标在正后方时选右转。转向要看到箭头按请求的方向转动并更接近目标方向，前进要看到同一矿点的像素距离缩短。每次松键后用两帧复核。连续两帧进入到达半径后停止移动。

| 参数 | 默认值 | 含义 |
| --- | --- | --- |
| `--arrive-px`、`--aligned-deg` | 8 像素、12 度 | 到达半径、允许前进的朝向误差 |
| `--progress-px`、`--track-px` | 2、12 像素 | 前进后要求的距离缩短量、相邻观测间同一矿点允许的最大位移 |
| `--icon-span` | 12 像素 | 单个矿点色块的最大宽度和高度 |
| `--turn-ms`、`--forward-ms` | 120、250 毫秒 | 单次转向和前进的最长按键时间 |

初次选择最近且可区分的矿点。锁定后，箭头无法判定、矿点丢失、跟踪范围出现多个候选或采集失败，都会松键并等待重新观测。同类动作连续三次未能验证进展会进入 `nav-stalled`，重新启动场景后才恢复。这个循环适用于接近小地图上已经出现的单个静止目标，遇到障碍会停下。

在游戏中，将上面 `$nav` 的合成图参数替换为客户区实测值，用实际窗口标题进行预览。可用 `--bind TurnLeft Left --bind TurnRight Right` 匹配游戏内的转身键位。实时执行时在 `--window` 前显式添加 `--send-input`，并将游戏置于前台。

```powershell
.\build\wow_navigation.exe @nav --window "游戏窗口的完整标题" 100
```

采矿场景同样接受 `$nav`。到达之后，它从下一帧开始识别主画面矿脉，剔除与小地图相交的候选框，再由原有的采矿逻辑发起右键交互并等待结果。下例使用模板检测，模板需要与实际矿脉外观匹配。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
.\build\msvc-yolo\wow_mining.exe reference $sample 101 36 150 239 @nav --window "游戏窗口的完整标题" 100
```

### 试跑采矿

用同一张瑟银矿图回放两帧，第一帧应输出 `click-request mining-interact`，第二帧应输出 `awaiting-mining-result`。

```powershell
$sample = 'samples/thorium/small-thorium.bmp'
$mining = '.\build\msvc-yolo\wow_mining.exe'
& $mining reference $sample 101 36 150 239 $sample $sample
```

将输入改为 `--window`、完整窗口标题和采集次数，即可观察真实窗口。目标区域需要可见。窗口最小化或暂时不可用时输出 `unavailable` 及原因，保留等待状态并继续下一次采集。全部尝试均失败时命令以非零状态退出。

```powershell
& $mining reference $sample 101 36 150 239 --window "游戏窗口的完整标题" 50
```

使用自训练模型时，在 `wow_mining.exe` 后使用 `yolo 模型.onnx 类别总数 矿脉类别编号`，后面接相同的场景选项和输入。完成提示需要在实际客户端上标定。用 `--success-pixel X Y R G B 容差` 指定采样点，可重复传入多个点。所有点须在同一帧命中。采样坐标相对于输入帧，应选择本轮采集成功后出现的独立提示。启动时已经亮起的提示须先消退，再开始新交互。

以下参数仅演示格式，坐标和颜色需要替换为自己的标定值。

```powershell
& $mining reference $sample 101 36 150 239 --success-pixel 12 8 220 180 60 8 --timeout-ms 8000 --window "游戏窗口的完整标题" 100
```

未配置完成提示时仍可验证发现矿脉和发起交互。矿脉消失、采集失败都不会产生 `mining-complete`。默认确认时限为 8 秒，超时后输出 `mining-timeout`。同一矿脉持续可见期间只请求一次交互。

### 添加另一个场景

1. 在 `src/scenes/<场景名>/` 下实现 `Scene::tick(frame, now)` 和 `reset()`。例如打怪场景可同时观察目标位置、姓名板和技能栏，自行判断何时请求选中、何时确认成功。
2. 参考 [判色命令](src/scenes/colors/command.cpp)，在场景目录的 `command.cpp` 实现参数解析，在 `command.hpp` 声明 `SceneCommand`，由本目录的 `main.cpp` 调用 `run_cli`。CMake 中用 `add_scene(场景名 实现文件名去掉扩展名 wow_scene_cli)` 注册实现，使用内置检测器时将最后一个参数换为 `wow_detector_cli`。用 `add_scene_executable(场景名)` 生成独立入口，同时在 [综合入口](src/detect_main.cpp) 的命令列表中登记该场景。
3. 在 `SceneDecision::action` 中返回 `ClickRequest`、`KeyTap{GameKey::Skill1}` 或 `KeyHold{GameKey::MoveForward, std::chrono::milliseconds(300)}`。点击坐标相对于本帧。为场景构造确定的帧和时间序列，通过 `run_frames(scene, source, trace, executor)` 接入记录器或窗口执行器并验证动作。
