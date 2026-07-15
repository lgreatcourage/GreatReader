# GreatReader

不堆功能的 Windows 桌面阅读器——更在意「看得轻、读得静」。

GreatReader 把正文拆成可在桌面飘动的「歌词式」片段：主窗口可以藏进托盘，用全局热键在任意界面里往下读；需要时再一键回到书架，继续安静地翻页。

| 项 | 说明 |
| --- | --- |
| 版本 | 1.0.0 |
| 平台 | Windows 10 / 11（64 位） |
| 技术栈 | C++17 · Qt 6.5+ · CMake 3.19+ |
| 开发者 | LGreatCourage（lgreatcourage@163.com） |

---

## 亮点

- **桌面歌词式阅读**：置顶、透明度、鼠标穿透；单行 / 双行 / 多行；全局热键切段与显隐。
- **隐藏式阅读**：关闭主窗口可挂到系统托盘，桌面歌词继续用；再次打开应用只会唤醒已有实例。
- **书库与合集**：本地书库管理、最近阅读、合集章节、进度记忆。
- **阅读体验**：页宽 / 主题 / 字体与行距可调；跳转进度（百分比、页码、搜索）；选中文字可从该处开启桌面歌词。
- **同步阅读**：从当前歌词位置回到阅读器对应页，并高亮约 3 秒。

---

## 功能一览

### 书架

- **最近阅读**、**全部书籍**、搜索书名
- **添加书籍**：单文件，或 **多文件 / 合集**
- 书籍 / 合集：**重命名**、**删除**、**移动到合集**、向合集追加章节

书库目录（导入后会复制到应用内部）：

```text
%AppData%\GreatReader\books
```

### 阅读器

- 真翻页阅读（滚轮 / 侧边点击 / 方向键与空格，需焦点在阅读区）
- **跳转进度**：按百分比、页码或关键词搜索（命中高亮约 3 秒）
- 右键：**从选中文字开始桌面歌词** / **从本页开头开始桌面歌词**
- 阅读进度自动记忆

### 桌面歌词

| 能力 | 说明 |
| --- | --- |
| 窗口 | 无边框、可拖动；始终置顶；背景透明度 |
| 交互 | 鼠标穿透；悬停显示顶栏按钮（同步阅读 / 锁 / 关闭） |
| 显示 | 单行、双行、多行（3–5）；字号、行距、文字色与背景色 |
| 联动 | 歌词翻页默认不带动阅读器；点「同步阅读」才定位回书页并高亮 |

### 全局热键（默认可改）

| 功能 | 默认快捷键 |
| --- | --- |
| 显示 / 隐藏桌面歌词 | `Ctrl+]` |
| 下一段 | `Ctrl+↓` |
| 上一段 | `Ctrl+↑` |
| 自动滚动开关 | `Ctrl+Space` |

设置页会对冲突进行检测（例如系统保留键、与其它程序抢焦点等情况）。阅读器本地翻页键与桌面歌词热键相互分离，避免「翻页」和「翻歌词」缠在一起。

### 其它

- **主题**：浅色 / 深色 / 护眼（纸张色）
- **单实例**：同一台电脑只运行一份；再次启动会前置已有窗口
- **托盘**：显示主窗口 / 退出 GreatReader

---

## 支持的书籍格式

导入对话框支持扩展名：

`*.txt` · `*.md` · `*.doc` · `*.docx` · `*.rtf` · `*.epub`

实际解析能力如下（以当前代码为准）：

| 格式 | 支持情况 |
| --- | --- |
| **TXT / MD** | 按纯文本读取（自动规范化换行），主力格式 |
| **DOCX** | 自研 ZIP + zlib 解析 `word/document.xml`，可带图 |
| **DOC** | **仅 Windows**，且需本机安装 **Microsoft Word**（经 COM 转换） |
| **HTML / HTM** | 可作为内部富文本书（导入链路中使用） |
| **RTF / EPUB** | 目前按**纯文本解码**读入，**不是**完整排版 / EPUB 引擎 |

对纯文学网文、小说 TXT，体验最好；复杂 EPUB / 带版式的办公文档请先自行转为 TXT 或 DOCX。

---

## 安装与使用（给最终用户）

### 便携版

1. 解压 `GreatReader-portable.zip` 到任意目录（例如桌面）
2. 进入文件夹，双击 `GreatReader.exe`
3. **请保持整个文件夹完整**，不要只拷贝单个 exe（旁边的 Qt / MinGW DLL、`platforms` 等缺一不可）

### 安装包

运行 `GreatReader-Setup.exe`，默认安装到：

```text
%LOCALAPPDATA%\Programs\GreatReader
```

并创建开始菜单与桌面快捷方式。卸载可使用安装目录中的 `卸载.cmd`。

### 使用提示

- Windows 可能因未签名提示「未知发布者」→ 选择仍要运行即可
- 系统主窗口后程序可能仍在托盘：右键托盘图标可再次显示或退出
- 首次使用建议先在「设置 → 桌面歌词 / 快捷键」里确认热键是否与其它软件冲突

---

## 从源码构建（给开发者）

### 环境

- Windows 10/11 x64
- [CMake](https://cmake.org/) ≥ 3.19
- [Qt](https://www.qt.io/) ≥ **6.5**（推荐 6.11 MinGW 64-bit）
- 组件：`Core` · `Widgets` · `Svg` · `Concurrent` · `Network` · `LinguistTools`
- **ZLIB**（DOCX 解压；CMake 会优先找 `ZLIB::ZLIB`，否则链接 `z`）
- 编译器：与所选 Qt 套件一致（MinGW 或 MSVC）

### 配置与编译

用 Qt Creator 打开仓库根目录的 `CMakeLists.txt`，选择 **Release** 套件构建即可。

或命令行（按本机 Qt 路径修改 `CMAKE_PREFIX_PATH`）：

```powershell
cmake -G Ninja -B build/Release `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="D:/path/to/Qt/6.x.x/mingw_64"

cmake --build build/Release
```

构建成功后，产物旁会由 CMake `POST_BUILD` 拷贝 `covers/`、`logo/`、`resources/` 等运行资源。

### 生成发布包

仓库自带脚本（在**仓库根目录**执行）：

```powershell
# 1) 依赖 windeployqt，生成便携目录 + zip
powershell -ExecutionPolicy Bypass -File .\scripts\pack-windows.ps1

# 可选：指定构建目录 / Qt bin
# .\scripts\pack-windows.ps1 -BuildDir ".\build\Desktop_Qt_6_11_0_MinGW_64_bit-Release" -QtBinDir "D:\major\qt\6.11.0\mingw_64\bin"

# 2) 再生成可双击安装的 Setup（调用系统 IExpress，无需 Inno）
powershell -ExecutionPolicy Bypass -File .\scripts\make-setup.ps1
```

| 脚本 | 作用 | 产出 |
| --- | --- | --- |
| `scripts/pack-windows.ps1` | 复制 exe + 资源，`windeployqt`，打 zip | `dist/GreatReader/` · `dist/GreatReader-portable.zip` |
| `scripts/make-setup.ps1` | 基于便携包制作安装程序 | `dist/GreatReader-Setup.exe` |
| `scripts/GreatReader.iss` | （可选）用 [Inno Setup](https://jrsoftware.org/isinfo.php) 编译安装程序 | `dist/GreatReader-Setup.exe` |

脚本默认会在这些路径中查找 Release 的 `GreatReader.exe`：

- `build/Desktop_Qt_6_11_0_MinGW_64_bit-Release`
- `build/Release`
- `out/build/release`

---

## 项目结构

```text
GreatReader/
├── main.cpp / mainwindow.*     # 入口、托盘、单实例、书库导入
├── appsettings.h               # 桌面歌词 / 阅读排版 / 快捷键
├── apptheme.*                  # 应用主题与样式
├── booktextloader.*            # 各格式加载
├── readingtypographyutils.*    # 阅读区排版
├── hotkeymanager.* / hotkeyutils.*
├── page/
│   ├── HomePage/               # 书架
│   ├── AddBookPage/            # 添加书籍
│   ├── FolderBookPage/         # 合集章节
│   ├── MyReader/               # 阅读器 + 桌面歌词
│   └── SettingsPage/           # 设置与关于
├── resources/                  # 图标、样式、资源 qrc
├── scripts/                    # Windows 打包
├── CMakeLists.txt
└── GreatReader_zh_CN.ts        # 中文翻译
```

---

## 设置项摘要

| 分组 | 可配置内容 |
| --- | --- |
| **桌面歌词** | 启用、置顶、穿透、透明度、字号、行距、显示模式、颜色、窗口位置 |
| **阅读排版** | 字体、字号、行高、段距、页面宽度（窄 / 中 / 宽）、主题模式 |
| **快捷键** | 上述四组全局热键 |
| **文件与导入** | 查看并打开应用书库目录 |
| **关于我** | 版本说明与联系方式 |

阅读进度单独保存在本机设置中（按书籍路径键），换机器不会自动带走。

---

## 路线与已知边界

当前版本有意做减法。下列能力若未单独说明，请按「未完成 / 有限支持」理解：

- EPUB / RTF **无专用解析器**
- DOC 强依赖本机 Word
- 未做数字签名；分发时可能触发 SmartScreen
- 仓库暂未附带开源许可证文件（使用或二次分发前请与作者确认）

欢迎反馈使用体验与缺陷；邮箱：`lgreatcourage@163.com`。

---

## 致谢

- 界面与逻辑基于 **Qt** 构建
- Windows 安装脚本可选用 **Inno Setup** 或系统自带 **IExpress**

---

<p align="center">
  <sub>GreatReader · 看得轻，读得静</sub>
</p>
