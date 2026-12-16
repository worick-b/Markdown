// ============================================================================
// Worick B. — main.cpp
// Leitor Markdown Turbo com KiraThorneUI (C++20)
// ============================================================================
#define KTUI_BACKEND_WINDOWS
#include "headers/ktui.hpp"
#include "MarkdownEngine.hpp"

#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

namespace {

[[nodiscard]] std::string OpenFileDialogUTF8(HWND owner) {
    std::array<wchar_t, MAX_PATH> fileBuf{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = owner;
    ofn.lpstrFilter = L"Arquivos Markdown (*.md;*.markdown;*.txt)\0*.md;*.markdown;*.txt\0Todos os Arquivos (*.*)\0*.*\0";
    ofn.lpstrFile   = fileBuf.data();
    ofn.nMaxFile    = static_cast<DWORD>(fileBuf.size());
    ofn.Flags       = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&ofn)) {
        return KTUI::Context::WideToUtf8(fileBuf.data());
    }
    return {};
}

constexpr std::string_view kSampleMarkdown =
    "# Leitor Markdown Turbo (KiraThorneUI)\n"
    "Agora com **virtualizacao de viewport**, **busca instantanea (`Ctrl+F`)**, **tabelas**, **links clicaveis** e **menu lateral**!\n\n"
    "## Recursos Disponiveis\n"
    "1. **Busca rapida:** pressione `Ctrl+F` (ou clique em **Buscar**) e navegue com `Enter` ou `Shift+Enter`\n"
    "2. **Links externos:** clique em \x5b" "Documentacao C++\x5d(https://cppreference.com) para abrir no navegador\n"
    "3. **Arquivos gigantes:** apenas as linhas visiveis sao desenhadas a cada quadro\n\n"
    "## Tabela de Atalhos\n"
    "| Atalho | Acao no Leitor |\n"
    "| --- | --- |\n"
    "| `Ctrl + F` | Abre ou fecha a barra de pesquisa |\n"
    "| `Enter` / `Shift + Enter` | Proxima ou anterior ocorrencia da busca |\n"
    "| `Esc` | Fecha o menu lateral ou a barra de pesquisa |\n\n"
    "### Exemplo de Citacao e Codigo\n"
    "> Codigo limpo parece que foi escrito por alguem que se importa.\n\n"
    "```\n"
    "g++ -Os -pipe -msse4.2 -fno-math-errno -fno-trapping-math -fno-rtti -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-function -Wno-attributes -Wno-cast-function-type -Wno-ignored-qualifiers -s -std=c++20 main.cpp -o LeitorMarkdown.exe -mwindows -lgdi32 -lmsimg32 -ldwmapi -lcomdlg32 -ladvapi32 -lshell32 -static\n"
    "```\n"
    "---\n"
    "Arraste qualquer `.md` ou `.txt` para ca ou clique em **Abrir Arquivo**!";

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    HICON customIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));

    KTUI::Context ui;
    ui.ApplyTheme(KTUI::Theme::SilverFang);
    ui.EnableThemePersistence(L"MarkdownViewer");

    if (!ui.Create("KTUI - Leitor Markdown", 900, 660, customIcon)) return 1;

    MarkdownViewer::MarkdownDocument doc;
    doc.LoadFromString("Documento de Exemplo", kSampleMarkdown);

    int argc = 0;
    if (LPWSTR* rawArgv = CommandLineToArgvW(GetCommandLineW(), &argc); rawArgv != nullptr) {
        const std::span<LPWSTR> args(rawArgv, static_cast<size_t>(std::max(0, argc)));
        if (args.size() > 1u) {
            const std::string cmdPath = KTUI::Context::WideToUtf8(*std::next(args.begin()));
            if (!cmdPath.empty()) {
                [[maybe_unused]] const bool loaded = doc.LoadFromFile(cmdPath);
            }
        }
        LocalFree(rawArgv);
    }

    bool showSearch = false;
    bool showMenu   = false;
    std::string searchQuery;

    auto closeSearch = [&]() {
        showSearch = false;
        searchQuery.clear();
        doc.UpdateSearch({});
    };

    auto loadPath = [&](std::string_view path) {
        if (doc.LoadFromFile(path)) {
            ui.Toast(KTUI::JoinStr("Carregado: ", doc.title), ui.style.success);
        } else {
            ui.Toast("Erro ao abrir arquivo!", ui.style.danger);
        }
    };

    ui.onFileDrop = loadPath;

    ui.Run([&](KTUI::Context& ctx) {
        if (ctx.IsKeyDown(VK_CONTROL) && ctx.IsKeyPressed('F')) {
            if (showSearch) closeSearch();
            else showSearch = true;
        }
        if (showSearch && !showMenu && ctx.IsKeyPressed(VK_ESCAPE)) {
            closeSearch();
        }

        const std::string infoStr = KTUI::FmtInt(KTUI::JoinStr(doc.title, " ("), doc.blocks.size(), " linhas)");
        const int logicalW = ctx.GetLogicalWidth();

        if (logicalW >= 640) {
            if (ctx.Button("Abrir Arquivo", 125, 30)) {
                const std::string chosen = OpenFileDialogUTF8(ctx.hwnd);
                if (!chosen.empty()) loadPath(chosen);
            }

            ctx.SameLine();
            if (ctx.ToggleButton("Buscar", showSearch, 72, 30)) {
                if (showSearch) closeSearch();
                else showSearch = true;
            }
            ctx.Tooltip("Pesquisar no documento (Ctrl+F)");

            ctx.SameLine();
            ctx.AlignTextToFramePadding();
            ctx.TextColored(ctx.style.textDim, infoStr);

            ctx.SameLineRight(88);
            if (ctx.ToggleButton("Menu", showMenu, 88, 30)) {
                showMenu = !showMenu;
            }
            ctx.Tooltip("Abrir menu lateral");
        } else {
            const std::array<std::string, 3> rowLabels = {
                "Abrir",
                showSearch ? "Fechar Busca" : "Buscar",
                "Menu"
            };
            const int act = ctx.ButtonRow(rowLabels, 30);

            if (act == 0) {
                const std::string chosen = OpenFileDialogUTF8(ctx.hwnd);
                if (!chosen.empty()) loadPath(chosen);
            } else if (act == 1) {
                if (showSearch) closeSearch();
                else showSearch = true;
            } else if (act == 2) {
                showMenu = !showMenu;
            }

            ctx.TextColored(ctx.style.textDim, infoStr);
        }
        ctx.Spacing(4);

        if (showSearch) {
            if (auto searchPanel = ctx.Panel()) {
                const int availLogical = static_cast<int>(ctx.GetAvailWidth() / ctx.dpiScale);
                constexpr int controlsW = 198;
                const int inputW = std::max(100, availLogical - controlsW);

                if (ctx.InputText("md_search_box", searchQuery, "Digite para buscar no texto", inputW)) {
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
                const std::string matchLabel = doc.searchMatches.empty()
                    ? std::string("0/0")
                    : KTUI::JoinStr(
                        KTUI::FmtInt("", doc.currentMatchIdx + 1),
                        "/",
                        KTUI::FmtInt("", doc.searchMatches.size())
                    );
                ctx.TextColored(doc.searchMatches.empty() ? ctx.style.textDim : ctx.style.success, matchLabel, true);

                ctx.SameLineRight(30);
                if (ctx.Button("X", 30, 30, ctx.style.secondaryBtn, ctx.style.secondaryBtnHover)) {
                    closeSearch();
                }
            }
            ctx.Spacing(2);
        }

        if (auto reader = ctx.Child("md_reader_area", -1, -1, true)) {
            const int availW = ctx.GetAvailWidth() - static_cast<int>(16 * ctx.dpiScale);
            doc.EnsureLayout(ctx, availW);

            if (doc.pendingScrollTargetY >= 0.0f) {
                const float target = std::max(0.0f, doc.pendingScrollTargetY - static_cast<float>(60 * ctx.dpiScale));
                const int deltaPx = static_cast<int>(target) - (ctx.GetCursorY() - static_cast<int>(6 * ctx.dpiScale));
                if (std::abs(deltaPx) > 4) {
                    SendMessageW(ctx.hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (deltaPx > 0 ? -120 : 120)), 0);
                } else {
                    doc.pendingScrollTargetY = -1.0f;
                }
            }

            doc.RenderVirtualized(ctx, ctx.GetClientHeight());
        }

        if (auto menu = ctx.SideMenu("md_side_menu", showMenu, 270)) {
            ctx.TextTitle("Opcoes do Leitor");
            ctx.SameLineRight(32);
            if (ctx.Button("X", 32, 28, ctx.style.secondaryBtn, ctx.style.secondaryBtnHover)) {
                showMenu = false;
            }

            ctx.Spacing(6);
            ctx.SeparatorText("Aparencia");
            ctx.TextSmall("Tema ativo:");
            if (ctx.ThemeSwitcherButton(-1, 34)) {
                ctx.Toast(KTUI::JoinStr("Tema: ", ctx.GetCurrentThemeName()), ctx.style.accent);
            }

            ctx.Spacing(4);
            if (ctx.ToggleSwitch("Animacao de fundo", ctx.style.enableBackdropAnim)) {
                ctx.RequestRedraw(true);
            }

            ctx.Spacing(8);
            ctx.SeparatorText("Documento");
            ctx.KeyValue("Arquivo", doc.title);
            ctx.KeyValue("Blocos", KTUI::FmtInt("", doc.blocks.size()));
            ctx.KeyValue("Linhas visuais", KTUI::FmtInt("", doc.visualRows.size()));

            ctx.Spacing(10);
            if (ctx.Button("Abrir Outro Arquivo...", -1, 34)) {
                showMenu = false;
                const std::string chosen = OpenFileDialogUTF8(ctx.hwnd);
                if (!chosen.empty()) loadPath(chosen);
            }
        }
    });

    return 0;
}
