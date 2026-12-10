// Toasts.cpp -- see Toasts.h.

#include "app/gui/Toasts.h"

#include "app/gui/Icons.h"
#include "app/gui/Layout.h"
#include "app/gui/Subprocess.h"
#include "app/gui/Ui.h"
#include "i18n/catalog/Gui.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

namespace msg = spirula::i18n::msg::gui;

namespace gui {

namespace {

constexpr double kShowSeconds = 6.0;
constexpr double kErrorSeconds = 14.0;
constexpr size_t kHistory = 30;
constexpr size_t kLive = 4;

std::string clock_now() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min);
    return b;
}

}  // namespace

void Toasts::push(Kind kind, std::string title, std::string detail, std::function<void()> open,
                  std::string path, const Options& opt) {
    Note n;
    n.id = _next++;
    n.kind = kind;
    n.title = std::move(title);
    if (opt.caps)
        for (char& c : n.title)
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    n.detail = std::move(detail);
    n.when = clock_now();
    n.open = std::move(open);
    n.path = std::move(path);
    n.mark = opt.mark;
    n.glyph = opt.glyph == Icon::Count ? (kind == Kind::Error ? Icon::Error : Icon::Check)
                                      : opt.glyph;
    n.width = opt.width;
    n.dismiss = opt.dismiss;
    n.fit = opt.fit;
    const double seconds = opt.seconds > 0.0
                               ? opt.seconds
                               : (kind == Kind::Error ? kErrorSeconds : kShowSeconds);
    n.until = ImGui::GetTime() + seconds;
    if (opt.replace_previous)
        for (Note& live : _live) live.leaving = true;
    if (opt.remember) {
        _history.push_front(n);
        if (_history.size() > kHistory) _history.pop_back();
        _unseen++;
    }
    _live.push_back(std::move(n));
    // The oldest steps aside for the newest.
    for (size_t i = 0; _live.size() - i > kLive && i < _live.size(); i++) _live[i].leaving = true;
}

void Toasts::draw(ImVec2 corner) {
    const double now = ImGui::GetTime();
    float y = corner.y;
    for (auto it = _live.rbegin(); it != _live.rend(); ++it) {
        Note& n = *it;
        // The text and its mark sit in one box with equal air on all sides;
        // a fitted note carries a smaller mark, so the box stays short.
        const float pad = px(kSpaceM);
        // A fitted note's mark is the height of its line, centred in the box;
        // a job note keeps the larger mark pinned to the box's corner.
        const float line = ImGui::GetTextLineHeight();
        const float fs = ImGui::GetFontSize();
        const float badge = n.mark ? (n.fit ? std::round(line) : std::round(fs * 1.9f)) : 0.0f;
        const float gap = n.mark ? (n.fit ? px(kSpaceS) : px(kSpaceM)) : 0.0f;
        // The title is drawn bold, so it is measured bold.
        ui::PushBold();
        const float title_w = ImGui::CalcTextSize(n.title.c_str()).x;
        ImGui::PopFont();
        const float max_w = ImGui::GetMainViewport()->Size.x * 0.4f;
        // A fitted note is as wide as its text; one long enough to pass the cap
        // wraps like a job note rather than running off the screen.
        const float content_cap = std::max(px(60.0f), max_w - 2.0f * pad);
        const float need = badge + gap + title_w + px(kSpaceXs);
        const float w = n.fit ? std::min(need, content_cap) + 2.0f * pad
                              : std::min(n.width > 0.0f ? px(n.width) : px(380.0f), max_w);
        if (now >= n.until) n.leaving = true;
        ui::Approach(n.slide, n.leaving ? 1.0f : 0.0f, 16.0f, 0.002f);
        ui::Approach(n.alpha, n.leaving ? 0.0f : 1.0f, 16.0f, 0.01f);

        const bool err = n.kind == Kind::Error;
        const ImVec4 tint = err ? kErr : kOk;
        ImGui::SetNextWindowPos(ImVec2(corner.x + n.slide * px(56.0f), y), ImGuiCond_Always,
                                ImVec2(1.0f, 1.0f));
        ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(n.alpha, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, corner_px(12.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_PopupBg));
        char name[40];
        std::snprintf(name, sizeof name, "##toast%llu", (unsigned long long)n.id);
        const bool shown = ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration |
                                                        ImGuiWindowFlags_NoSavedSettings |
                                                        ImGuiWindowFlags_NoFocusOnAppearing |
                                                        ImGuiWindowFlags_NoNav |
                                                        ImGuiWindowFlags_NoMove);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
        if (shown) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float x0 = n.mark ? badge + gap : 0.0f;
            const float close = n.dismiss ? ImGui::GetFrameHeight() : 0.0f;
            const float folder = n.dismiss && !n.path.empty() ? close + px(kSpaceXs) : 0.0f;
            const float text_w =
                ImGui::GetContentRegionAvail().x - x0 - close - folder -
                (n.dismiss ? px(kSpaceXs) : 0.0f);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + x0);
            ImGui::BeginGroup();
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + text_w);
            ui::PushBold();
            ui::TextRaw(n.title);
            ImGui::PopFont();
            ImGui::PopTextWrapPos();
            if (!n.detail.empty())
                ui::TextDisabledRaw(elide_middle(n.detail, text_w).c_str());
            ImGui::EndGroup();
            const float body_h = n.fit ? ImGui::GetItemRectSize().y
                                       : std::max(badge, ImGui::GetItemRectSize().y);
            if (n.mark) {
                // A fitted note centres on its one line; a job note sits in the
                // box's corner, as it always has.
                const ImVec2 c(p.x + 0.5f * badge,
                               n.fit ? p.y + 0.5f * line : p.y + 0.5f * badge);
                dl->AddCircleFilled(c, 0.5f * badge, ImGui::GetColorU32(fade(tint, 0.16f)));
                const float is = std::round(badge * 0.55f);
                draw_icon(dl, n.glyph, ImVec2(c.x - 0.5f * is, c.y - 0.5f * is), is,
                          ImGui::GetColorU32(tint));
            }

            // Dismiss, in the top right corner, and what it made shown in its folder.
            const float right = ImGui::GetWindowPos().x + ImGui::GetWindowWidth();
            ImGui::PushID((int)n.id);
            bool on_close = false;
            if (n.dismiss) {
                if (folder > 0.0f) {
                    ImGui::SetCursorScreenPos(
                        ImVec2(right - px(kSpaceS) - close - folder, p.y - px(4.0f)));
                    if (ui::IconButton(msg::home_recent_show, Icon::Folder, ui::Tone::Ghost, close)) {
                        show_in_folder(n.path);
                        n.leaving = true;
                    }
                    on_close = ImGui::IsItemHovered();
                }
                ImGui::SetCursorScreenPos(ImVec2(right - px(kSpaceS) - close, p.y - px(4.0f)));
                if (ui::IconButton(msg::toast_dismiss, Icon::Close, ui::Tone::Ghost, close))
                    n.leaving = true;
                on_close = on_close || ImGui::IsItemHovered();
            }
            ImGui::PopID();
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + body_h));
            ImGui::Dummy(ImVec2(0.0f, 0.0f));

            // While the pointer rests on it, it stays; a click goes where it points.
            if (ImGui::IsWindowHovered()) {
                n.until = std::max(n.until, now + 1.5);
                if (n.open && !on_close) {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        n.open();
                        n.leaving = true;
                    }
                }
            }
            n.height = ImGui::GetWindowHeight();
        }
        ImGui::End();
        ImGui::PopStyleVar();
        y -= (n.height + px(kSpaceS)) * (1.0f - 0.6f * n.slide * (n.leaving ? 1.0f : 0.0f));
    }
    _live.erase(std::remove_if(_live.begin(), _live.end(),
                               [](const Note& n) { return n.leaving && n.alpha <= 0.0f; }),
                _live.end());
}

}  // namespace gui
