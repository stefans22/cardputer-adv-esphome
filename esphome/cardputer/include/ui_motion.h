// Movement of the selection bar, the tab marker and the content after a tab change. No ESPHome headers (host tests).
// The display draws every frame in several passes, so drawing never reads the clock: it asks for a pose, and only
// tick() moves the time on. A frame that sees a new target before the next tick shows the first step of the movement.
#pragma once
#include <cstdint>
#include "ui_state.h"

namespace ui {

// Where the moving parts are in one frame
struct Pose {
  float tab = 0;  // tab marker, in tabs
  float bar = 0;  // selection bar, in rows of the list on the display
  int slide = 0;  // horizontal offset of the content in px
};

class Motion {
 public:
  static constexpr uint32_t LIST_MS = 120, TAB_MS = 160, FRAME_MS = 33;  // FRAME_MS: about one frame
  static constexpr int SLIDE_PX = 24;

  // Selection bar of the current view: rows on the display, not in the list. Another list or page gets another key,
  // the bar jumps there.
  struct Bar {
    int key = 0, row = 0;
    bool operator==(const Bar &o) const { return key == o.key && row == o.row; }
  };
  static Bar bar_of(const State &s) {
    switch (s.view) {
      case View::Favorites: return {s.tiles() ? 1 : 2, s.cursor};
      case View::Control: return {3, s.row < s.rows().size() ? s.row : 0};  // as State::selected_row
      case View::Search: return {4, int(s.hit_cursor < 4 ? s.hit_cursor : 3)};  // scrolls, four rows
      case View::Music:
        if (s.player_list) return {5 + int(s.list_cursor / State::ROWS), int(s.list_cursor % State::ROWS)};
        [[fallthrough]];
      default: return {};
    }
  }
  static int tab_of(const State &s) { return s.bluetooth_typing() ? 4 : s.tab_index(); }
  // Everything in its place, without movement
  static Pose rest(const State &s) { return {float(tab_of(s)), float(bar_of(s).row), 0}; }

  // Pose for this frame. animate = false: jump to the target, also in the middle of a movement.
  Pose pose(const State &s, bool animate) {
    const int tab = tab_of(s);
    const Bar bar = bar_of(s);
    if (!animate || tab_ < 0) {
      settle_(s);
      return now_;
    }
    jump_(bar);
    Pose p = now_;
    if (tab != tab_) {
      const float e = ease_(FRAME_MS, TAB_MS);
      p.tab += (tab - p.tab) * e;
      p.slide = slide_(direction_(tab_, tab), e);
      waiting_ = true;
    }
    if (bar.row != bar_.row) {
      p.bar += (bar.row - p.bar) * ease_(FRAME_MS, LIST_MS);
      waiting_ = true;
    }
    return p;
  }

  // True while there are frames to draw
  bool active() const { return waiting_ || tab_moves_ || bar_moves_; }

  // Moves on to the time now_ms; a new target starts from where the parts are
  void tick(const State &s, uint32_t now_ms) {
    if (tab_ < 0) return settle_(s);
    const uint32_t shown = waiting_ ? 2 * FRAME_MS : FRAME_MS;  // the first step may be on the display already
    const int tab = tab_of(s);
    const Bar bar = bar_of(s);
    waiting_ = false;
    jump_(bar);
    if (tab != tab_) {
      direction_now_ = direction_(tab_, tab);
      tab_from_ = now_.tab;
      tab_start_ = now_ms - shown;
      tab_ = tab;
      tab_moves_ = true;
    }
    if (bar.row != bar_.row) {
      bar_from_ = now_.bar;
      bar_start_ = now_ms - shown;
      bar_moves_ = true;
    }
    bar_ = bar;
    if (tab_moves_) {
      const float e = ease_(now_ms - tab_start_, TAB_MS);
      now_.tab = tab_from_ + (tab_ - tab_from_) * e;
      now_.slide = slide_(direction_now_, e);
      tab_moves_ = e < 1;
    }
    if (bar_moves_) {
      const float e = ease_(now_ms - bar_start_, LIST_MS);
      now_.bar = bar_from_ + (bar_.row - bar_from_) * e;
      bar_moves_ = e < 1;
    }
  }

 private:
  // Fast start, soft end (cubic)
  static float ease_(uint32_t ms, uint32_t duration) {
    if (ms >= duration) return 1;
    const float left = 1 - float(ms) / duration;
    return 1 - left * left * left;
  }
  static int slide_(int direction, float e) { return int(direction * SLIDE_PX * (1 - e)); }
  // The way Tab goes: from the last tab forward to the first one
  static int direction_(int from, int to) {
    const int d = to - from;
    return d == -4 || (d > 0 && d < 4) ? 1 : -1;
  }
  // Another list or page: the bar is there at once
  void jump_(const Bar &bar) {
    if (bar.key == bar_.key) return;
    bar_ = bar;
    now_.bar = bar.row;
    bar_moves_ = false;
  }
  void settle_(const State &s) {
    tab_ = tab_of(s);
    bar_ = bar_of(s);
    now_ = rest(s);
    waiting_ = tab_moves_ = bar_moves_ = false;
  }

  Pose now_;
  int tab_ = -1, direction_now_ = 1;  // -1: nothing drawn yet
  Bar bar_;
  float tab_from_ = 0, bar_from_ = 0;
  uint32_t tab_start_ = 0, bar_start_ = 0;
  bool waiting_ = false;  // a frame has shown a target that tick() does not know yet
  bool tab_moves_ = false, bar_moves_ = false;
};

inline Motion &motion() {
  static Motion m;
  return m;
}

}  // namespace ui
