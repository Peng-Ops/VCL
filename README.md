# Lab 6 · 风景画廊

这个分支用 C++20、OpenGL 4.1 和 Dear ImGui 绘制六个可漫游场景。每个场景有四个预设机位，可切换原始渲染、梵高笔触、油画、卡通和黑白漫画五种风格。模型、材质、字体和着色器均随项目保存在本地。

## 运行

使用已经编译好的 Windows 版本时，直接打开 `bin/lab6.exe`。移动程序时请带上同级的 `assets` 和 `licenses` 目录。

从源码构建需要 CMake 3.24 以上、支持 C++20 的编译器、Ninja、Python 3 和支持桌面 OpenGL 4.1 的显卡驱动。以下命令从仓库根目录运行。首次配置会下载并校验 C++ 依赖，GLAD 从自带的 OpenGL 定义生成代码。CMake 只构建 Lab 6。

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target lab6 --parallel
.\build\release\bin\lab6.exe
```

若 MinGW 附带的 CMake 缺少证书包，可以给所用 Python 安装 `certifi`，或通过 `-DCMAKE_TLS_CAINFO=证书包路径` 指定可信 CA 文件。使用已有的 Xmake 环境也可执行 `xmake build lab6` 和 `xmake run lab6`。

## 看什么

| 场景 | 建议机位和风格 | 观察重点 |
| --- | --- | --- |
| 1 · 金色麦田 | 1，Van Gogh | 随风偏转的麦穗、旋转的风车、沿小径展开的村舍 |
| 2 · 樱花神社 | 2，Cartoon | 木桥、鸟居、落花和水面倒影 |
| 3 · 白崖灯塔 | 1，Original | 扫描岩层、灯塔、浪花和随涌浪起伏的帆船 |
| 4 · 星夜村庄 | 1，Van Gogh | 星月光晕、教堂玻璃、石桥和暖色路灯 |
| 5 · 秋日铁路 | 1，Original | 石砌拱桥、蒸汽机车、河岸灌木和落叶 |
| 6 · 河畔草甸 | 3，Oil Painting | 村道旁的市集和木栅栏，切到机位 2 可看河桥 |

侧栏可切换场景和风格，调整雾、阴影、反射和分辨率。切场景时模型解析和地形生成在后台进行，画面就绪后切回新场景的第一个机位。暂停后仍可调参、移动镜头、导出静帧。

| 操作 | 功能 |
| --- | --- |
| `1` 至 `4`、`R` | 选择机位、复位当前机位 |
| 空格、`F1` | 暂停或继续动画、收起或展开侧栏 |
| 鼠标左键拖动、滚轮 | 转向、缩放视角 |
| 单击画面后用 `WASD`、`Q/E`、`Shift` | 水平移动、下降或上升、加速 |
| **Save PNG** | 保存纯画面到程序目录下的 `captures`，同名文件自动编号 |

默认窗口为 1600 × 1000。交互模式默认使用 Van Gogh、100% 渲染比例、单采样，启用体积云、阴影和适用的水面反射。需要降低开销时，可在 **Render settings** 中选择 80% 或 60%，或关闭体积云和倒影。黑白漫画禁用辉光与时间滤波，避免线条变糊。

## 截图与性能测试

```powershell
$lab = ".\build\release\bin\lab6.exe"
& $lab --vangogh --scene 4 --view 1 --size 1920x1200 --msaa 4 --time 0 --capture "截图/星夜.png"
& $lab --original --size 1440x900 --msaa 4 --gallery "截图/全景"
& $lab --oil --scene 6 --time 2.5 --gallery "截图/河畔"
& $lab --cartoon --view 2 --gallery "截图/各场景第二机位"
& $lab --original --scene 5 --view 1 --size 1600x1000 --benchmark 450
```

- 风格参数有 `--original`、`--vangogh`、`--oil`、`--cartoon` 和 `--npr-pbr`。批处理未指定风格时使用 Original。
- `--capture` 导出一张，`--gallery` 默认导出全部 24 个预设，可用 `--scene 1..6` 或 `--view 1..4` 筛选。命令行路径相对启动目录，已有同名文件会被替换。
- `--time` 指定截图时刻，范围为 0 到 86400 秒，默认 0。截图使用固定时刻和无历史帧的渲染，避免帧率、系统缩放和上一机位影响结果。
- `--size` 设置交互初始窗口或批处理图像尺寸，每边 64 至 8192 像素。`--msaa` 支持 1、2、4、8，具体上限取决于显卡。大图和高采样组合需要更多显存。
- `--benchmark` 预热 12 帧，在首尾同步 GPU，输出每帧平均耗时。它测量关闭垂直同步的隐藏窗口渲染循环，不包含资源加载和 PNG 编码。批处理仍需要带 OpenGL 支持的图形会话。

## 验证和继续开发

```powershell
python -m pip install Pillow
python -X utf8 tools/check_lab6.py .\build\release\bin\lab6.exe
```

脚本在临时目录渲染 120 张预览图，检查大小、颜色、重复画面、导出一致性、动画、中文路径、命令行参数与各风格的连续渲染。默认还测试 4× MSAA，设备不支持时可追加 `--msaa 2` 或 `--msaa 1`。也可在 CMake 配置时给出 `-DLAB6_RENDER_TESTS=ON`，构建后执行 `ctest --test-dir build/release --output-on-failure`。

- [机位与场景参数](src/VCX/Labs/6-NPRScene/Locations.h)和[场景生成](src/VCX/Labs/6-NPRScene/Locations.cpp)
- [交互和渲染流程](src/VCX/Labs/6-NPRScene/CaseLandscape.cpp)与[着色器](src/VCX/Labs/6-NPRScene/shaders)
- [技术说明及论文参考](tutorials/Lab6-Environment.md)与[本机优化记录](tutorials/Lab6-Review.md)
- [画廊模型来源](assets/scenes/gallery/SOURCES.md)和[河畔村庄模型来源](assets/scenes/rivermeadow/SOURCES.md)

修改着色器后重新构建即可同步到运行目录。相机高度限制覆盖地形和主要桥面，没有建筑物或树木的完整碰撞检测。两种油画笔触依赖屏幕坐标，快速移动镜头时仍可能滑动。
