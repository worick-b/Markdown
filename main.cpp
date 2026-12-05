#include "ShawarmaUI.h"
#include "MarkdownEngine.h"

#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

[[nodiscard]] static std::string OpenFileDialogUTF8(HWND owner) {
    std::array<wchar_t, MAX_PATH> fileBuf{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Arquivos Markdown (*.md;*.markdown;*.txt)\0*.md;*.markdown;*.txt\0Todos os Arquivos (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf.data();
    ofn.nMaxFile = static_cast<DWORD>(fileBuf.size());
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&ofn)) {
        return ShawarmaUI::Context::WideToUtf8(fileBuf.data());
    }
    return "";
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    HICON customIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));

    ShawarmaUI::Context ui;
    ui.ApplyTheme(ShawarmaUI::Theme::CrimsonGold);
    ui.EnableThemePersistence(L"MarkdownViewer");

    if (!ui.Create("ShawarmaUI - Leitor Markdown", 900, 660, customIcon)) return 1;

    constexpr std::string_view kSampleMd =
        "# Leitor Markdown Turbo (ShawarmaUI)\n"
        "Agora com **virtualizacao de viewport**, **busca instantanea (`Ctrl+F`)**, **tabelas**, **links clicaveis** e **troca de temas**!\n\n"
        "## Recursos Disponiveis\n"
        "1. **Busca rapida:** pressione `Ctrl+F` (ou clique em **Buscar**) e navegue com `Enter` ou `Shift+Enter`\n"
        "2. **Links externos:** clique em \x5b" "Documentacao C++\x5d(https://cppreference.com) para abrir no navegador\n"
        "3. **Arquivos gigantes:** apenas as linhas visiveis sao desenhadas a cada quadro\n\n"
        "## Tabela de Atalhos\n"
        "| Atalho | Acao no Leitor |\n"
        "| --- | --- |\n"
        "| `Ctrl + F` | Abre ou fecha a barra de pesquisa |\n"
        "| `Enter` / `Shift + Enter` | Proxima ou anterior ocorrencia da busca |\n"
        "| `Esc` | Fecha a barra de pesquisa |\n\n"
        "### Exemplo de Citacao e Codigo\n"
        "> Codigo limpo parece que foi escrito por alguem que se importa.\n\n"
        "```\n"
        "g++ -Os -pipe -msse4.2 -fno-math-errno -fno-trapping-math -fno-rtti -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-function -Wno-attributes -Wno-cast-function-type -Wno-ignored-qualifiers -s -std=c++17 main.cpp -o LeitorMarkdown.exe -mwindows -lgdi32 -lmsimg32 -ldwmapi -lcomdlg32 -ladvapi32 -lshell32 -static\n"
        "```\n"
        "---\n"
        "Arraste qualquer `.md` ou `.txt` para ca ou clique em **Abrir Arquivo...**!";

    MarkdownDocument doc;
    doc.LoadFromString("Documento de Exemplo", kSampleMd);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        if (argc > 1) {
            std::string cmdPath = ShawarmaUI::Context::WideToUtf8(*(argv + 1));
            if (!cmdPath.empty()) doc.LoadFromFile(cmdPath);
        }
        LocalFree(argv);
    }

    bool showSearch = false;
    std::string searchQuery;

    auto loadPath = [&](std::string_view path) {
        if (doc.LoadFromFile(path)) {
            ui.Toast("Carregado: " + doc.title, ui.style.success);
        } else {
            ui.Toast("Erro ao abrir arquivo!", ui.style.danger);
        }
    };

    ui.onFileDrop = loadPath;

    ui.Run([&](ShawarmaUI::Context& ctx) {
        if (ctx.IsKeyDown(VK_CONTROL) && ctx.IsKeyPressed('F')) {
            showSearch = !showSearch;
            if (!showSearch) {
                searchQuery.clear();
                doc.UpdateSearch("");
            }
        }
        if (showSearch && ctx.IsKeyPressed(VK_ESCAPE)) {
            showSearch = false;
            searchQuery.clear();
            doc.UpdateSearch("");
        }

        std::string infoStr = doc.title + " (" + std::to_string(doc.blocks.size()) + " linhas)";
        int logicalW = ctx.GetLogicalWidth();

        if (logicalW >= 640) {
            if (ctx.Button("Abrir Arquivo...", 125, 30)) {
                std::string chosen = OpenFileDialogUTF8(ctx.hwnd);
                if (!chosen.empty()) loadPath(chosen);
            }

            ctx.SameLine();
            if (ctx.ToggleButton("Buscar", showSearch, 72, 30)) {
                showSearch = !showSearch;
                if (!showSearch) {
                    searchQuery.clear();
                    doc.UpdateSearch("");
                }
            }
            ctx.Tooltip("Pesquisar no documento (Ctrl+F)");

            ctx.SameLine();
            ctx.AlignTextToFramePadding();
            ctx.TextColored(ctx.style.textDim, infoStr);

            ctx.SameLineRight(145);
            ctx.ThemeSwitcherButton(145, 30);
        } else {
            std::string themeLabel = "Tema: ";
            themeLabel.append(ctx.GetCurrentThemeName());
            int act = ctx.ButtonRow({
                "Abrir...",
                showSearch ? "Fechar Busca" : "Buscar",
                themeLabel
            }, 30);

            if (act == 0) {
                std::string chosen = OpenFileDialogUTF8(ctx.hwnd);
                if (!chosen.empty()) loadPath(chosen);
            } else if (act == 1) {
                showSearch = !showSearch;
                if (!showSearch) {
                    searchQuery.clear();
                    doc.UpdateSearch("");
                }
            } else if (act == 2) {
                ctx.CycleTheme();
                ctx.RequestRedraw(true);
            }

            ctx.TextColored(ctx.style.textDim, infoStr);
        }
        ctx.Spacing(4);

        if (showSearch) {
            if (auto searchPanel = ctx.Panel()) {
                int availLogical = static_cast<int>(ctx.GetAvailWidth() / ctx.dpiScale);
                int controlsW = 198;
                int inputW = std::max(100, availLogical - controlsW);

                if (ctx.InputText("md_search_box", searchQuery, "Digite para buscar no texto...", inputW)) {
                    doc.UpdateSearch(searchQuery, true);
                }

                if (!searchQuery.empty() && ctx.IsKeyPressed(VK_RETURN)) {
                    doc.NextMatch(ctx.IsKeyDown(VK_SHIFT) ? -1 : 1);
                }

                ctx.SameLine();
                if (ctx.Button("<", 30, 30)) doc.NextMatch(-1);
                ctx.Tooltip("Anterior (Shift+Enter)");

                ctx.SameLine();
                if (ctx.Button(">", 30, 30)) doc.NextMatch(1);
                ctx.Tooltip("Proxima (Enter)");

                ctx.SameLine();
                ctx.AlignTextToFramePadding();
                std::string matchLabel = doc.searchMatches.empty()
                    ? "0/0"
                    : (std::to_string(doc.currentMatchIdx + 1) + "/" + std::to_string(doc.searchMatches.size()));
                ctx.TextColored(doc.searchMatches.empty() ? ctx.style.textDim : ctx.style.success, matchLabel, true);

                ctx.SameLineRight(30);
                if (ctx.Button("X", 30, 30, ctx.style.secondaryBtn, ctx.style.secondaryBtnHover)) {
                    showSearch = false;
                    searchQuery.clear();
                    doc.UpdateSearch("");
                }
            }
            ctx.Spacing(2);
        }

        if (auto reader = ctx.Child("md_reader_area", -1, -1, true)) {
            int availW = ctx.GetAvailWidth() - static_cast<int>(16 * ctx.dpiScale);
            doc.EnsureLayout(ctx, availW);

            if (doc.pendingScrollTargetY >= 0.0f) {
                float target = std::max(0.0f, doc.pendingScrollTargetY - static_cast<float>(60 * ctx.dpiScale));
                int deltaPx = static_cast<int>(target) - (ctx.GetCursorY() - static_cast<int>(6 * ctx.dpiScale));
                if (std::abs(deltaPx) > 4) {
                    SendMessageW(ctx.hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (deltaPx > 0 ? -120 : 120)), 0);
                } else {
                    doc.pendingScrollTargetY = -1.0f;
                }
            }

            doc.RenderVirtualized(ctx, ctx.GetClientHeight());
        }
    });

    return 0;
}
