#pragma once

#include "ShawarmaUI.h"
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct MdSpan {
    std::string text;
    std::string url;
    bool bold = false;
    bool code = false;
};

struct MdBlock {
    enum Type { Paragraph, H1, H2, H3, Quote, ListItem, CodeBlock, TableRow, Divider, Empty };
    Type type = Paragraph;
    std::string rawText;
    std::vector<std::string> cells;
    bool isTableHeader = false;
    int indentLevel = 0;
};

struct MdVisualRow {
    MdBlock::Type type = MdBlock::Paragraph;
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
    }

    bool LoadFromFile(std::string_view pathUtf8) {
        std::wstring pathW = ShawarmaUI::Context::Utf8ToWide(pathUtf8);
        std::ifstream file(pathW.c_str(), std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;

        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        std::string content;
        if (size > 0) {
            content.resize(static_cast<size_t>(size));
            file.read(content.data(), size);
        }

        size_t slash = pathUtf8.find_last_of("\\/");
        std::string_view fileName = (slash == std::string_view::npos) ? pathUtf8 : pathUtf8.substr(slash + 1);
        LoadFromString(fileName, content);
        return true;
    }

    void EnsureLayout(ShawarmaUI::Context& ctx, int availWidthPx) {
        if (availWidthPx <= 50) availWidthPx = 50;
        if (cachedWidth == availWidthPx && std::abs(cachedDpi - ctx.dpiScale) < 0.01f) {
            return;
        }
        cachedWidth = availWidthPx;
        cachedDpi = ctx.dpiScale;

        visualRows.clear();
        visualRows.reserve(blocks.size() * 2);

        auto S = [&](int v) { return static_cast<int>(std::round(v * ctx.dpiScale)); };
        int lineH = S(22);
        int headerH = S(26);
        int tableH = S(26);
        int emptyH = S(12);
        int divH = S(16);

        for (const auto& b : blocks) {
            if (b.type == MdBlock::Empty) {
                visualRows.push_back({ MdBlock::Empty, {}, {}, false, emptyH, 0, false, 0 });
            } else if (b.type == MdBlock::Divider) {
                visualRows.push_back({ MdBlock::Divider, {}, {}, false, divH, 0, false, 0 });
            } else if (b.type == MdBlock::CodeBlock) {
                int codeAvailLogicalW = std::max(60, static_cast<int>((availWidthPx - S(16)) / ctx.dpiScale));
                std::string_view rem = b.rawText;
                if (rem.empty()) {
                    visualRows.push_back({ MdBlock::CodeBlock, { { " ", "", false, true } }, {}, false, lineH, 0, false, 0 });
                } else {
                    while (!rem.empty()) {
                        if (ctx.GetTextWidth(rem, false) <= codeAvailLogicalW) {
                            visualRows.push_back({ MdBlock::CodeBlock, { { std::string(rem), "", false, true } }, {}, false, lineH, 0, false, 0 });
                            break;
                        }
                        size_t cut = rem.size() - 1;
                        while (cut > 1 && ctx.GetTextWidth(rem.substr(0, cut), false) > codeAvailLogicalW) {
                            --cut;
                        }
                        while (cut > 1 && (static_cast<unsigned char>(rem.at(cut)) & 0xC0) == 0x80) {
                            --cut;
                        }
                        size_t spacePos = rem.rfind(' ', cut);
                        if (spacePos != std::string_view::npos && spacePos > cut / 3) {
                            cut = spacePos;
                        }
                        std::string chunk(rem.substr(0, cut));
                        visualRows.push_back({ MdBlock::CodeBlock, { { std::move(chunk), "", false, true } }, {}, false, lineH, 0, false, 0 });
                        rem.remove_prefix(cut);
                        if (!rem.empty() && rem.front() == ' ') rem.remove_prefix(1);
                    }
                }
            } else if (b.type == MdBlock::TableRow) {
                MdVisualRow row;
                row.type = MdBlock::TableRow;
                row.isTableHeader = b.isTableHeader;
                row.heightPx = tableH;
                for (const auto& cell : b.cells) {
                    row.tableCells.push_back(ParseInlineSpans(cell));
                }
                visualRows.push_back(std::move(row));
            } else {
                int extraIndent = (b.type == MdBlock::ListItem) ? S(b.indentLevel * 18) : 0;
                int pad = S(16) + ((b.type == MdBlock::Quote) ? S(28) : ((b.type == MdBlock::ListItem) ? (S(14) + extraIndent) : 0));
                auto lines = WrapSpans(ctx, b.rawText, std::max(S(60), availWidthPx - pad));
                for (size_t i = 0; i < lines.size(); ++i) {
                    MdVisualRow row;
                    row.type = b.type;
                    row.spans = std::move(lines.at(i));
                    row.heightPx = (b.type == MdBlock::H1 || b.type == MdBlock::H2) ? headerH : lineH;
                    row.isH1LastLine = (b.type == MdBlock::H1 && i + 1 == lines.size());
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
            std::string q = lastSearchQuery;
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
        std::string qLow = ToLowerAscii(query);

        for (size_t i = 0; i < visualRows.size(); ++i) {
            std::string rowText;
            for (const auto& sp : visualRows.at(i).spans) rowText += sp.text;
            for (const auto& cell : visualRows.at(i).tableCells) {
                for (const auto& sp : cell) {
                    rowText += sp.text;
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
        int n = static_cast<int>(searchMatches.size());
        currentMatchIdx = (currentMatchIdx + delta + n) % n;
        size_t rowIdx = searchMatches.at(static_cast<size_t>(currentMatchIdx));
        pendingScrollTargetY = static_cast<float>(visualRows.at(rowIdx).offsetY);
    }

    void RenderVirtualized(ShawarmaUI::Context& ctx, int viewportH) {
        if (visualRows.empty()) return;

        int startY = ctx.GetCursorY();
        int topClip = -viewportH;
        int botClip = viewportH * 2;

        int curY = startY;
        size_t i = 0;

        while (i < visualRows.size() && curY + visualRows.at(i).heightPx < topClip) {
            curY += visualRows.at(i).heightPx;
            ++i;
        }

        ctx.SetCursorPos(ctx.GetCursorX(), curY);

        size_t activeMatchRow = (currentMatchIdx >= 0 && currentMatchIdx < static_cast<int>(searchMatches.size()))
                                ? searchMatches.at(static_cast<size_t>(currentMatchIdx)) : static_cast<size_t>(-1);

        while (i < visualRows.size() && curY <= botClip) {
            bool isMatch = !searchMatches.empty() && std::binary_search(searchMatches.begin(), searchMatches.end(), i);
            bool isCurrentMatch = (i == activeMatchRow);
            RenderRow(ctx, visualRows.at(i), isMatch, isCurrentMatch);
            curY += visualRows.at(i).heightPx;
            ++i;
        }

        int finalY = startY + totalHeightPx;
        if (finalY > ctx.GetCursorY()) {
            ctx.SetCursorPos(ctx.GetCursorX(), finalY);
        }
    }

private:
    int cachedWidth = -1;
    float cachedDpi = -1.0f;

    [[nodiscard]] static std::string ToLowerAscii(std::string_view s) {
        std::string r(s);
        for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    }

    [[nodiscard]] static constexpr std::string_view Trim(std::string_view s) noexcept {
        size_t start = s.find_first_not_of(" \t\r\n");
        if (start == std::string_view::npos) return "";
        size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    [[nodiscard]] static constexpr std::string_view TrimRight(std::string_view s) noexcept {
        size_t end = s.find_last_not_of(" \t\r\n");
        return (end == std::string_view::npos) ? "" : s.substr(0, end + 1);
    }

    [[nodiscard]] static constexpr bool IsTableSeparatorLine(std::string_view line) noexcept {
        if (line.find('|') == std::string_view::npos) return false;
        for (char c : line) {
            if (c != '|' && c != '-' && c != ':' && c != ' ' && c != '\t') return false;
        }
        return line.find('-') != std::string_view::npos;
    }

    [[nodiscard]] static std::vector<std::string> SplitTableCells(std::string_view line) {
        std::vector<std::string> cells;
        std::string_view s = Trim(line);
        if (!s.empty() && s.front() == '|') s.remove_prefix(1);
        if (!s.empty() && s.back() == '|') s.remove_suffix(1);

        size_t pos = 0;
        while (pos <= s.size()) {
            size_t next = s.find('|', pos);
            std::string_view cell = (next == std::string_view::npos) ? s.substr(pos) : s.substr(pos, next - pos);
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

        for (size_t i = 0; i < line.size(); ) {
            if (!inCode && !inBold && line.at(i) == '\x5b') {
                size_t closeBracket = line.find('\x5d', i + 1);
                if (closeBracket != std::string_view::npos && closeBracket + 1 < line.size() && line.at(closeBracket + 1) == '(') {
                    size_t closeParen = line.find(')', closeBracket + 2);
                    if (closeParen != std::string_view::npos) {
                        if (!current.empty()) {
                            spans.push_back({ std::move(current), "", false, false });
                            current.clear();
                        }
                        std::string linkText(line.substr(i + 1, closeBracket - (i + 1)));
                        std::string linkUrl(line.substr(closeBracket + 2, closeParen - (closeBracket + 2)));
                        spans.push_back({ std::move(linkText), std::move(linkUrl), false, false });
                        i = closeParen + 1;
                        continue;
                    }
                }
            }

            if (!inCode && i + 1 < line.size() && line.at(i) == '*' && line.at(i + 1) == '*') {
                if (!current.empty()) {
                    spans.push_back({ std::move(current), "", inBold, false });
                    current.clear();
                }
                inBold = !inBold;
                i += 2;
            } else if (!inBold && line.at(i) == '`') {
                if (!inCode) {
                    size_t nextTick = line.find('`', i + 1);
                    if (nextTick != std::string_view::npos) {
                        if (!current.empty()) {
                            spans.push_back({ std::move(current), "", false, false });
                            current.clear();
                        }
                        std::string codeContent(line.substr(i + 1, nextTick - (i + 1)));
                        if (codeContent.empty()) codeContent = " ";
                        spans.push_back({ std::move(codeContent), "", false, true });
                        i = nextTick + 1;
                        continue;
                    }
                }
                current.push_back(line.at(i));
                i += 1;
            } else {
                current.push_back(line.at(i));
                i += 1;
            }
        }
        if (!current.empty()) {
            spans.push_back({ std::move(current), "", inBold, inCode });
        }
        return spans;
    }

    [[nodiscard]] static std::vector<std::vector<MdSpan>> WrapSpans(ShawarmaUI::Context& ctx, std::string_view rawText, int maxWidthPx) {
        std::vector<std::vector<MdSpan>> resultLines;
        if (rawText.empty()) {
            resultLines.emplace_back();
            return resultLines;
        }

        auto spans = ParseInlineSpans(rawText);
        float avgCharW = std::max(5.5f, 6.9f * ctx.dpiScale);
        size_t maxChars = std::max<size_t>(16, static_cast<size_t>(maxWidthPx / avgCharW));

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
                char c = (i < sp.text.size()) ? sp.text.at(i) : '\0';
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
                                currentLine.back().text += token;
                            } else {
                                currentLine.push_back({ token, "", sp.bold, sp.code });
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

    static bool TryParseNumberedList(std::string_view line, size_t firstNonSpace, std::string& outFormatted) {
        size_t pos = firstNonSpace;
        while (pos < line.size() && std::isdigit(static_cast<unsigned char>(line.at(pos)))) {
            ++pos;
        }
        if (pos > firstNonSpace && pos + 1 < line.size() &&
            (line.at(pos) == '.' || line.at(pos) == ')') && line.at(pos + 1) == ' ') {
            outFormatted = std::string(line.substr(firstNonSpace, pos - firstNonSpace + 1));
            outFormatted.append("  ");
            outFormatted.append(line.substr(pos + 2));
            return true;
        }
        return false;
    }

    [[nodiscard]] static std::vector<MdBlock> ParseDocument(std::string_view content) {
        std::vector<MdBlock> outBlocks;
        outBlocks.reserve(content.size() / 48 + 16);

        size_t pos = 0;
        bool inCodeBlock = false;

        while (pos <= content.size()) {
            size_t next = content.find('\n', pos);
            std::string_view rawLine = (next == std::string_view::npos) ? content.substr(pos) : content.substr(pos, next - pos);
            std::string_view line = TrimRight(rawLine);

            if (line.rfind("```", 0) == 0) {
                inCodeBlock = !inCodeBlock;
                if (!inCodeBlock) outBlocks.push_back({ MdBlock::Empty, "", {}, false, 0 });
            } else if (inCodeBlock) {
                outBlocks.push_back({ MdBlock::CodeBlock, line.empty() ? " " : std::string(line), {}, false, 0 });
            } else if (line.empty()) {
                outBlocks.push_back({ MdBlock::Empty, "", {}, false, 0 });
            } else if (IsTableSeparatorLine(line)) {
                if (!outBlocks.empty() && outBlocks.back().type == MdBlock::TableRow) {
                    outBlocks.back().isTableHeader = true;
                }
            } else if (!line.empty() && line.front() == '|' && line.find('|', 1) != std::string_view::npos) {
                outBlocks.push_back({ MdBlock::TableRow, std::string(line), SplitTableCells(line), false, 0 });
            } else if (line == "---" || line == "***" || line == "___") {
                outBlocks.push_back({ MdBlock::Divider, "", {}, false, 0 });
            } else if (line.rfind("### ", 0) == 0) {
                outBlocks.push_back({ MdBlock::H3, std::string(line.substr(4)), {}, false, 0 });
            } else if (line.rfind("## ", 0) == 0) {
                outBlocks.push_back({ MdBlock::H2, std::string(line.substr(3)), {}, false, 0 });
            } else if (line.rfind("# ", 0) == 0) {
                outBlocks.push_back({ MdBlock::H1, std::string(line.substr(2)), {}, false, 0 });
            } else if (line.rfind("> ", 0) == 0) {
                outBlocks.push_back({ MdBlock::Quote, std::string(line.substr(2)), {}, false, 0 });
            } else {
                size_t firstNonSpace = line.find_first_not_of(" \t");
                std::string numberedText;
                if (firstNonSpace != std::string_view::npos &&
                    (line.compare(firstNonSpace, 2, "- ") == 0 || line.compare(firstNonSpace, 2, "* ") == 0)) {
                    int indent = static_cast<int>(firstNonSpace / 2);
                    std::string bullet = (indent > 0) ? "◦  " : "•  ";
                    bullet.append(line.substr(firstNonSpace + 2));
                    outBlocks.push_back({ MdBlock::ListItem, std::move(bullet), {}, false, indent });
                } else if (firstNonSpace != std::string_view::npos && TryParseNumberedList(line, firstNonSpace, numberedText)) {
                    int indent = static_cast<int>(firstNonSpace / 2);
                    outBlocks.push_back({ MdBlock::ListItem, std::move(numberedText), {}, false, indent });
                } else {
                    outBlocks.push_back({ MdBlock::Paragraph, std::string(line), {}, false, 0 });
                }
            }

            if (next == std::string_view::npos) break;
            pos = next + 1;
        }
        return outBlocks;
    }

    static void RenderFormattedLine(ShawarmaUI::Context& ctx, const std::vector<MdSpan>& spans,
                                    ShawarmaUI::Color baseColor, bool forceBold = false) {
        if (spans.empty()) {
            ctx.Text("");
            return;
        }

        int startY = ctx.GetCursorY();
        int spacingPx = static_cast<int>(std::round(ctx.style.itemSpacingX * ctx.dpiScale));

        for (size_t i = 0; i < spans.size(); ++i) {
            const auto& sp = spans.at(i);
            ShawarmaUI::Color col = baseColor;
            bool isBold = forceBold || sp.bold;

            if (!sp.url.empty()) {
                col = ShawarmaUI::Color(89, 173, 250);
                ctx.TextColored(col, sp.text, true);
                std::string tip = "Abrir link: ";
                tip.append(sp.url);
                ctx.Tooltip(tip);
                if (ctx.IsItemClicked(0)) {
                    std::wstring wUrl = ShawarmaUI::Context::Utf8ToWide(sp.url);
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

    static void RenderRow(ShawarmaUI::Context& ctx, const MdVisualRow& row, bool isMatch, bool isCurrentMatch) {
        int baseX = ctx.GetCursorX();
        int baseY = ctx.GetCursorY();

        if (isMatch) {
            ShawarmaUI::Color badgeCol = isCurrentMatch ? ctx.style.warning : ctx.style.sliderGrab;
            ctx.SetCursorPos(baseX - static_cast<int>(6 * ctx.dpiScale), baseY);
            ctx.TextColored(badgeCol, isCurrentMatch ? "▶" : "•", true);
            ctx.SetCursorPos(baseX + static_cast<int>(8 * ctx.dpiScale), baseY);
        }

        switch (row.type) {
            case MdBlock::Empty:
                break;

            case MdBlock::Divider:
                ctx.SetCursorPos(baseX, baseY + static_cast<int>(4 * ctx.dpiScale));
                ctx.Separator();
                break;

            case MdBlock::H1:
                RenderFormattedLine(ctx, row.spans, ctx.style.sliderGrab, true);
                if (row.isH1LastLine) {
                    ctx.SetCursorPos(baseX, baseY + row.heightPx - static_cast<int>(6 * ctx.dpiScale));
                    ctx.Separator();
                }
                break;

            case MdBlock::H2:
                RenderFormattedLine(ctx, row.spans, ctx.style.success, true);
                break;

            case MdBlock::H3:
                RenderFormattedLine(ctx, row.spans, ctx.style.warning, true);
                break;

            case MdBlock::Quote:
                ctx.TextColored(ctx.style.sliderGrab, "▌", true);
                ctx.SetCursorPos(ctx.GetCursorX() + static_cast<int>(14 * ctx.dpiScale), baseY);
                RenderFormattedLine(ctx, row.spans, ctx.style.textDim, false);
                break;

            case MdBlock::CodeBlock:
                if (!row.spans.empty()) {
                    std::string codeLine = "  ";
                    codeLine.append(row.spans.front().text);
                    ctx.TextColored(ctx.style.sliderGrab, codeLine, false);
                }
                break;

            case MdBlock::TableRow: {
                int cols = static_cast<int>(row.tableCells.size());
                if (cols > 0) {
                    ctx.Columns(cols);
                    for (int c = 0; c < cols; ++c) {
                        ShawarmaUI::Color cellCol = row.isTableHeader ? ctx.style.sliderGrab : ctx.style.text;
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

            case MdBlock::ListItem:
                ctx.SetCursorPos(ctx.GetCursorX() + static_cast<int>((8 + row.indentLevel * 18) * ctx.dpiScale), baseY);
                RenderFormattedLine(ctx, row.spans, ctx.style.text, false);
                break;

            case MdBlock::Paragraph:
            default:
                RenderFormattedLine(ctx, row.spans, ctx.style.text, false);
                break;
        }

        ctx.SetCursorPos(baseX, baseY + row.heightPx);
    }
};
