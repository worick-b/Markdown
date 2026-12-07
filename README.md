> *Ultra-fast, lightweight Markdown reader for Windows — built in modern C++17 with viewport virtualization, instant search (`Ctrl+F`), and ShawarmaUI.*

#### **Worick B. — Markdown Reader** is a standalone, single-executable Markdown and plain-text reader engineered for instant startup, smooth rendering of massive files, and a responsive adaptive interface — with zero external runtime dependencies.
---

## ✨ Key Features
* **Viewport Virtualization:** Only visible rows inside the scroll window are rendered per frame, allowing multi-thousand-line `.md` files to scroll effortlessly with minimal CPU/RAM usage.
* **Instant Document Search (`Ctrl+F`):** Real-time case-insensitive search bar with match counter (`1/12`), visual row indicators, and smooth auto-scroll navigation (`Enter` / `Shift+Enter`).
* **Rich Markdown Formatting:** 
* Headings (`#`, `##`, `###`) with automatic dividing underscores 
* Inline **bold** (`**text**`), `inline code` (`` `code` ``), and clickable external links (`[title](url)`) 
* Multi-column **Markdown Tables** (`| col | col |`) with header detection 
* Blockquotes (`> quote`), fenced code blocks (` ``` `), horizontal rules (`---`), bullet lists (`-`, `*`), and numbered lists (`1.`, `2.`)
* **Adaptive Responsive Toolbar:** Automatically switches between a single-line desktop toolbar and a symmetric multi-row layout (`ButtonRow`) when resized to narrow windows.
* **Hybrid Hardware/Software Rendering (`ShawarmaUI`):** Dynamically loads **Direct2D + DirectWrite** at runtime with automatic **Win32 GDI** fallback (compatible with WinPE / Safe Mode) and 5 built-in themes (`Teal Gold`, `Neon Red`, `Cyber ​​Purple`, `Rose Gold`, `Light Clean`) persisted in the Windows Registry.
* **Drag & Drop + Explorer Integration:** Drag any `.md`, `.markdown`, or `.txt` file onto the window, or associate `.md` files directly via Windows *"Open with..."*.
* **It's:** `A personal project, don't expect a dev master blaster (12" Version)`.
---

## ⌨️ Controls & Shortcuts
| Shortcut/Action | Description |
| :--- | :--- |
| **`Ctrl + F`** | Open or close the search bar |
| **`Enter`** | Jump to next search match |
| **`Shift + Enter`** | Jump to previous search match |
| **`Esc`** | Close search bar |
| **Click on `[Link](url)`** | Open URL in default web browser |
| **Drag & Drop** | Load `.md` / `.markdown` / `.txt` file immediately |
---

## 🚀 Building (MinGW-w64 / GCC C++17)
Place `ShawarmaUI.h`, `MarkdownEngine.h`, and `main.cpp` in the project directory, then compile into a standalone executable:

```bash
g++ -Os -pipe -msse4.2 -fno-math-errno -fno-trapping-math -fno-rtti -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-function -Wno-attributes -Wno-cast-function-type -Wno-ignored-qualifiers -s -std=c++17 main.cpp -o LeitorMarkdown.exe -Wl,--gc-sections -lgdi32 -lmsimg32 -ldwmapi -lcomdlg32 -ladvapi32 -lshell32 -mwindows -static
```
---

## 🛠️ Tech Stack
* **Language:** Modern C++17 (`std::filesystem`, `std::array`, `std::vector` — zero C-style arrays)
* **Graphics & UI:** [ShawarmaUI](https://github.com/worick-b/ShawarmaUI) (Single-header C++17 GUI library with dynamic Direct2D/DirectWrite + Win32 GDI fallback)
