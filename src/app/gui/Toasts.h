#pragma once

// Brief notes in the corner when work ends, and the list of them that the
// status bar's Activity button opens.

#include "app/gui/Icons.h"
#include "imgui.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <string>

namespace gui {

class Toasts {
public:
    enum class Kind { Done, Error };
    // How one note looks and lives. The default is what a finished job has
    // always looked like; a note that is not a job sets its own.
    struct Options {
        bool mark = true;               // the badge in front of the text
        Icon glyph = Icon::Count;       // Count: the kind's own (tick, error)
        double seconds = 0.0;           // 0: the kind's own
        bool remember = true;           // list it in the Activity history
        bool replace_previous = false;  // fade the last one instead of stacking
        bool dismiss = true;            // the close button
        bool fit = false;               // size the box to its text, tighter padding
        bool caps = false;              // upper-case the title's Latin letters
        float width = 0.0f;             // 0: a job note's width
    };
    struct Note {
        uint64_t id = 0;
        Kind kind = Kind::Done;
        std::string title, detail;
        std::string when;               // "14:32"
        std::function<void()> open;     // where a click on it goes; may be empty
        std::string path;               // what it made, to show in its folder; may be empty
        double until = 0.0;             // ImGui time it starts to leave
        float slide = 1.0f, alpha = 0.0f, height = 0.0f;
        bool leaving = false;
        bool mark = true;
        Icon glyph = Icon::Check;
        float width = 0.0f;
        bool dismiss = true;
        bool fit = false;
    };

    void push(Kind kind, std::string title, std::string detail = {},
              std::function<void()> open = {}, std::string path = {},
              const Options& opt = Options{});
    // The live ones, stacked upward from `corner`, the bottom right.
    void draw(ImVec2 corner);

    // Newest first.
    const std::deque<Note>& history() const { return _history; }
    int unseen() const { return _unseen; }
    void mark_seen() { _unseen = 0; }

private:
    std::deque<Note> _live, _history;
    uint64_t _next = 1;
    int _unseen = 0;
};

}  // namespace gui
