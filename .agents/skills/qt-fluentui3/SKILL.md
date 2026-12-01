---
name: qt-fluentui3
description: >-
  FluentUI3Style、Frameless 与 ExWidgets 现代化 WinUI 3 风格界面的标准开发指南。
  在 Qt 5.14.2 至 Qt 6.10 项目中集成 FluentUI3Style 样式引擎、配置无边框窗口与 DWM 材质、
  控制右侧面板底色（QPalette::Base、透明透视与 isCard 卡片）、使用 fluentui3styleproperties.h
  动态属性（含 IconGlyphProperty 字体图标）或调用 ExWidgets 控件库 API 时使用本技能。
---

# FluentUI3Style、Frameless 与 ExWidgets 开发指南

本指南面向基于 **FluentUI3Style** 样式引擎、**Frameless** 无边框外壳与 **ExWidgets** 控件库构建 WinUI 3 风格 Qt 桌面应用（兼容 Qt 5.14.2 ~ Qt 6.10）的开发者与 AI 助手。所有类、常量、属性与接口均对照源码与 Gallery 生产示例核准。

## 速查索引

- **工程接入与启动初始化**：见第 1 节（CMake 目标链接、`main.cpp` 启动顺序）
- **窗口外壳与侧边导航**：见第 2 节（`FluentWindowFrame`、`FluentTitleBar`、`ExWinUINavigationView`）
- **右侧面板底色、透明透视与边框规范**：见第 3 节（`QPalette::Base` vs 透明决策矩阵、两种 `StyledPanel` 架构、WinUI 3 两套边框）
- **动态属性与全局主题开关**：见第 4 节（`fluentui3styleproperties.h` 全量字典、`IconGlyphProperty`、`qApp` 属性）
- **ExWidgets 全家族控件 API**：见第 5 节（导航容器、对话框/通知/引导、拾色器、仪表盘、时间轴、多媒体与矢量图标）
- **高级技巧、页面模板与校验清单**：见第 6 ~ 8 节

---

## 1. 工程集成与启动初始化

### 1.1 CMake 目标链接

- **核心控件库**：链接 `ExWidgets::ExWidgets`（内部已导出各子目录头文件路径及 `kissfft` 依赖）。
- **样式引擎**：
  - Windows 下默认作为 Qt Style Plugin 加载（样式名 `"FluentUI3"`，需构建 `FluentUI3StylePlugin` 目标并部署到 `plugins/styles/`）。
  - 非 Windows 平台或需直接实例化样式时，链接 `FluentUI3Style`（或 `FluentUI3Style::FluentUI3Style`）。
- **无边框与 DWM 材质（可选，非 Android 桌面端）**：链接 `Frameless::Frameless`。
- **Qt 6.10+ 私有库**：源码直连样式引擎且依赖 Qt 私有头时，按需附带 `${FLUENT_QT_PRIVATE_LIBS}`。

### 1.2 `main.cpp` 标准启动顺序

全局样式属性**必须在 `setStyle` 之前设置**，Qt 5 高 DPI 开关**必须在 `QApplication` 构造之前设置**：

```cpp
int main( int argc, char* argv[] )
{
    // 1. Qt 5 高 DPI 适配（必须在 QApplication 构造前设置）
#if ( QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 ) )
    QGuiApplication::setAttribute( Qt::AA_EnableHighDpiScaling );
    QGuiApplication::setAttribute( Qt::AA_UseHighDpiPixmaps );
#    if QT_VERSION >= QT_VERSION_CHECK( 5, 14, 0 )
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough );
#    endif
#endif

    QApplication a( argc, argv );

    // 2. 优先加载本地 plugins / styles 目录，避免跨环境插件漫游
    const QString appDir = QCoreApplication::applicationDirPath();
    QApplication::addLibraryPath( appDir + QStringLiteral( "/plugins" ) );
    QApplication::addLibraryPath( appDir + QStringLiteral( "/styles" ) );

    // 3. 在 setStyle 之前配置全局样式属性
    qApp->setProperty( "secondLevelRoundingRadius", 3 );
    qApp->setProperty( "_q_scrollHint_center", false ); // false=WinUI3 下拉动画，true=居中弹出
    qApp->setProperty( "_q_themestyle", 0 );            // 0=Fluent 配色，1=Teams 配色

    // 4. 应用 FluentUI3 样式
#ifdef Q_OS_WIN
    qApp->setStyle( "FluentUI3" );
#elif defined( HAS_FLUENTUI3_STYLE_LIB )
    qApp->setStyle( new FluentUI3Style );
#endif

    // 5. 推荐字体配置（禁用 hinting 更贴近现代 WinUI 3 渲染）
    QFont font = a.font();
    font.setPixelSize( 13 );
    font.setFamily( "微软雅黑" );
    font.setHintingPreference( QFont::PreferNoHinting );
    a.setFont( font );

    MainWindow w;
    w.show();
    return a.exec();
}
```

---

## 2. 窗口架构、无边框外壳与导航布局

### 2.1 WinUI 3 沉浸式视觉层级

```text
QMainWindow（顶层宿主：可选挂载 FluentWindowFrame 实现无边框 + DWM 材质，或自绘壁纸）
 ├─ [可选无边框顶栏] FluentWindowFrame -> fluent-chrome-header (FluentTitleBar + QMenuBar)
 └─ centralwidget（透出窗口底色 / 壁纸 / DWM 材质）
     ├─ [顶层外壳] 菜单栏 / 工具栏（无底色，透出底层背景）
     │   - setAutoFillBackground(false)
     │   - setAttribute(Qt::WA_TranslucentBackground, true)
     │   - setAttribute(Qt::WA_StyledBackground, false)
     ├─ [左侧导航] ExWinUINavigationView（透出底层材质，自适应展开/紧凑图标）
     │   - 内部持有 mainNavView() 与 footerNavView() 两个 ExNavTreeWidget
     └─ [右侧主工作区] ExStackedWidget（平滑滑动切页容器）
         └─ 子页面（提供 QPalette::Base 底色：外层 QFrame::StyledPanel 或内层 QScrollArea::StyledPanel 二选一）
             └─ 内容画布（无底色，禁用 autoFillBackground 与 WA_StyledBackground）
                 └─ 二级交互卡片（isCard=true + WA_StyledBackground=true）
```

### 2.2 无边框窗口与 DWM 材质（`FluentWindowFrame` & `FluentTitleBar`）

头文件：`fluentwindowframe.h`、`fluenttitlebar.h`。

```cpp
// 1. 构造期前置设置：避免创建原生子窗口句柄导致 DWM 透明异常
setAttribute( Qt::WA_DontCreateNativeAncestors );
ui->setupUi( this );

// 2. 安装无边框外壳与自定义标题栏（自动接管拖拽与系统按钮命中测试）
m_menuBar     = new QMenuBar( this );
m_windowFrame = new FluentWindowFrame( this, this );
m_windowFrame->installChromeHeader( m_menuBar );

// 3. 配置并连接标题栏内置控件
FluentTitleBar* titleBar = m_windowFrame->titleBar();
titleBar->setThemeDark( qApp->property( "_q_colorscheme" ).toInt() == 1 );
titleBar->setPinned( false );
titleBar->setAccentColors( { QColor(), QColor( "#0078D4" ), QColor( "#8764B8" ) } ); // 无效 QColor 表示默认强调色
// 可访问子控件：themeButton()、pinButton()、minButton()、maxButton()、closeButton()、
//              searchLineEdit()、accentButtons()、currentAccentColor()、setAccentColor(color)
connect( titleBar->themeButton(), &QToolButton::clicked, this, ... );
connect( titleBar->pinButton(), &QToolButton::toggled, this, ... );
connect( titleBar, &FluentTitleBar::accentColorChanged, this, ... );
```

- **窗口材质切换**：调用 `m_windowFrame->setWindowBackdrop( key )` 或 `clearWindowBackdrop()`。
  - 支持关键字：`"dwm-blur"`、`"acrylic-material"`、`"mica"`、`"mica-alt"`、`"none"`（或空字符串）。
  - 开启非 `"none"` 材质或壁纸时，同步设置 `qApp->setProperty( "_q_widget_mode", 1 或 2 )` 并刷新样式，使 `StyledPanel` 与 `isCard` 自动进入半透明融合模式。
- **Windows 无闪烁置顶**：禁止调用 `setWindowFlag(Qt::WindowStaysOnTopHint)`（会销毁重建 HWND 导致黑屏闪烁），直接使用 Win32 API：
  ```cpp
  #ifdef Q_OS_WIN
  SetWindowPos( reinterpret_cast<HWND>( winId() ),
                topMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
  #endif
  ```

### 2.3 左侧导航（`ExWinUINavigationView` & `ExNavTreeWidget`）

头文件：`exwinuinavigationview.h`、`exnavtreewidget.h`、`exstackedwidget.h`、`exfonticon.h`。

```cpp
auto* navView = new ExWinUINavigationView( this );
navView->setSizePolicy( QSizePolicy::Minimum, QSizePolicy::Expanding );

// 1. 添加一级主菜单项（支持 SegoeIcon::Type 或图标字符串）
navView->addNavigationItem( tr( "基础控件" ), 0, SegoeIcon::Home );
navView->addNavigationItem( tr( "表格控件" ), 1, ExFontIcon::iconString( SegoeIcon::Table ) );

// 2. 添加多级折叠子菜单（通过 mainNavView() 操作内部 ExNavTreeWidget）
ExNavTreeWidget* mainTree = navView->mainNavView();
auto* groupRoot = new QTreeWidgetItem();
mainTree->configureNavigationItem( groupRoot, tr( "ExWidgets" ), 5, ExFontIcon::iconString( SegoeIcon::AllApps ) );
mainTree->addTopLevelItem( groupRoot );

auto* childItem = new QTreeWidgetItem( groupRoot );
mainTree->configureNavigationItem( childItem, tr( "轮播图" ), 6, ExFontIcon::iconString( SegoeIcon::Photo2 ) );
groupRoot->setExpanded( true );

// 3. 添加底部常驻项
navView->addFooterNavigationItem( tr( "关于" ), 8, SegoeIcon::Contact );
QTreeWidgetItem* settingsItem = navView->addFooterNavigationItem( tr( "设置" ), 9, SegoeIcon::Settings );
if ( settingsItem ) {
    // 特殊角色标记：开启设置图标在悬停/点击时的 WinUI 3 旋转动效
    settingsItem->setData( 0, Qt::UserRole + 1001, true );
}

// 4. 绑定右侧页面容器并初始化展开状态
navView->setStackedWidget( ui->stackedWidget );
navView->setNavigationExpanded( true, /*animated=*/false );
navView->clearFooterSelection();

// 5. 代码驱动切页并同步导航高亮
navView->setSelectedPageIndex( 8 );
```

---

## 3. 表面层次、底色控制与边框规范

WinUI 3 的视觉质感依赖**清晰的材质层级**（窗口底图/DWM -> 一级工作区面板 `Base` -> 二级卡片 `isCard`）。在右侧工作区（`QStackedWidget` / `ExStackedWidget` 内）正确控制底色是避免“大面积灰块”“双层边框”或“壁纸被遮挡”的关键。

### 3.1 右侧面板内 Widget 底色决策矩阵

| 期望视觉效果 | 适用场景 | 推荐实现方案 | 壁纸 / DWM 模式表现 |
| :--- | :--- | :--- | :--- |
| **`QPalette::Base` 标准面板底色**（带圆角与细边框） | 大多数展示页、表单页、设置页 | **二选一**：① 外层页继承 `QFrame` 并设 `QFrame::StyledPanel`，内层 `QScrollArea` 设 `NoFrame` 且去底色；② 外层页为普通透明 `QWidget`，内层 `QScrollArea` 设 `QFrame::StyledPanel` | 自动变透明（`_q_widget_mode >= 1` 时 `Base` Alpha 置 `0`），直接透出壁纸/DWM |
| **纯 `QPalette::Base` 底色**（无圆角、无外框） | 需直角贴边铺满的纯 `Base` 面板 | 在上述 `StyledPanel` 上追加 `setProperty(NoRoundedCorners, true)`；或普通 `QWidget` 设 `setBackgroundRole(QPalette::Base)` + `setAttribute(Qt::WA_StyledBackground, true)` | 同上，随 `Base` 自动透明 |
| **完全透明**（直接透出窗口底色 `Window` / 壁纸 / DWM） | 沉浸式仪表盘、媒体播放器背景、画布页 | 外层与 `QScrollArea` 均 `QFrame::NoFrame`；外层、`QScrollArea`、`viewport()`、`scrollAreaWidgetContents` 全部 `setAutoFillBackground(false)` 且 `setAttribute(Qt::WA_StyledBackground, false)` | 始终透明 |
| **二级微凸卡片（Card）** | 页面内的功能分组、设置条目卡片 | `widget->setProperty("isCard", true)` + `widget->setAttribute(Qt::WA_StyledBackground, true)` | 自动切换半透明卡片填充色与微描边 |
| **强制纯色 `Window` 底板** | 特殊遮罩或需要与 `Base` 区分的实体区域 | 普通 `QWidget` 设 `setBackgroundRole(QPalette::Window)` + `setAttribute(Qt::WA_StyledBackground, true)` | `_q_widget_mode >= 1` 时为 Alpha `160` 半透明 |

### 3.2 源码绘制机理

1. **一级主面板：`QFrame::StyledPanel`（`PE_Frame`）**
   - `FluentUI3Style` 在 `PE_Frame` 中使用 `option->palette.brush(QPalette::Base)` 填充背景，并绘制统一圆角边框。
   - **圆角半径**：统一读取 `secondLevelRoundingRadius`（默认 `4px`，Gallery 启动时设为 `3px`）。设置 `setProperty(NoRoundedCorners, true)` 可恢复纯直角。
   - **壁纸 / DWM 透明自动联动**：当 `qApp->property("_q_widget_mode").toInt() >= 1` 时，`PaletteManager` 会自动把 `QPalette::Base` 的 Alpha 置为 `0`（全透明）、`QPalette::Window` 的 Alpha 置为 `160`。因此，用 `QFrame::StyledPanel` 承担页面 `Base` 底色时，**普通模式呈现标准 `Base` 底色，切换壁纸或 DWM Blur 后自动变透明**，无需业务层额外写分支代码。
2. **右侧面板承担 `QPalette::Base` 的两种等价架构（二选一，严禁内外层同时设 `StyledPanel`）**
   - **架构 1（推荐手写 Page）：外层 Page 负责 `Base`，内层 `QScrollArea` 透明**
     - 外层页面继承 `QFrame` 并 `setFrameShape(QFrame::StyledPanel)`。
     - 内层 `QScrollArea` 设 `QFrame::NoFrame` + `setAutoFillBackground(false)`，`viewport()` 与内容 `QWidget` 均关闭 `autoFillBackground` 和 `WA_StyledBackground`。
   - **架构 2（推荐 `.ui` Designer 页面）：外层 `page` 透明，由内层 `QScrollArea` 自身负责 `Base`**
     - 外层 `page` 为普通透明 `QWidget`（不开启 `autoFillBackground` 与 `WA_StyledBackground`）。
     - 内层 `QScrollArea` 设 `setFrameShape(QFrame::StyledPanel)`。
     - `FluentUI3Style::polish()` 会自动为 `StyledPanel` 的 `QAbstractScrollArea` 将 `viewport()->setAutoFillBackground(false)` 并设 `WA_StyledBackground(true)`；但 Qt Designer 在 `.ui` 中生成的 `scrollAreaWidgetContents` 默认带有 `autoFillBackground(true)`，**必须在 `setupUi(this)` 后显式调用 `setAutoFillBackground(false)`**（并对 `viewport()` 保险地也设 `setAutoFillBackground(false)`）。
   - **禁忌**：若外层 Page 和内层 `QScrollArea` 同时设为 `QFrame::StyledPanel`，会出现**双层圆角边框叠加**。
3. **二级卡片容器：`isCard`（`PE_Widget`）**
   - 任意 `QWidget` / `QFrame` 设置 `setProperty("isCard", true)` + `setAttribute(Qt::WA_StyledBackground, true)`。
   - 引擎绘制固定 `4px` 圆角、`cardStrokeColorBalanced` 描边，以及 `winUI3CardBackgroundColor` 自动适配浅色/深色/壁纸半透明背景。
4. **普通 `QWidget` 的底色开关：`Qt::WA_StyledBackground`（`PE_Widget`）**
   - 普通 `QWidget` 默认不绘底（透出父控件）；一旦开启 `WA_StyledBackground(true)` 且**非** `isCard` / `QTabBar` / `QMessageBox`，只要 `palette().isBrushSet(QPalette::Active, backgroundRole())` 为真，引擎就会用 `backgroundRole()`（默认 `QPalette::Window`）实心填满矩形。
   - 中间排版容器与占位 `QWidget` **严禁开启 `WA_StyledBackground(true)`**；刻意需要无边框 `Base` 纯色底板时，配合 `setBackgroundRole(QPalette::Base)` + `setAttribute(Qt::WA_StyledBackground, true)` 即可。
5. **灰块头号元凶：`autoFillBackground(true)`**
   - 开启后 Qt 会在 `paintEvent` 前强制按 `backgroundRole()` 擦除整个矩形，直接盖住底层材质或 `StyledPanel` 圆角。所有滚动区内容容器与透明中间层必须确保 `setAutoFillBackground(false)`。

### 3.3 WinUI 3 两套边框绘制规范

`FluentUI3Style` 将控件边框统一划分为两类，圆角默认均使用 `secondLevelRoundingRadius`：

- **点击触发类边框（`drawControlBorder`）**：适用于 `QPushButton`、`QToolButton`、**不可编辑** `QComboBox`。绘制 WinUI 3 立体按钮描边（常规/悬停/按下/禁用自动过渡，默认不带输入框底线）。
- **文本输入类边框（`drawLineEditFrame`）**：适用于 `QLineEdit`、**可编辑** `QComboBox`、`QSpinBox` / `QDoubleSpinBox` / `QDateTimeEdit`、以及**可编辑**的 `QTextEdit` / `QPlainTextEdit`。在标准圆角外框底部额外绘制 `inputStrokeBottomDefault` 输入强调线，获焦时切换为强调色底线。
- **只读多行文本框自动退化**：当 `QTextEdit` 或 `QPlainTextEdit` 调用 `setReadOnly(true)` 时，`PE_Frame` 自动识别并关闭输入底线，呈现普通圆角面板边框。

### 3.4 权威编码范式

#### 范式 A：彻底“不要底色”（透明滚动区、中间容器与顶部外壳）

```cpp
// 1. 手写透明 QScrollArea（用于架构 1 或全透明页面）
scrollArea->setWidgetResizable( true );
scrollArea->setFrameShape( QFrame::NoFrame );
scrollArea->setAutoFillBackground( false );
scrollArea->viewport()->setAutoFillBackground( false );
scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );

contentWidget->setAutoFillBackground( false );
contentWidget->setAttribute( Qt::WA_StyledBackground, false );

// 2. Qt Designer .ui 中 QScrollArea 初始化后清理默认灰底（架构 2 或全透明页必做）
ui->scrollArea->viewport()->setAutoFillBackground( false );
ui->scrollAreaWidgetContents->setAutoFillBackground( false );

// 3. 菜单栏 / 工具栏透出底层材质或壁纸
m_menuBar->setAttribute( Qt::WA_TranslucentBackground, true );
m_menuBar->setAttribute( Qt::WA_StyledBackground, false );
m_menuBar->setAutoFillBackground( false );
```

#### 范式 B：规范“要底色”（主面板、卡片、纯色 `Base` 与语义色）

```cpp
// 1. 架构 1：外层 Page 作为一级 Base 面板
setFrameShape( QFrame::StyledPanel );

// 2. 架构 2：由 QScrollArea 承担一级 Base 面板（外层 page 为透明 QWidget）
scrollArea->setFrameShape( QFrame::StyledPanel );
scrollArea->viewport()->setAutoFillBackground( false );
contentWidget->setAutoFillBackground( false );
contentWidget->setAttribute( Qt::WA_StyledBackground, false );

// 3. 普通 QWidget 显式无边框 Base 底色
panel->setBackgroundRole( QPalette::Base );
panel->setAttribute( Qt::WA_StyledBackground, true );

// 4. 二级功能卡片（Card）
auto* card = new QWidget( contentWidget );
card->setProperty( "isCard", true );
card->setAttribute( Qt::WA_StyledBackground, true );

// 5. 弱化次级描述文本（使用 QPalette::Mid，自动跟随深浅主题）
QPalette descPal = descLabel->palette();
descPal.setColor( QPalette::WindowText, descPal.color( QPalette::Mid ) );
descLabel->setPalette( descPal );

// 6. 自定义悬停/按下微交互底色（复用 FluentUI3Colors）
#include "fluentui3colors.h"
const bool isDark    = palette().color( QPalette::Window ).lightness() < 128;
const QColor hoverBg = WINUI3Colors[ isDark ? 1 : 0 ][ subtleHighlightColor ];
const QColor pressBg = WINUI3Colors[ isDark ? 1 : 0 ][ subtlePressedColor ];
```

---

## 4. FluentUI3Style 动态属性与全局开关全表

引入 `#include "fluentui3styleproperties.h"`，优先使用常量与枚举，避免硬编码字符串。

### 4.1 控件级动态属性字典

| 头文件常量 (`fluentui3styleproperties.h`) | 属性名字符串 | 适用控件 | 有效值 / 枚举 | 效果与规则说明 |
| :--- | :--- | :--- | :--- | :--- |
| `IconGlyphProperty` | `"iconGlyph"` | `QPushButton` / `QToolButton` | `QChar`（如 `ExFontIcon::iconChar(SegoeIcon::Settings)` 或 `QChar(0xE713)`） | 用内置 `Segoe Fluent Icons` 矢量绘制按钮图标。**`QIcon` 优先**（仅当 `icon().isNull()` 时生效）；尺寸复用 `setIconSize()`（未设默认 `qMax(16, PM_SmallIconSize)`，字号下限 `12px`）；颜色自动跟随深浅主题、`accent`、`checked` 与禁用状态；`QToolButton` 即使保留文本也正确按 `toolButtonStyle()` 绘制。 |
| `ButtonAccentStyleProperty` | `"accent"` | `QPushButton` / `QToolButton` | `true` | 强调色主按钮（高对比度反色文字/图标）。**注意：切勿写成 `"isAccent"`**。 |
| `ButtonShapeProperty` | `"buttonShape"` | `QPushButton` / `QToolButton` | `ButtonShapeCapsule` (`"capsule"`)<br>`ButtonShapeCircle` (`"circle"`) | 胶囊型或正圆形按钮轮廓。 |
| *(通用约定属性)* | `"isCard"` | `QWidget` / `QFrame` | `true` | 需配合 `WA_StyledBackground(true)`，绘制 4px 圆角、微描边与自适应主题/壁纸背景的二级卡片。 |
| `SwitchStyleProperty` | `"isSwitchButton"` | `QCheckBox` | `true` | 将复选框绘制为带滑块与过渡动画的 WinUI 3 ToggleSwitch。 |
| `NavigationViewStyleProperty` | `"navigationViewIndicator"` | `QTreeWidget` / `QTreeView` | `true` | 激活左侧导航树选中时的竖向胶囊指示器与滑动动画。 |
| *(导航辅助属性)* | `"navigationIconMode"` | `QTreeWidget` / `QTreeView` | `bool` | 导航树折叠为纯图标紧凑模式时隐藏分支展开箭头（`ExWinUINavigationView` / `ExNavTreeWidget` 内部维护）。 |
| *(视图辅助属性)* | `"ItemHeight"` | `QTreeView` / `QTreeWidget` | `int`（如 `32`、`34`） | 自定义树形控件单行高度（像素）。 |
| `ProgressBarStyleProperty` | `"progressBarStyle"` | `QProgressBar` | `ProgressBarThin` (0)<br>`ProgressBarThick` (1)<br>`ProgressBarRing` (2) | 切换细线进度条、粗条进度条或圆环进度环。 |
| `ProgressBarThicknessProperty` | `"progressBarThickness"` | `QProgressBar` | `qreal`（默认 `6`） | 仅 `ProgressBarRing` 生效，控制圆环线条宽度（px）。 |
| `ProgressBarRingIndeterminateDurationProperty` | `"progressBarRingIndeterminateDuration"` | `QProgressBar` | `int`（默认 `800`） | 圆环不确定进度（`setRange(0, 0)`）旋转一圈耗时（ms）。 |
| `TabBarStyleProperty` | `"tabBarStyle"` | `QTabBar` | `TabBarStyle` 枚举：<br>`Capsule`(1), `Pivot_Grow`(2), `Pivot_Slide`(3), `Pivot_Stretch`(4), `PillTabs`(5), `Segmented_Slide`(6), `Segmented_Fade`(7), `Navigation`(8), `Segmented_WinUI3`(9) | 切换 TabBar 视觉风格；`Segmented_*` 须配合 `WA_StyledBackground(true)` 与 `setDrawBase(false)`。 |
| `SegmentedSemiRoundProperty` | `"segmentedSemiRound"` | `QTabBar` | `true` / `false` | `Segmented_Slide` / `Segmented_Fade` 下开启半圆胶囊外观。 |
| `SegmentedBackgroundColorProperty`<br>`SegmentedBackgroundColorDarkProperty` | `"segmentedBackgroundColor"`<br>`"segmentedBackgroundColorDark"` | `QTabBar` | `QColor` | 分段控件轨道浅色/暗色背景（同理支持 `SegmentedSelectedColor*`、`SegmentedHoverColor*`、`SegmentedPressedColor*`）。 |
| *(Tab 文本对齐)* | `"TextAlign"` | `QTabBar` | `static_cast<int>(Qt::AlignVCenter \| Qt::AlignLeft)` | 垂直 `Navigation` 或左对齐标签文本对齐方式（引擎内部按 `property("TextAlign").toString().toInt()` 解析，传 `int` 或十进制数字字符串均可）。 |
| `SliderValueTipProperty` | `"showValueTip"` | `QSlider` / `ExRangeSlider` | `true` | 拖拽手柄时在上方显示当前数值气泡。 |
| *(气泡数值格式化)* | `"scale"` / `"precision"` | `QSlider` | `double` / `int` | 气泡显示 `value / scale` 并保留 `precision` 位小数（未设 `precision` 默认 `2`）。 |
| `DialStyleProperty` | `"dialStyle"` | `QDial` | `DialDots` (1), `DialRing` (2), `DialThumb` (3) | 旋钮刻度与样式。 |
| `DialDrawValueProperty` | `"dialDrawValue"` | `QDial` | `true` / `false` | 是否在 `QDial` 中心绘制当前数值。 |
| *(枚举属性)* | `"spinBoxButtonLayout"` | `QSpinBox` / `QDoubleSpinBox` | `SpinBoxButtonLayout`：<br>`ArrowsHorizontalRight`, `ArrowsVertical`, `ArrowsHorizontalSides`, `PlusMinusHorizontalSides` | 控制加减按钮排布方式。 |
| `NoRoundedCorners` | `"noRoundedCorners"` | `QWidget` / `QFrame` | `true` | 禁用 Style 默认圆角，恢复纯直角绘制。 |
| `ComboBoxPopupDropDownAnimationEnabledProperty` | `"comboBoxPopupDropDownAnimationEnabled"` | `qApp` 或 `QComboBox` | `true` / `false` | 控制普通 `QComboBox` 下拉弹窗动画；`qApp` 为总开关，单控件可局部关闭（`ExComboBox` 不受控制）。 |
| `MenuPopupAnimationEnabledProperty` | `"menuPopupAnimationEnabled"` | `qApp` 或 `QMenu` | `true` / `false` | 控制 `QMenu` 弹出过渡动效开关（规则同上）。 |

> [!NOTE]
> `fluentui3styleproperties.h` 中另有布局共享常量：`FlyoutShadowBorderWidth` (`6`)、`FlyoutPopupOffset` (`3`)、`ComboBoxControlFrameHorizontalInset` (`2`)、`MenuBarItemHorizontalInset` (`5`)；以及内部运行时挂接属性 `SliderValueTipHooksProperty`、`SliderValueTipLabelProperty`（由样式引擎内部管理，业务代码无需手设）。

### 4.2 应用级全局主题与配色动态属性（`qApp`）

| `qApp` 属性名 | 类型与有效值 | 作用说明 |
| :--- | :--- | :--- |
| `"_q_colorscheme"` | `int`: `0` = Light，`1` = Dark | 强制浅色或深色主题；未设置时自动跟随系统配色方案。 |
| `"_q_themestyle"` | `int`: `0` = Fluent，`1` = Teams | 切换整体调色板配色策略（`PaletteManager`）。 |
| `"_q_widget_mode"` | `int`: `0` = 实心普通，`1` = 图片壁纸半透明，`2` = DWM Blur 材质 | `>= 1` 时自动将 `QPalette::Base` Alpha 置 `0`、`QPalette::Window` 置 `160`，并使 `isCard` 切换为半透明表面。 |
| `"_q_accent_color"` | `QColor` 或 `QVariant()` | 覆盖全局强调色（Qt 6.6+ 同步驱动 `QPalette::Accent` 与 `Highlight`）；传入无效 `QVariant()` 恢复默认。 |
| `"_q_scrollHint_center"` | `bool` | `true` 时 `QComboBox` 居中弹出且禁用下拉动画；默认 `false`。 |
| `"secondLevelRoundingRadius"` | `int`（默认 `4`，Gallery 为 `3`） | 按钮、输入框、`PE_Frame` 面板与二级控件统一圆角半径（px）。 |
| `"selectedMenuItemBackground"` | `QString`（如 `"#200078D4"`） | 可选覆盖菜单选中项高亮背景色。 |

> [!IMPORTANT]
> 运行时修改 `_q_colorscheme`、`_q_themestyle`、`_q_widget_mode` 或 `_q_accent_color` 后，必须重新触发样式刷新（`qApp->setStyle("FluentUI3")` 或 `qApp->setStyle(new FluentUI3Style)`）以重建全局调色板并重绘控件；持有位图 `QIcon` 或自定义绘色的页面需在 `changeEvent(QEvent::PaletteChange / ApplicationPaletteChange)` 中同步刷新。

### 4.3 `TabBarStyle` 组合配置实战

```cpp
// 1. Segmented_WinUI3 / Segmented_Slide 分段控件（必须开启 WA_StyledBackground + setDrawBase(false)）
auto* segBar = new QTabBar( parent );
segBar->setAttribute( Qt::WA_StyledBackground, true );
segBar->setDrawBase( false );
segBar->setExpanding( false );
segBar->setProperty( TabBarStyleProperty, Segmented_WinUI3 ); // 或 Segmented_Slide + SegmentedSemiRoundProperty
segBar->addTab( tr( "无" ) );
segBar->addTab( tr( "图片" ) );

// 2. ExTabWidget 配合 Pivot_Slide 作为卡片内分栏
auto* tabs = new ExTabWidget( card );
tabs->tabBar()->setProperty( TabBarStyleProperty, TabBarStyle::Pivot_Slide );
tabs->setStyleSheet( QStringLiteral( "QTabWidget::pane{border:none;}" ) ); // 仅剥离 pane 外框线

// 3. 左侧垂直 Navigation 风格 ExTabWidget
auto* navTabs = new ExTabWidget( parent );
navTabs->setTabPosition( QTabWidget::West );
navTabs->setVerticalMode( true );
navTabs->setSpeed( 220 );
navTabs->setAnimation( QEasingCurve::OutCubic );
navTabs->tabBar()->setShape( QTabBar::RoundedWest );
navTabs->tabBar()->setDrawBase( false );
navTabs->tabBar()->setExpanding( false );
navTabs->tabBar()->setProperty( "TextAlign", static_cast<int>( Qt::AlignVCenter | Qt::AlignLeft ) );
navTabs->tabBar()->setProperty( TabBarStyleProperty, Navigation );
```

---

## 5. ExWidgets 全家族控件 API 手册

以下所有类、枚举、属性与信号均经对应头文件逐一核对。

### 5.1 导航、布局与基础增强控件

#### `ExStackedWidget`（平滑滑动翻页容器，`exstackedwidget.h`）
```cpp
#include <exstackedwidget.h>

auto* stack = new ExStackedWidget( this );
stack->setVerticalMode( true );                     // WinUI 3 推荐垂直滑动切页
stack->setAnimation( QEasingCurve::Type::InOutSine );
stack->setSpeed( 300 );
stack->setCurrentIndex( 0 );
```

#### `ExTabWidget`（带平滑过渡动画的标签页容器，`extabwidget.h`）
- 继承 `QTabWidget`，提供页面切换滑动过渡动画：
  - `setVerticalMode(bool)` / `verticalMode()`（默认 `false` 水平滑动；垂直 `West`/`East` 导航设为 `true`）
  - `setSpeed(int duration)` / `speed()`（默认 `250` ms）
  - `setAnimation(QEasingCurve::Type)` / `animation()`（默认 `QEasingCurve::OutCubic`）

#### `ExExpander`（折叠面板，`exexpander.h`）
> [!NOTE]
> 使用 `setHeader()` / `setHeaderWidget()` 与 `addContentWidget()`（可追加多个独立内容面板），**没有** `setHeaderText()` 或 `setContentWidget()`。

```cpp
#include <exexpander.h>

auto* expander = new ExExpander( parent );
expander->setHeader( tr( "高级设置" ) );                  // 纯文本标题，或使用 setHeaderWidget(customHeader)
expander->addContentWidget( new QCheckBox( tr( "启用自动保存" ) ) );
expander->addContentWidget( customPanelWidget );
expander->setExpandDirection( ExExpander::Down );         // 可选 ExExpander::Up
expander->setAnimationEnabled( true );
expander->setAnimationDuration( 167 );
expander->setExpanded( false );
// 信号：expanding()、collapsed()、expansionFinished(bool expanded)、expandedChanged(bool)
```

#### `ExCarousel`（轮播图，`excarousel.h`）
```cpp
#include <excarousel.h>

auto* carousel = new ExCarousel( parent );
carousel->setFixedHeight( 280 );
carousel->setBorderRadius( 6.0 );
carousel->addImage( QStringLiteral( ":/images/cliff.jpg" ), tr( "Cliff" ), tr( "海岸峭壁" ) );
carousel->addPixmap( pixmap, tr( "标题" ), tr( "副标题" ) ); // 传 QPixmap 须用 addPixmap()
carousel->addSlide( customWidget );                       // 支持任意自定义 QWidget
carousel->setAutoPlay( true );                            // 注意驼峰大小写 setAutoPlay
carousel->setInterval( 3500 );
carousel->setAnimationDuration( 600 );
carousel->setWrap( true );
carousel->setShowIndicators( true );
carousel->setShowNavigationButtons( true );
carousel->setNavigationButtonTrigger( ExCarousel::OnHover ); // 或 ExCarousel::AlwaysVisible
connect( carousel, &ExCarousel::currentIndexChanged, this, [ carousel ]( int idx ) { ... } );
```

#### `ExBreadcrumbBar`（面包屑导航，`exbreadcrumbbar.h`）
```cpp
#include <exbreadcrumbbar.h>

auto* breadcrumb = new ExBreadcrumbBar( parent );
breadcrumb->setItems( { tr( "主页" ), tr( "项目" ), tr( "设置" ) } ); // QStringList 用 setItems；QVariantList 用 setItemsSource
connect( breadcrumb, &ExBreadcrumbBar::itemClicked, this,
         [ breadcrumb ]( int index, const QVariant& item ) {
             // 点击不会自动截断路径，需由业务方截断维护
             breadcrumb->setItemsSource( breadcrumb->itemsSource().mid( 0, index + 1 ) );
         } );
```

#### `ExComboBox`、`ExRangeSlider`、`ExBorderBeam` / `ExBorderBeamButton`
- **`ExComboBox`**（`excombobox.h`）：内置滑出裁剪弹出动画的 `QComboBox`，不受 `ComboBoxPopupDropDownAnimationEnabledProperty` 控制；推荐配合 `combo->setView(new QListView(combo))`。
- **`ExRangeSlider`**（`exrangeslider.h`）：双滑块范围选择控件：
  ```cpp
  auto* range = new ExRangeSlider( Qt::Horizontal, parent );
  range->setProperty( SliderValueTipProperty, true );
  range->setRange( 0, 100 );
  range->setValues( 20, 80 );
  range->setTickPosition( true );
  range->setTickInterval( 10 );
  connect( range, &ExRangeSlider::valuesChanged, this, []( int lower, int upper ) { ... } );
  ```
- **`ExBorderBeam` / `ExBorderBeamButton`**（`exborderbeam.h`、`exborderbeambutton.h`）：沿圆角周长巡游渐变光束容器（继承 `QFrame`）与光束按钮（继承 `QPushButton`）。
  - 常用属性：`setBeamLength(60.0)`、`setBeamWidth(2.0)`、`setCornerRadius(8.0)`、`setBeamCount(1)`、`setAnimationDuration(6000)`、`setDirection(Clockwise / CounterClockwise)`、`setAnimationEnabled(true)`、`setThemeMode(AutoTheme / LightTheme / DarkTheme)`。
  - `startColor`/`endColor`/`backgroundColor`/`borderColor` 留空（无效 `QColor()`）时自动跟随当前调色板强调色与主题；也可通过 `setLightTheme(ThemeConfig)` / `setDarkTheme(ThemeConfig)` 分别定制。

### 5.2 对话框、通知与引导家族

#### `ExContentDialog`（WinUI 3 三按钮模态对话框，`excontentdialog.h`）
```cpp
#include <excontentdialog.h>

ExContentDialog dlg( window() );
dlg.setTitle( tr( "永久删除文件？" ) );
dlg.setContent( tr( "删除后将无法恢复，确定要继续吗？" ) ); // 或 dlg.setContentWidget(customWidget)
dlg.setPrimaryButtonText( tr( "删除" ) );
dlg.setSecondaryButtonText( tr( "移入回收站" ) );
dlg.setCloseButtonText( tr( "取消" ) );
dlg.setDefaultButton( ExContentDialog::CloseBtn );        // PrimaryBtn / SecondaryBtn / CloseBtn
if ( dlg.showDialog() == ExContentDialog::Primary ) {
    // 处理主按钮确认
}
```

#### `ExMessageBox`（WinUI 3 样式消息框，`exmessagebox.h`）
- 静态便捷调用：`ExMessageBox::information(...)`、`warning(...)`、`critical(...)`、`question(...)`。
- 进阶用法：支持 `setInformativeText(...)`、`setCheckBox(...)`、`setContentWidget(customWidget)` 嵌入输入框等自定义内容。

#### `ExInfoBar` 与 `ExInfoBarHost`（页面内 & 窗口级悬浮通知，`exinfobar.h`、`exinfobarhost.h`）
```cpp
// 1. 页面内嵌通知条
auto* bar = new ExInfoBar( parent );
bar->setSeverity( ExInfoBar::Warning ); // Informational / Success / Warning / Error
bar->setTitle( tr( "警告" ) );
bar->setMessage( tr( "网络连接不稳定。" ) );
bar->setActionButtonText( tr( "重试" ) );
bar->setOpen( true );

// 2. 窗口级悬浮堆叠通知（主窗口构造中先绑定默认宿主目标）
ExInfoBarHost::setDefaultTarget( this );
ExInfoBarHost::defaultHost()->showInfoBar(
    ExInfoBar::Success, tr( "已保存" ), tr( "配置已更新。" ), ExInfoBarHost::TopRight, 4500 );
// 独立宿主：new ExInfoBarHost( window(), this )
```

#### `ExTeachingTip` 与 `ExTour`（引导气泡与聚光灯向导，`exteachingtip.h`、`extour.h`）
```cpp
// 1. ExTeachingTip：非模态带小尾巴浮层（用 new 创建，不加入布局）
auto* tip = new ExTeachingTip( this );
tip->setTitle( tr( "快捷配置" ) );
tip->setSubtitle( tr( "点击外部或按 Esc 关闭。" ) );
tip->setPreferredPlacement( ExTeachingTip::Bottom );
tip->setIsLightDismissEnabled( true );
tip->setActionButtonContent( tr( "知道了" ) );
connect( tip, &ExTeachingTip::actionButtonClick, tip, &ExTeachingTip::dismiss );
tip->showAt( targetButton ); // 传 nullptr 可显示无目标居中提示

// 2. ExTour：全屏聚光灯镂空漫游向导
auto* tour = new ExTour( this );
tour->addStep( themeButton, tr( "切换主题" ), tr( "支持浅色与深色模式。" ), ExTourStep::Bottom );
tour->addStep( navTarget, tr( "折叠导航" ), tr( "切换紧凑图标与展开文本。" ), ExTourStep::Bottom );
tour->start( 0 );
// 页面隐藏或重建锚点前应调用：if ( tour->isRunning() ) tour->exit();
```

### 5.3 颜色选择器家族

- **`ExColorPickerButton`**（`excolorpickerbutton.h`）：带 Flyout 飞层的拾色按钮：
  ```cpp
  auto* colorBtn = new ExColorPickerButton( parent );
  colorBtn->setSelectedColor( QColor( "#0078D4" ) ); // 注意：方法是 setSelectedColor
  connect( colorBtn, &ExColorPickerButton::selectedColorChanged, this, []( const QColor& c ) { ... } );
  ```
- **`ExColorPicker`**（`excolorpicker.h`）：内嵌拾色器，使用 `setColor()` / `colorChanged`，支持 `setColorSpectrumShape(ExColorPicker::Box / Ring)`、`setAlphaEnabled(bool)`、`setColorPaletteVisible(bool)`。
- **`ExColorPickerDialog`**（`excolorpickerdialog.h`）：带确认/取消按钮的对话框，实时预览发 `colorChanged`，确认发 `colorSelected`，取消自动还原打开前颜色。
- **`ColorGradientSlider`**（`colorgradientslider.h`）：继承 `QSlider`，通过 `setImageBuilder(std::function<QImage(QSize)>)` 动态生成圆角渐变轨道图像（手柄保持原生风格绘制）。

### 5.4 仪表盘、进度环与计时器家族

- **`ExProgressRing`**（`exprogressring.h`）：继承 `QProgressBar`，默认启用 `ProgressBarRing`。支持 `setTitle()`、`setTitleFont()`、`setValueFont()`、`setTitleColor()`、`setValueColor()`、`setTextSpacing()`、`setCenterWidget(QWidget*)` / `takeCenterWidget()`；不确定态使用 `setRange(0, 0)`。
- **`ExMultiProgressRing`**（`exmultiprogressring.h`）：多层同心环，支持 `setRange(min, max)`、`addItem(label, value, color)`、`setRingWidth()`、`setRingSpacing()`、`setTrackVisible()`、`setDetailsVisible()`、`setValueBadgeVisible()`、`setValueSuffix()`、`setValueDecimals()`、`setValueAnimationDuration()`。
- **`ExLiquidGauge`**（`exliquidgauge.h`）：水波进度球（继承 `QProgressBar`），支持 `setShape(CircleShape / RectShape / PinShape / TriangleShape)`、`setWaveAmplitude()`、`setWaveCount()`、`setWaveAnimationDuration()`、`setSecondaryWaveOpacity()`、`setOutlineWidth()`、`setOutlineDistance()`、`setWaveColor()`、`setSubmergedTextColor()`。
- **`ExRadialGauge` & `ExMultiRadialGauge`**（`exradialgauge.h`、`exmultiradialgauge.h`）：
  - `ExRadialGauge`（继承 `QDial`）：支持 `setScaleMode(TrackScale / ProgressScale / RangeScale)`、`addRange(from, to, color)`、`setNeedleStyle(NoNeedle / LineNeedle / TriangleNeedle)`、`setValuePosition(CenterValue / BottomValue)`、`setProgressGradientEnabled()`、`setSweepAreaVisible()`、`setInteractive()`、`setTitle()`、`setUnit()`。
  - `ExMultiRadialGauge`：多数据项同心/重叠指针仪表盘，通过 `ExMultiRadialGaugeItem`（支持 `label`、`value`、`color`、`titleOffset`、`detailOffset`）配置。
- **`ExTimerDial`**（`extimerdial.h`）：倒计时圆环表盘（继承 `QProgressBar`），提供 `setTime(remainingMs, totalMs, running)`、`setRemainingMilliseconds()`、`setTotalMilliseconds()`、`setRunning()`、`setFinishTimeVisible()`。

### 5.5 时间轴、多媒体与矢量图标

- **`ExTimeline` & `ExTimelineEvent`**（`extimeline.h`）：继承 `QListView`，支持 `setOrientation(Qt::Vertical / Qt::Horizontal)`、`setLayoutMode(ContentOnRight / ContentOnLeft / Alternating / AlternatingReverse)`、`setReverse(bool)`、`setTimestampFormat()`、`setAnimationEnabled()`。通过 `addEvent(timestamp, title, desc, ExTimelineEvent::Normal / Completed / Current / Pending / Warning / Error)` 添加节点；节点支持 `setTimeText()`、`setIcon(SegoeIcon::Type)`、`setColor()`、`setPlacement()`。
- **`ExAudioLevelMeter`**（`exaudiolevelmeter.h`）：1~8 声道只读电平表，支持 `setRange(minDb, maxDb)`、`setLevel(dB)`、`setStereoLevels(l, r)`、`setLevels(QVector<qreal>)`、`setLinearLevel()` / `setLinearLevels()`、`setColorMode(SingleColor / ThresholdColors / GradientColors)`、`setScalePosition()`、`resetPeaks()`、`clear()`。上述电平写入槽可从普通工作线程安全调用（硬实时回调除外）。
- **`ExSpectrumWidget`**（`exspectrumwidget.h`）：2048 点 FFT + 物理动力学实时频谱控件。直接通过 `pushAudioData(pcmData [, channels])` 或槽 `setAudioData(pcmData)` 推送 16-bit PCM 数据（内部线程安全）；支持 `setSampleRate()`、`setChannelCount()`、`setBarCount()`、`setReflectionEnabled()`、`setPeakCapEnabled()`、`setRainbowEnabled()`、`setAccentColor()`、`setGravity()`。
- **`ExLyricsWidget`**（`exlyricswidget.h`）：纯 QPainter 平滑滚动歌词与卡拉 OK 扫光控件。
  - 方法：`setLyrics(lrcText)`、`setLyricsLines(QList<ExLyricLine>)`、`setCurrentPositionMs(ms)`、`setStatusMessage(msg)`、`scrollToLine(index, animated)`、`clear()`。
  - 属性：`setViewMode(ExLyricsWidget::ViewMode::MultiLine / SingleLine)`、`setHighlightColor()`、`setFontSizeLevel(0~3)`、`setAutoScroll()`、`setScrollDurationMs()`、`setKaraokeProgress()`。
  - 信号：`currentLineChanged(index, text, timeMs)`、`lineClicked(index, timeMs, text)`、`userScrollingChanged(isScrolling)`。
- **`ExFontIcon`**（`exfonticon.h`）：内置 1400+ 项 `Segoe Fluent Icons` 枚举（`SegoeIcon::Type` / `SegoeIcon::Icon`），严禁硬编码魔法字码：
  ```cpp
  #include <exfonticon.h>
  #include "fluentui3styleproperties.h"

  // 方式 1（QPushButton / QToolButton 首选）：通过 IconGlyphProperty 由样式引擎直接矢量绘制
  // 优势：支持纯图标与图文混排、高分屏锐利、自动跟随主题/accent/checked/禁用变色、无需切主题重建 QIcon
  auto* settingBtn = new QToolButton( parent );
  settingBtn->setText( tr( "设置" ) );
  settingBtn->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
  settingBtn->setIconSize( QSize( 16, 16 ) );
  settingBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Settings ) );

  // 方式 2（需要 QIcon 的场景：QAction / QTabBar / QLineEdit::addAction / QTreeWidgetItem）
  QIcon icon = EXFONTICON->getIcon( SegoeIcon::Folder, /*pixelSize=*/20 );

  // 方式 3（非按钮文本载体，如 QLabel 图标列）：直接设置字体与字符
  iconLabel->setFont( ExFontIcon::iconFont( 22 ) );
  iconLabel->setText( ExFontIcon::iconString( SegoeIcon::Color ) );
  ```

---

## 6. 高级实战技巧

### 6.1 设置项卡片与折叠设置组

- **常规设置项**：采用“左侧 36px 图标列（`ExFontIcon::iconFont(22)`）+ 中间垂直主标题（15px）与 `QPalette::Mid` 弱化副标题 + 右侧交互控件（`ExComboBox` / Switch `QCheckBox` / `QToolButton`）”的 `isCard=true` 容器，最小高度 `72px`。
- **含展开子面板的复杂设置项**：使用 `ExExpander`，将上述左中右结构（**不加 `isCard`**）通过 `setHeaderWidget()` 注入，再把子控件通过 `addContentWidget()` 放入折叠区。

### 6.2 `QSlider` 浮动气泡小数缩放

```cpp
slider->setRange( 0, 100 );
slider->setProperty( SliderValueTipProperty, true );
slider->setProperty( "scale", 100 );   // 气泡将整数值除以 scale
slider->setProperty( "precision", 2 ); // 保留 2 位小数（如 25 -> "0.25"）
```

### 6.3 单控件专属强调色（Qt 5 / Qt 6 兼容）

```cpp
void setWidgetAccentColor( QWidget* widget, const QColor& color )
{
    QPalette p = widget->palette();
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    p.setColor( QPalette::Active, QPalette::Accent, color );
    p.setColor( QPalette::Inactive, QPalette::Accent, color );
#else
    p.setColor( QPalette::Active, QPalette::Highlight, color );
    p.setColor( QPalette::Inactive, QPalette::Highlight, color );
#endif
    widget->setPalette( p );
}
```

### 6.4 现代搜索输入框标准范式

```cpp
auto* searchEdit = new QLineEdit( parent );
searchEdit->setPlaceholderText( tr( "搜索..." ) );
searchEdit->setClearButtonEnabled( true );
searchEdit->addAction( EXFONTICON->getIcon( SegoeIcon::Search, 16 ), QLineEdit::TrailingPosition );
```

### 6.5 表格、树形列表与日历标准配置

- **表格（`QTableWidget` / `QTableView`）**：
  ```cpp
  table->verticalHeader()->setVisible( false );
  table->verticalHeader()->setDefaultSectionSize( 50 );
  table->horizontalHeader()->setFixedHeight( 50 );
  table->horizontalHeader()->setStretchLastSection( true );
  table->setSelectionBehavior( QAbstractItemView::SelectRows );
  table->setAlternatingRowColors( true );
  table->setShowGrid( false );
  ```
- **树形列表（`QTreeWidget` / `QTreeView`）**：
  ```cpp
  treeWidget->setProperty( "ItemHeight", 32 );
  treeWidget->setIndentation( 20 );
  ```
- **日历（`QCalendarWidget`）**：
  ```cpp
  calendar->setGridVisible( false );
  calendar->setVerticalHeaderFormat( QCalendarWidget::NoVerticalHeader );
  ```

### 6.6 冷启动懒加载与生命周期管理

- **按需懒加载**：重型页面（系统扫描、媒体引擎、图表监控）不在主窗口构造时同步创建，改在 `QStackedWidget::currentChanged` 首次切入时构造，或用 `QTimer::singleShot` 在首帧显示后空闲预热。
- **采样与浮层退场**：
  - 后台采样页面在 `showEvent` 启动采集、`hideEvent` 停止定时器，避免切走后空耗 CPU。
  - 含 `ExTeachingTip` / `ExTour` 的页面在 `hideEvent` 中显式调用 `dismiss()` / `exit()`。
- **动态主题响应**：重写 `changeEvent(QEvent* event)` 监听 `QEvent::PaletteChange` 与 `QEvent::ApplicationPaletteChange`，及时刷新自绘色值与位图 `QIcon`（使用 `IconGlyphProperty` 的按钮无需手动刷新）。

---

## 7. 标准 Page 页面脚手架模板

新增功能展示或设置页面时，可直接套用下方**架构 1**（外层 `QFrame::StyledPanel` 承担 `QPalette::Base` 底色，壁纸/DWM 模式自动透明）模板。若需**全透明页面**，只需将外层改为 `QFrame::NoFrame` 并关闭自身 `autoFillBackground` 与 `WA_StyledBackground`。

### 7.1 头文件（`pagedemo.h`）

```cpp
#pragma once

#include <QFrame>

class PageDemo : public QFrame
{
    Q_OBJECT

public:
    explicit PageDemo( QWidget* parent = nullptr );
    ~PageDemo() override = default;
};
```

### 7.2 源文件（`pagedemo.cpp`）

```cpp
#include "pagedemo.h"

#include "fluentui3styleproperties.h"

#include <exfonticon.h>

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
QWidget* makeCard( QWidget* parent )
{
    auto* card = new QWidget( parent );
    card->setProperty( "isCard", true );
    card->setAttribute( Qt::WA_StyledBackground, true );
    return card;
}

QLabel* makeSectionTitle( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    QFont font  = label->font();
    font.setBold( true );
    font.setPixelSize( 14 );
    label->setFont( font );
    return label;
}
} // namespace

PageDemo::PageDemo( QWidget* parent )
    : QFrame( parent )
{
    // 1. 一级内容面板：自动获得 QPalette::Base 底色与 secondLevelRoundingRadius 圆角，
    //    并在 _q_widget_mode >= 1（壁纸/DWM）时自动透明透出底层材质
    setFrameShape( QFrame::StyledPanel );

    auto* rootLayout = new QVBoxLayout( this );
    rootLayout->setContentsMargins( 0, 0, 0, 0 );

    // 2. 滚动视口：设 NoFrame 并剥离底色，避免与外层形成双层边框或灰块
    auto* scrollArea = new QScrollArea( this );
    scrollArea->setWidgetResizable( true );
    scrollArea->setFrameShape( QFrame::NoFrame );
    scrollArea->setAutoFillBackground( false );
    scrollArea->viewport()->setAutoFillBackground( false );
    scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    rootLayout->addWidget( scrollArea );

    // 3. 内容画布：禁用自动填充与样式自绘
    auto* content = new QWidget( scrollArea );
    content->setAutoFillBackground( false );
    content->setAttribute( Qt::WA_StyledBackground, false );
    scrollArea->setWidget( content );

    auto* mainLayout = new QVBoxLayout( content );
    mainLayout->setContentsMargins( 24, 24, 24, 24 );
    mainLayout->setSpacing( 16 );

    // 4. 页面标题与弱化描述
    auto* title     = new QLabel( tr( "功能模块标题" ), content );
    QFont titleFont = title->font();
    titleFont.setPointSize( 16 );
    titleFont.setBold( true );
    title->setFont( titleFont );
    mainLayout->addWidget( title );

    auto* desc       = new QLabel( tr( "这里是对该功能页面的详细说明与操作指引。" ), content );
    QPalette descPal = desc->palette();
    descPal.setColor( QPalette::WindowText, descPal.color( QPalette::Mid ) );
    desc->setPalette( descPal );
    desc->setWordWrap( true );
    mainLayout->addWidget( desc );

    // 5. 二级交互卡片（Card）
    auto* card       = makeCard( content );
    auto* cardLayout = new QVBoxLayout( card );
    cardLayout->setContentsMargins( 16, 16, 16, 16 );
    cardLayout->setSpacing( 12 );

    cardLayout->addWidget( makeSectionTitle( tr( "操作选项" ), card ) );

    auto* btnRow     = new QHBoxLayout;
    auto* primaryBtn = new QPushButton( tr( "保存更改" ), card );
    primaryBtn->setProperty( ButtonAccentStyleProperty, true );
    primaryBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Save ) );

    auto* iconToolBtn = new QToolButton( card );
    iconToolBtn->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
    iconToolBtn->setText( tr( "刷新" ) );
    iconToolBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Refresh ) );

    btnRow->addWidget( primaryBtn );
    btnRow->addWidget( iconToolBtn );
    btnRow->addStretch();
    cardLayout->addLayout( btnRow );

    mainLayout->addWidget( card );
    mainLayout->addStretch( 1 );
}
```

---

## 8. 开发校验与避坑清单

- [ ] **杜绝用 QSS 覆盖控件底色与边框**：严禁对页面或卡片写 `background-color: white; border: 1px solid gray;`，否则会破坏深浅主题、半透明材质与悬停动画。仅在确需去掉 `QTabWidget` 框线时允许局部使用 `"QTabWidget::pane{border:none;}"`。
- [ ] **右侧面板 `StyledPanel` 只放一层**：外层 Page 与内层 `QScrollArea` 二选一设为 `QFrame::StyledPanel`，切勿同时设置导致双层圆角边框。
- [ ] **彻底清理 `QScrollArea` 与 `.ui` 默认灰底**：所有 `QScrollArea` 须确保 `viewport()->setAutoFillBackground(false)` 与内容容器 `setAutoFillBackground(false)`；Qt Designer 生成的 `scrollAreaWidgetContents` 必须在 `setupUi(this)` 后手动关闭 `autoFillBackground`。
- [ ] **慎用普通 `QWidget` 的 `WA_StyledBackground`**：中间排版容器严禁开启 `WA_StyledBackground(true)`，否则 `PE_Widget` 会按 `backgroundRole()` 刷出实心色块；仅 `isCard` 卡片或刻意做无边框纯色底板时开启。
- [ ] **按钮矢量图标优先用 `IconGlyphProperty`**：`QPushButton` / `QToolButton` 优先设置 `setProperty(IconGlyphProperty, ExFontIcon::iconChar(...))`（而非修改按钮字体 hack），同时注意若按钮已有非空 `QIcon`，样式会优先绘制 `QIcon`。
- [ ] **强调色按钮属性名是 `"accent"`**：务必使用 `ButtonAccentStyleProperty`，不要误写为 `"isAccent"`。
- [ ] **易混淆的 ExWidgets 接口**：
  - `ExExpander`：`setHeader()` / `setHeaderWidget()` / `addContentWidget()`（非 `setHeaderText` / `setContentWidget`）。
  - `ExCarousel`：`addPixmap(QPixmap)` / `addImage(QString)` / `setAutoPlay()` / `setShowIndicators()`（非 `addImage(QPixmap)` / `setAutoplay` / `setIndicatorPosition`）。
  - `ExColorPickerButton`：`setSelectedColor()` / `selectedColorChanged`（区别于 `ExColorPicker` 的 `setColor()` / `colorChanged`）。
  - `ExBreadcrumbBar`：`itemClicked` 不自动截断路径，需自行维护 `itemsSource`。
- [ ] **Windows 窗口置顶用 `SetWindowPos`**：避免 `setWindowFlag(Qt::WindowStaysOnTopHint)` 导致 HWND 重建黑屏闪烁。
- [ ] **Qt 5 / Qt 6 调色板强调色兼容**：自定义单控件强调色时用 `QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)` 区分 `QPalette::Accent` 与 `QPalette::Highlight`。
