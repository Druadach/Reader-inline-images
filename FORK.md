# 本分支改了什么（相对上游 binbyu/Reader）

上游原版**在正文里丢弃所有图片**：`HtmlParser::extractNodeText` 遇到 `<img>` 直接跳过，EPUB 只能显示文字。本分支补上这条能力，并加了图片导出。

## 改动清单

| 功能 | 说明 | 主要文件 |
|---|---|---|
| **EPUB 正文插图** | 解析 spine 时把 `<img>` 落成 1 个哨兵字符 `U+FFFC`（`IMG_CHAR`）占位，图片原始字节随书缓存在 `BookImage` 中；分页时按「原始宽高 + 页宽」折算图片行高度 | `Reader/books/BookEpub.cpp`、`Reader/common/types.h`、`Reader/books/IBook.h` |
| **绘制** | `drawPage` 的字符循环遇到 `IMG_CHAR` 时等比绘制（不超页宽），解码结果按页缓存，换页 / 改样式 / 关书时释放 | `Reader/common/BookSession.cpp`、`Reader/layout/LayoutText.cpp` |
| **右键导出原图** | 右键点中插图 → 另存为 → 直接写 `BookImage::data` 的**原始字节**（不重编码，导出文件与 EPUB 内文件逐字节一致）。扩展名按 magic byte 判定，默认文件名取 href 的 basename；文字区域右键仍是翻上一页 | `Reader/ui/MainWin.cpp`、`Reader/common/BookSession.cpp` |
| **编辑模式 Ctrl+A** | 显式 `EM_SETSEL(0,-1)`，不依赖 EDIT 控件默认行为；编辑期间临时注销全局热键，避免 `Alt+H` 这类系统级热键抢键 | `Reader/ui/EditController.cpp` |
| **CI** | GitHub Actions 编译出 exe（本机无可用 MSVC 工具链时的替代路径） | `.github/workflows/build.yml` |

## 为什么用哨兵字符，而不是把图片当独立块

分页、书签、阅读进度、全文搜索全部建立在 `PageInfo.start + length` = **字符偏移**这套契约上。把图片作为独立块插进正文流会同时破坏这四件事。

所以图片在正文流里只占 1 个字符（U+FFFC），图片位置 = 该字符的 index。布局阶段还要**额外往 `line.chars` push 一个 `CharInfo{renderW, h}`** —— 只加行、不加字符的话，`drawPage` 的字符循环会跳过这一行，图片永远画不出来，而且静默无报错。

## 构建

```
msbuild Reader.sln /m /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /v:m
```

CI 在 `windows-latest` 上跑，产物为 artifact `Reader-x64`（`x64/Release/Reader.exe`）。
本地需要 VS2022（MSVC v143 + Windows 10/11 SDK）。仓库里 `3rdparty/*/lib` 是 MSVC 预编译静态库，**不能**用 mingw 交叉链接（会缺 `__CxxFrameHandler4`、`??_7type_info@@6B@` 等 MSVC CRT 符号）。

## 已知限制

- 只对**本地 EPUB** 生效。在线书源（`BookOnline` / `BookWeb`）没有实现 `image()`，命中返回空，行为与上游一致。
- content document 若是 **GBK 编码**，占位符按 UTF-8 匹配会失败：表现为图片不显示 + 正文出现几个怪字符（不崩溃）。
- 图片高度按原始宽高比与页宽折算；`findPrevLineIndex` 没有高度参数，回翻行数估算是近似值，与正向翻页可能差一点。
- 单张图片上限 8 MB，小于 32×32 的图标直接忽略。
- 透明（分层窗口）模式下插图未做预乘 alpha 处理，极端情况下可能出黑块（普通窗口下已验证正常）。

## 验证方式

测试书 `test-img.epub`：`fig1.png`(600×400，左半红、黑圆跨边界)、`fig2.jpg`(400×600)、`cover.jpg`(500×700)，正文对每张图配了说明文字。

判据都是程序自己的副作用，不是「脚本没报错」：

1. 翻到插图页，图片画在文字之间、宽度不超页宽；
2. 右键图片 → 另存为 → 导出文件 **md5 与 EPUB 内 `OEBPS/Images/fig1.png` 一致**（实测 `c3d07a1b96ae3ea827b2bdfa666e845b`，2382 B）；
3. 文字区域右键仍翻上一页；
4. 编辑模式（`Ctrl+E`）下 `Ctrl+A` 整页反色选中。
