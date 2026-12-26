<p align="center">
  <img src="assets/Coal-Poster.jpg" alt="煤球 Coal 海报" width="100%" />
</p>

<h1 align="center">煤球 · Coal</h1>

<p align="center">
  轻量级 Windows 原生桌面小黑猫与配套光标动画（纯 C++ / Win32 编写，零外部运行时依赖）
</p>

<p align="center">
  <a href="https://github.com/lan134342/Coal/releases/latest">下载 Coal.exe (Windows x64)</a>
  &nbsp;·&nbsp;
  <a href="#宣传片">官方宣传片</a>
  &nbsp;·&nbsp;
  <a href="#互动方式">互动方式</a>
  &nbsp;·&nbsp;
  <a href="#从源码构建">从源码构建</a>
  &nbsp;·&nbsp;
  <a href="LICENSE">非商业使用协议</a>
  &nbsp;·&nbsp;
  <a href="https://linux.do/">LINUX DO 社区</a>
</p>

---

## 宣传片

https://github.com/user-attachments/assets/fcf46575-304d-4469-b2aa-03e94944c677

> 62 秒一镜到底无缝循环宣传片（由煤球原生 C++ 引擎渲染，配纯代码合成原创轻爵士配乐与拟音）。如需下载无损感 1080p 60fps 母版，请前往 Release 获取 [Coal-Film.mp4](https://github.com/lan134342/Coal/releases/download/v1.0.0/Coal-Film.mp4) 或 720p 网页版 [Coal-Web.mp4](https://github.com/lan134342/Coal/releases/download/v1.0.0/Coal-Web.mp4)。

## 快速运行

- 适用系统：Windows 10（较新版本）与 Windows 11 的 x64 电脑。
- 前往 [Releases](https://github.com/lan134342/Coal/releases/latest) 下载 `Coal.exe`，双击即可运行，**不需要管理员权限**。
- 程序没有主窗口，启动后会在任务栏通知区域显示黑猫图标（必要时展开隐藏图标）。文件未经数字签名。
- 普通箭头会临时替换为黑色小圆点；文本输入、链接和窗口缩放会使用各自的黑色形状，切换时平滑过渡。煤球绘制的光标层与猫咪层均可穿透点击，不会改动鼠标坐标。

## 互动方式

- **左键单击 / 双击**：单击拍爪，双击眯眼笑。点击时黑点会微微压扁、放大，并带着淡淡的波纹弹回原位；连点会顺滑衔接上一次动作。
- **右键 / 中键**：右键招手，长按持续挥爪；中键轻盈蹦跳。
- **滚轮翻滚**：朝起滚时的鼠标位置翻滚，距离太近时原地打滚（冷却 2.4 秒；按住 `Ctrl` 滚动不触发翻滚）。
- **拖拽扑抓与文字选择动画**：按住左键拖动松开后会扑过去。拖选或双击选词时，选中文字两端会渐显起止括号（跨行与反向拖动均支持），松手后细线沿选区扫过，括号缓慢淡出。
  - 选区位置取自 Windows UI 自动化接口，**只查询几何位置，不读取文字内容或剪贴板**，且自动跳过密码框。部分自绘编辑器、远程桌面或不同权限窗口可能无法提供选区。
- **毛线球玩具**：站稳几秒后煤球会偶尔掏出一颗珊瑚红毛线球，左右爪轮流拨着玩；再次追逐或响应按键时自动收起。也可以通过托盘右键菜单直接选择「玩毛线球」。
- **自然入睡**：静置一段时间后会先打哈欠、伸懒腰，再收爪、低头蜷缩入睡；移动或点击鼠标即可唤醒。

### 托盘右键菜单

右键任务栏通知区域的黑猫图标，可随时调整：

- **基础动画（切换、点击）**：控制黑点与特殊光标之间的过渡以及点击回弹动画。
- **文字选择动画**：控制拖选时的起止标记与选区扫光（与基础动画相互独立，可单独开关）。
- **外观与行为**：切换小号 / 标准大小 / 大号、暂停跟随、打个滚、玩毛线球、登录时启动，或退出并恢复光标。所有偏好设置会保存到当前用户配置中。

## 系统行为与光标恢复

- 当全屏窗口客户区覆盖整块显示器时，煤球会自动隐藏并暂停，同时重新加载系统指针方案；离开全屏后自动恢复（不同游戏的独占全屏检测行为可能存在差异）。跨屏移动时，小猫会在新屏幕指针附近出现。
- 退出、暂停或关闭配套光标时，程序会调用 Windows 重新加载系统已配置的鼠标指针方案，不会覆盖保存的光标文件。另有一个轻量守护进程监听主进程退出，异常退出时自动尝试恢复光标。
- 若极端情况下光标未能恢复，按 `Win + R` 输入 `main.cpl`，在「指针」选项卡中重新选择原方案并应用即可。

## 从源码构建

常规构建**不需要 Python**（图标与光标资源已内置在 `native/` 目录中）。在包含 MSVC 与 Windows SDK 的 Visual Studio x64 开发者命令提示符中运行，或直接双击 `native\build.cmd`（脚本会尝试通过 `vswhere` 自动定位工具链）：

```cmd
native\build.cmd
native\build.cmd check
build\Coal.exe --selftest
build\Coal.exe --test-selection
```

- `native\build.cmd`：在 `build\` 下生成 `Coal.exe`。
- `native\build.cmd check`：运行单元测试，验证运动、手势、边界、光标转换、点击回弹、玩具动作与睡眠逻辑。
- `--selftest`：在隐藏窗口中检查光标资源、鼠标输入注册、绘制、暂停、动画层与守护进程（不替换系统光标）。
- `--test-selection`：在隐藏原生编辑框中验证选区几何查询。

### 源码结构

| 文件 | 说明 |
|---|---|
| `native/coal.cpp` | Win32 窗口、鼠标钩子、光标恢复、托盘菜单与主循环 |
| `native/motion.h` | 猫咪骨骼、步态、尾巴物理、手势动作、睡眠与毛线球逻辑 |
| `native/paint.h` | 局部深度缓冲、抗锯齿渲染与阴影绘制 |
| `native/effects.h` | 光标形状变形、点击回弹与文字选区装饰动效 |
| `native/selection.h` | 基于 UI Automation 的纯几何选区查询（不读取文本） |
| `native/overlay.h` | 鼠标穿透分层透明渲染层 |
| `native/check.cpp` | 动作与渲染逻辑自检测试程序 |
| `native/assets.py` | 生成 `coal.ico`、`pointer0~13.cur` 与 `coal.rc` 的可选脚本 |

## 开源许可与社区

本项目已在 [LINUX DO](https://linux.do/) 社区开源发布，感谢社区佬友的灵感与交流支持。

本项目采用 **[Coal 非商业使用许可协议](LICENSE)**：

- ✅ 允许个人学习、研究、修改、自行二次开发与非商业用途分发（需保留版权与许可声明）。
- ❌ 未经作者书面授权，**禁止用于任何直接或间接的商业用途**。

<p align="center">
  <img src="assets/Coal-Endcard.jpg" alt="煤球 Coal · 今天，和煤球去散步" width="100%" />
</p>
