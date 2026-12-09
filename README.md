#### `~Who cares what they see? Who cares what they know? `

| Worick B. — Markdown Reader |
| :--- |
| A standalone, single-executable Markdown and plain-text reader engineered for instant startup, smooth rendering of massive files, and a responsive adaptive interface — with zero external runtime dependencies. |

## ✨ Key Features

| Feature | Details |
| :--- | :--- |
| **Viewport Virtualization** | Can read multi-thousand-line `.md` files to scroll effortlessly with minimal CPU/RAM usage. |
| **Instant Document Search** | Real-time case-insensitive search bar (`Ctrl+F`) with match counter (`1/12`), visual row indicators, and smooth auto-scroll navigation (`Enter` / `Shift+Enter`). |
| **Rich Markdown Formatting** | • Headings (`#`, `##`, `###`) with automatic dividing underscores<br>• Inline **bold** (`**text**`), `inline code` (`` `code` ``), and clickable external links (`[title](url)`)<br>• Multi-column **Markdown Tables** (`| col | col |`) with header detection<br>• Blockquotes (`> quote`), fenced code blocks (` ``` `), horizontal rules (`---`), bullet lists (`-`, `*`), and numbered lists (`1.`, `2.`) |
| **Adaptive Responsive Toolbar** | Automatically switches between a single-line desktop toolbar and a symmetric multi-row layout (`ButtonRow`) when resized to narrow windows. |
| **Hybrid Hardware/Software Rendering [ShawarmaUI](https://github.com/worick-b/ShawarmaUI)** | Dynamically loads **Direct2D + DirectWrite** at automatic fallback to **Win32 GDI** (compatible with WinPE / Safe Mode) and built-in themes. |
| **Drag & Drop + Explorer Integration** | Drag any `.md`, `.markdown`, or `.txt` file onto the window, or associate `.md` files directly via Windows *"Open with..."*. |
| **It's** | `A personal project, don't expect a dev master blaster (12" Version)`. |

## ⌨️ Controls & Shortcuts

| Shortcut/Action | Description |
| :--- | :--- |
| **`Ctrl + F`** | Open or close the search bar |
| **`Enter`** | Jump to next search match |
| **`Shift + Enter`** | Jump to previous search match |
| **`Esc`** | Close search bar |
| **Click on `[Link](url)`** | Open URL in default web browser |
| **Drag & Drop** | Load `.md` / `.markdown` / `.txt` file immediately |

## 🚀 Building (MinGW-w64 / GCC C++17)

| Step | Details |
| :--- | :--- |
| **Instructions** | Place `ShawarmaUI.h`, `MarkdownEngine.h`, and `main.cpp` in the project directory, then compile into a standalone executable: |
| **Command** | `g++ -Os -pipe -msse4.2 -fno-math-errno -fno-trapping-math -fno-rtti -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-function -Wno-attributes -Wno-cast-function-type -Wno-ignored-qualifiers -s -std=c++17 main.cpp -o LeitorMarkdown.exe -Wl,--gc-sections -lgdi32 -lmsimg32 -ldwmapi -lcomdlg32 -ladvapi32 -lshell32 -mwindows -static` |
