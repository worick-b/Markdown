// ============================================================================
// Worick B. — MarkdownEngine.hpp
// Motor de Parsing, Layout e Renderização Virtualizada (C++20)
// ============================================================================
#pragma once

#include "headers/ktui.hpp"
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iterator>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace MarkdownViewer {

enum class BlockType : uint8_t {
    Paragraph = 0,
    H1,
    H2,
    H3,
    Quote,
    ListItem,
    CodeBlock,
    TableRow,
    Divider,
    Empty
};

struct MdSpan {
    std::string text;
    std::string url;
    bool bold = false;
    bool code = false;
};

struct MdBlock {
    BlockType type = BlockType::Paragraph;
    std::string rawText;
    std::vector<std::string> cells;
    bool isTableHeader = false;
    int indentLevel = 0;
};

struct MdVisualRow {
    BlockType type = BlockType::Paragraph;
    std::vector<MdSpan> spans;
    std::vector<std::vector<MdSpan>> tableCells;
    bool isTableHeader = false;
    int heightPx = 22;
    int offsetY = 0;
    bool isH1LastLine = false;
    int indentLevel = 0;
};

class MarkdownDocument {
public:
    std::string title = "Documento de Exemplo";
    std::vector<MdBlock> blocks;
    std::vector<MdVisualRow> visualRows;
    int totalHeightPx = 0;

    std::vector<size_t> searchMatches;
    int currentMatchIdx = -1;
    std::string lastSearchQuery;
    float pendingScrollTargetY = -1.0f;

    void LoadFromString(std::string_view docTitle, std::string_view content) {
        title = std::string(docTitle);
        blocks = ParseDocument(content);
        cachedWidth = -1;
        cachedDpi = -1.0f;
        searchMatches.clear();
        currentMatchIdx = -1;
        lastSearchQuery.clear();
        pendingScrollTargetY = -1.0f;
    }

    [[nodiscard]] bool LoadFromFile(std::string_view pathUtf8) {
        const std::wstring pathW = KTUI::Context::Utf8ToWide(pathUtf8);
        std::ifstream file(pathW.c_str(), std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;

        const std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        std::string content;
        if (size > 0) {
            content.resize(static_cast<size_t>(size));
            file.read(content.data(), size);
        }

        const size_t slash = pathUtf8.find_last_of("\\/");
        const std::string_view fileName = (slash == std::string_view::npos) ? pathUtf8 : pathUtf8.substr(slash + 1);
        LoadFromString(fileName, content);
        return true;
    }

private:
    int cachedWidth = -1;
    float cachedDpi = -1.0f;

    [[nodiscard]] static std::string ToLowerAscii(std::string_view s) {
        std::string out(s);
        std::ranges::transform(out, out.begin(), [](unsigned char c) noexcept {
            return static_cast<char>(std::tolower(c));
        });
        return out;
    }

    [[nodiscard]] static constexpr std::string_view Trim(std::string_view s) noexcept {
        const size_t start = s.find_first_not_of(" \t\r\n");
        if (start == std::string_view::npos) return {};
        const size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    [[nodiscard]] static constexpr std::string_view TrimRight(std::string_view s) noexcept {
        const size_t end = s.find_last_not_of(" \t\r\n");
        return (end == std::string_view::npos) ? std::string_view{} : s.substr(0, end + 1);
    }

    [[nodiscard]] static constexpr bool IsTableSeparatorLine(std::string_view line) noexcept {
        if (line.find('|') == std::string_view::npos) return false;
        const bool validChars = std::ranges::all_of(line, [](char c) noexcept {
            return c == '|' || c == '-' || c == ':' || c == ' ' || c == '\t';
        });
        return validChars && (line.find('-') != std::string_view::npos);
    }

    [[nodiscard]] static std::vector<std::string> SplitTableCells(std::string_view line) {
        std::vector<std::string> cells;
        std::string_view s = Trim(line);
        if (!s.empty() && s.front() == '|') s.remove_prefix(1);
        if (!s.empty() && s.back() == '|') s.remove_suffix(1);

        size_t pos = 0;
        while (pos <= s.size()) {
            const size_t next = s.find('|', pos);
            const std::string_view cell = (next == std::string_view::npos) ? s.substr(pos) : s.substr(pos, next - pos);
            cells.emplace_back(Trim(cell));
            if (next == std::string_view::npos) break;
            pos = next + 1;
        }
        return cells;
    }

    [[nodiscard]] static std::vector<MdSpan> ParseInlineSpans(std::string_view line) {
        std::vector<MdSpan> spans;
        std::string current;
        bool inBold = false;
        bool inCode = false;

        for (size_t i = 0; i < line.size();) {
            if (!inCode && !inBold && line.at(i) == '\x5b') {
                const size_t closeBracket = line.find('\x5d', i + 1);
                if (closeBracket != std::string_view::npos && closeBracket + 1 < line.size() && line.at(closeBracket + 1) == '(') {
                    const size_t closeParen = line.find(')', closeBracket + 2);
                    if (closeParen != std::string_view::npos) {
                        if (!current.empty()) {
                            spans.push_back({ std::move(current), {}, false, false });
                            current.clear();
                        }
                        spans.push_back({
                            std::string(line.substr(i + 1, closeBracket - (i + 1))),
                            std::string(line.substr(closeBracket + 2, closeParen - (closeBracket + 2))),
                            false,
                            false
                        });
                        i = closeParen + 1;
                        continue;
                    }
                }
            }

            if (!inCode && i + 1 < line.size() && line.at(i) == '*' && line.at(i + 1) == '*') {
                if (!current.empty()) {
                    spans.push_back({ std::move(current), {}, inBold, false });
                    current.clear();
                }
                inBold = !inBold;
                i += 2;
            } else if (!inBold && line.at(i) == '`') {
                if (!inCode) {
                    const size_t nextTick = line.find('`', i + 1);
                    if (nextTick != std::string_view::npos) {
                        if (!current.empty()) {
                            spans.push_back({ std::move(current), {}, false, false });
                            current.clear();
                        }
                        std::string codeContent(line.substr(i + 1, nextTick - (i + 1)));
                        if (codeContent.empty()) codeContent = " ";
                        spans.push_back({ std::move(codeContent), {}, false, true });
                        i = nextTick + 1;
                        continue;
                    }
                }
                current.push_back(line.at(i));
                ++i;
            } else {
                current.push_back(line.at(i));
                ++i;
            }
        }
        if (!current.empty()) {
            spans.push_back({ std::move(current), {}, inBold, inCode });
        }
        return spans;
    }

    [[nodiscard]] static bool TryParseNumberedList(std::string_view line, size_t firstNonSpace, std::string& outFormatted) {
        size_t pos = firstNonSpace;
        while (pos < line.size() && std::isdigit(static_cast<unsigned char>(line.at(pos)))) {
            ++pos;
        }
        if (pos > firstNonSpace && pos + 1 < line.size() &&
            (line.at(pos) == '.' || line.at(pos) == ')') && line.at(pos + 1) == ' ') {
            outFormatted = KTUI::JoinStr(line.substr(firstNonSpace, pos - firstNonSpace + 1), "  ", line.substr(pos + 2));
            return true;
        }
        return false;
    }

    [[nodiscard]] static std::vector<MdBlock> ParseDocument(std::string_view content) {
        using enum BlockType;
        std::vector<MdBlock> outBlocks;
        outBlocks.reserve(content.size() / 48 + 16);

        size_t pos = 0;
        bool inCodeBlock = false;

        while (pos <= content.size()) {
            const size_t next = content.find('\n', pos);
            const std::string_view rawLine = (next == std::string_view::npos) ? content.substr(pos) : content.substr(pos, next - pos);
            const std::string_view line = TrimRight(rawLine);

            if (line.starts_with("```")) {
                inCodeBlock = !inCodeBlock;
                if (!inCodeBlock) outBlocks.push_back({ Empty, {}, {}, false, 0 });
            } else if (inCodeBlock) {
                outBlocks.push_back({ CodeBlock, line.empty() ? " " : std::string(line), {}, false, 0 });
            } else if (line.empty()) {
                outBlocks.push_back({ Empty, {}, {}, false, 0 });
            } else if (IsTableSeparatorLine(line)) {
                if (!outBlocks.empty() && outBlocks.back().type == TableRow) {
                    outBlocks.back().isTableHeader = true;
                }
            } else if (line.front() == '|' && line.find('|', 1) != std::string_view::npos) {
                outBlocks.push_back({ TableRow, std::string(line), SplitTableCells(line), false, 0 });
            } else if (line == "---" || line == "***" || line == "___") {
                outBlocks.push_back({ Divider, {}, {}, false, 0 });
            } else if (line.starts_with("### ")) {
                outBlocks.push_back({ H3, std::string(line.substr(4)), {}, false, 0 });
            } else if (line.starts_with("## ")) {
                outBlocks.push_back({ H2, std::string(line.substr(3)), {}, false, 0 });
            } else if (line.starts_with("# ")) {
                outBlocks.push_back({ H1, std::string(line.substr(2)), {}, false, 0 });
            } else if (line.starts_with("> ")) {
                outBlocks.push_back({ Quote, std::string(line.substr(2)), {}, false, 0 });
            } else {
                const size_t firstNonSpace = line.find_first_not_of(" \t");
                std::string numberedText;
                if (firstNonSpace != std::string_view::npos &&
                    (line.substr(firstNonSpace).starts_with("- ") || line.substr(firstNonSpace).starts_with("* "))) {
                    const int indent = static_cast<int>(firstNonSpace / 2);
                    const std::string_view bulletPrefix = (indent > 0) ? "◦  " : "•  ";
                    outBlocks.push_back({ ListItem, KTUI::JoinStr(bulletPrefix, line.substr(firstNonSpace + 2)), {}, false, indent });
                } else if (firstNonSpace != std::string_view::npos && TryParseNumberedList(line, firstNonSpace, numberedText)) {
                    const int indent = static_cast<int>(firstNonSpace / 2);
                    outBlocks.push_back({ ListItem, std::move(numberedText), {}, false, indent });
                } else {
                    outBlocks.push_back({ Paragraph, std::string(line), {}, false, 0 });
                }
            }

            if (next == std::string_view::npos) break;
            pos = next + 1;
        }
        return outBlocks;
    }

    [[nodiscard]] static std::vector<std::vector<MdSpan>> WrapSpans(KTUI::Context& ctx, std::string_view rawText, int maxWidthPx) {
        std::vector<std::vector<MdSpan>> resultLines;
        if (rawText.empty()) {
            resultLines.emplace_back();
            return resultLines;
        }

        const auto spans = ParseInlineSpans(rawText);
        const float avgCharW = std::max(5.5f, 6.9f * ctx.dpiScale);
        const size_t maxChars = std::max<size_t>(16u, static_cast<size_t>(maxWidthPx / avgCharW));

        std::vector<MdSpan> currentLine;
        size_t currentLineChars = 0;

        for (const auto& sp : spans) {
            if (!sp.url.empty()) {
                if (currentLineChars + sp.text.size() > maxChars && currentLineChars > 0) {
                    resultLines.push_back(std::move(currentLine));
                    currentLine.clear();
                    currentLineChars = 0;
                }
                currentLine.push_back(sp);
                currentLineChars += sp.text.size();
                continue;
            }

            std::string word;
            for (size_t i = 0; i <= sp.text.size(); ++i) {
                const char c = (i < sp.text.size()) ? sp.text.at(i) : '\0';
                if (c == ' ' || c == '\0') {
                    std::string token = word;
                    if (c == ' ') token.push_back(' ');
                    if (!token.empty()) {
                        if (currentLineChars + token.size() > maxChars && currentLineChars > 0) {
                            resultLines.push_back(std::move(currentLine));
                            currentLine.clear();
                            currentLineChars = 0;
                            if (token.front() == ' ') token.erase(0, 1);
                        }
                        if (!token.empty()) {
                            if (!currentLine.empty() && currentLine.back().url.empty() &&
                                currentLine.back().bold == sp.bold && currentLine.back().code == sp.code) {
                                currentLine.back().text.append(token);
                            } else {
                                currentLine.push_back({ token, {}, sp.bold, sp.code });
                            }
                            currentLineChars += token.size();
                        }
                    }
                    word.clear();
                } else {
                    word.push_back(c);
                }
            }
        }
        if (!currentLine.empty()) resultLines.push_back(std::move(currentLine));
        if (resultLines.empty()) resultLines.emplace_back();
        return resultLines;
    }

public:
    void EnsureLayout(KTUI::Context& ctx, int availWidthPx) {
        using enum BlockType;
        availWidthPx = std::max(50, availWidthPx);
        if (cachedWidth == availWidthPx && std::abs(cachedDpi - ctx.dpiScale) < 0.01f) {
            return;
        }
        cachedWidth = availWidthPx;
        cachedDpi = ctx.dpiScale;

        visualRows.clear();
        visualRows.reserve(blocks.size() * 2);

        auto scalePx = [&](int v) noexcept { return static_cast<int>(std::round(v * ctx.dpiScale)); };
        const int lineH = scalePx(22);
        const int headerH = scalePx(26);
        const int tableH = scalePx(26);
        const int emptyH = scalePx(12);
        const int divH = scalePx(16);

        for (const auto& b : blocks) {
            if (b.type == Empty) {
                visualRows.push_back({ Empty, {}, {}, false, emptyH, 0, false, 0 });
            } else if (b.type == Divider) {
                visualRows.push_back({ Divider, {}, {}, false, divH, 0, false, 0 });
            } else if (b.type == CodeBlock) {
                const int codeAvailLogicalW = std::max(60, static_cast<int>((availWidthPx - scalePx(16)) / ctx.dpiScale));
                std::string_view rem = b.rawText;
                if (rem.empty()) {
                    visualRows.push_back({ CodeBlock, { { " ", {}, false, true } }, {}, false, lineH, 0, false, 0 });
                } else {
                    while (!rem.empty()) {
                        if (ctx.GetTextWidth(rem, false) <= codeAvailLogicalW) {
                            visualRows.push_back({ CodeBlock, { { std::string(rem), {}, false, true } }, {}, false, lineH, 0, false, 0 });
                            break;
                        }
                        size_t cut = rem.size() - 1;
                        while (cut > 1 && ctx.GetTextWidth(rem.substr(0, cut), false) > codeAvailLogicalW) {
                            --cut;
                        }
                        while (cut > 1 && (static_cast<unsigned char>(rem.at(cut)) & 0xC0u) == 0x80u) {
                            --cut;
                        }
                        const size_t spacePos = rem.rfind(' ', cut);
                        if (spacePos != std::string_view::npos && spacePos > cut / 3) {
                            cut = spacePos;
                        }
                        visualRows.push_back({ CodeBlock, { { std::string(rem.substr(0, cut)), {}, false, true } }, {}, false, lineH, 0, false, 0 });
                        rem.remove_prefix(cut);
                        if (!rem.empty() && rem.front() == ' ') rem.remove_prefix(1);
                    }
                }
            } else if (b.type == TableRow) {
                MdVisualRow row{};
                row.type = TableRow;
                row.isTableHeader = b.isTableHeader;
                row.heightPx = tableH;
                for (const auto& cell : b.cells) {
                    row.tableCells.push_back(ParseInlineSpans(cell));
                }
                visualRows.push_back(std::move(row));
            } else {
                const int extraIndent = (b.type == ListItem) ? scalePx(b.indentLevel * 18) : 0;
                const int pad = scalePx(16) + ((b.type == Quote) ? scalePx(28) : ((b.type == ListItem) ? (scalePx(14) + extraIndent) : 0));
                auto lines = WrapSpans(ctx, b.rawText, std::max(scalePx(60), availWidthPx - pad));
                for (size_t i = 0; i < lines.size(); ++i) {
                    MdVisualRow row{};
                    row.type = b.type;
                    row.spans = std::move(lines.at(i));
                    row.heightPx = (b.type == H1 || b.type == H2) ? headerH : lineH;
                    row.isH1LastLine = (b.type == H1 && i + 1 == lines.size());
                    row.indentLevel = b.indentLevel;
                    visualRows.push_back(std::move(row));
                }
            }
        }

        totalHeightPx = 0;
        for (auto& r : visualRows) {
            r.offsetY = totalHeightPx;
            totalHeightPx += r.heightPx;
        }

        if (!lastSearchQuery.empty()) {
            std::string q = std::move(lastSearchQuery);
            lastSearchQuery.clear();
            UpdateSearch(q, false);
        }
    }

    void UpdateSearch(std::string_view query, bool jumpToFirst = true) {
        if (query == lastSearchQuery) return;
        lastSearchQuery = std::string(query);
        searchMatches.clear();
        currentMatchIdx = -1;

        if (query.empty()) return;
        const std::string qLow = ToLowerAscii(query);

        for (size_t i = 0; i < visualRows.size(); ++i) {
            std::string rowText;
            for (const auto& sp : visualRows.at(i).spans) rowText.append(sp.text);
            for (const auto& cell : visualRows.at(i).tableCells) {
                for (const auto& sp : cell) {
                    rowText.append(sp.text);
                    rowText.push_back(' ');
                }
            }
            if (ToLowerAscii(rowText).find(qLow) != std::string::npos) {
                searchMatches.push_back(i);
            }
        }

        if (!searchMatches.empty() && jumpToFirst) {
            currentMatchIdx = 0;
            pendingScrollTargetY = static_cast<float>(visualRows.at(searchMatches.front()).offsetY);
        }
    }

    void NextMatch(int delta = 1) noexcept {
        if (searchMatches.empty()) return;
        const int n = static_cast<int>(searchMatches.size());
        currentMatchIdx = (currentMatchIdx + delta + n) % n;
        const size_t rowIdx = searchMatches.at(static_cast<size_t>(currentMatchIdx));
        pendingScrollTargetY = static_cast<float>(visualRows.at(rowIdx).offsetY);
    }

    void RenderVirtualized(KTUI::Context& ctx, int viewportH) {
        if (visualRows.empty()) return;

        const int startY = ctx.GetCursorY();
        const int minVisibleOffset = std::max(0, -startY - viewportH / 2);
        const int maxVisibleOffset = std::max(0, viewportH - startY + viewportH / 2);

        const auto firstIt = std::ranges::lower_bound(
            visualRows, minVisibleOffset, {},
            [](const MdVisualRow& r) noexcept { return r.offsetY + r.heightPx; }
        );

        size_t i = static_cast<size_t>(std::distance(visualRows.begin(), firstIt));
        int curY = startY + ((i < visualRows.size()) ? visualRows.at(i).offsetY : totalHeightPx);
        ctx.SetCursorPos(ctx.GetCursorX(), curY);

        const size_t activeMatchRow = (currentMatchIdx >= 0 && currentMatchIdx < static_cast<int>(searchMatches.size()))
            ? searchMatches.at(static_cast<size_t>(currentMatchIdx))
            : static_cast<size_t>(-1);

        while (i < visualRows.size() && visualRows.at(i).offsetY <= maxVisibleOffset) {
            const bool isMatch = !searchMatches.empty() && std::ranges::binary_search(searchMatches, i);
            const bool isCurrentMatch = (i == activeMatchRow);
            RenderRow(ctx, visualRows.at(i), isMatch, isCurrentMatch);
            curY += visualRows.at(i).heightPx;
            ++i;
        }

        const int finalY = startY + totalHeightPx;
        if (finalY > ctx.GetCursorY()) {
            ctx.SetCursorPos(ctx.GetCursorX(), finalY);
        }
    }

private:
    static void RenderFormattedLine(KTUI::Context& ctx, std::span<const MdSpan> spans,
                                    KTUI::Color baseColor, bool forceBold = false) {
        if (spans.empty()) {
            ctx.Text("");
            return;
        }

        const int startY = ctx.GetCursorY();
        const int spacingPx = static_cast<int>(std::round(ctx.style.itemSpacingX * ctx.dpiScale));

        for (size_t i = 0; i < spans.size(); ++i) {
            const auto& sp = *std::next(spans.begin(), static_cast<ptrdiff_t>(i));
            KTUI::Color col = baseColor;
            const bool isBold = forceBold || sp.bold;

            if (!sp.url.empty()) {
                col = KTUI::Color(89, 173, 250);
                ctx.TextColored(col, sp.text, true);
                ctx.Tooltip(KTUI::JoinStr("Abrir link: ", sp.url));
                if (ctx.IsItemClicked(0)) {
                    const std::wstring wUrl = KTUI::Context::Utf8ToWide(sp.url);
                    ShellExecuteW(nullptr, L"open", wUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
            } else {
                if (sp.code) col = ctx.style.sliderGrab;
                else if (sp.bold && !forceBold) col = ctx.style.text;
                ctx.TextColored(col, sp.text, isBold);
            }

            if (i + 1 < spans.size()) {
                ctx.SameLine();
                ctx.SetCursorPos(ctx.GetCursorX() - spacingPx, startY);
            }
        }
    }

    static void RenderRow(KTUI::Context& ctx, const MdVisualRow& row, bool isMatch, bool isCurrentMatch) {
        using enum BlockType;
        const int baseX = ctx.GetCursorX();
        const int baseY = ctx.GetCursorY();

        if (isMatch) {
            const KTUI::Color badgeCol = isCurrentMatch ? ctx.style.warning : ctx.style.sliderGrab;
            ctx.SetCursorPos(baseX - static_cast<int>(6 * ctx.dpiScale), baseY);
            ctx.TextColored(badgeCol, isCurrentMatch ? "▶" : "•", true);
            ctx.SetCursorPos(baseX + static_cast<int>(8 * ctx.dpiScale), baseY);
        }

        switch (row.type) {
            case Empty:
                break;

            case Divider:
                ctx.SetCursorPos(baseX, baseY + static_cast<int>(4 * ctx.dpiScale));
                ctx.Separator();
                break;

            case H1:
                RenderFormattedLine(ctx, row.spans, ctx.style.sliderGrab, true);
                if (row.isH1LastLine) {
                    ctx.SetCursorPos(baseX, baseY + row.heightPx - static_cast<int>(6 * ctx.dpiScale));
                    ctx.Separator();
                }
                break;

            case H2:
                RenderFormattedLine(ctx, row.spans, ctx.style.success, true);
                break;

            case H3:
                RenderFormattedLine(ctx, row.spans, ctx.style.warning, true);
                break;

            case Quote:
                ctx.TextColored(ctx.style.sliderGrab, "▌", true);
                ctx.SetCursorPos(ctx.GetCursorX() + static_cast<int>(14 * ctx.dpiScale), baseY);
                RenderFormattedLine(ctx, row.spans, ctx.style.textDim, false);
                break;

            case CodeBlock:
                if (!row.spans.empty()) {
                    ctx.TextColored(ctx.style.sliderGrab, KTUI::JoinStr("  ", row.spans.front().text), false);
                }
                break;

            case TableRow: {
                const int cols = static_cast<int>(row.tableCells.size());
                if (cols > 0) {
                    ctx.Columns(cols);
                    for (int c = 0; c < cols; ++c) {
                        const KTUI::Color cellCol = row.isTableHeader ? ctx.style.sliderGrab : ctx.style.text;
                        RenderFormattedLine(ctx, row.tableCells.at(static_cast<size_t>(c)), cellCol, row.isTableHeader);
                        if (c + 1 < cols) ctx.NextColumn();
                    }
                    ctx.Columns(1);
                    if (row.isTableHeader) {
                        ctx.SetCursorPos(baseX, baseY + row.heightPx - static_cast<int>(4 * ctx.dpiScale));
                        ctx.Separator();
                    }
                }
                break;
            }

            case ListItem:
                ctx.SetCursorPos(ctx.GetCursorX() + static_cast<int>((8 + row.indentLevel * 18) * ctx.dpiScale), baseY);
                RenderFormattedLine(ctx, row.spans, ctx.style.text, false);
                break;

            case Paragraph:
            default:
                RenderFormattedLine(ctx, row.spans, ctx.style.text, false);
                break;
        }

        ctx.SetCursorPos(baseX, baseY + row.heightPx);
    }
};

} // namespace MarkdownViewer
