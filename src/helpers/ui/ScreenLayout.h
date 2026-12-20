#pragma once
#include <stdint.h>
#include <stdio.h>

namespace screen {
inline bool night(int hour, int start, int end) {
  if (start == end || hour < 0) return false;
  return start < end ? hour >= start && hour < end : hour >= start || hour < end;
}

inline int battery(int mv, int low = 3000, int high = 4200) {
  if (mv <= 0 || high <= low) return -1;
  return mv <= low ? 0 : mv >= high ? 100 : (mv - low) * 100 / (high - low);
}

// Coordinates are logical display units. The square GxEPD uses baselines.
struct Layout {
  int status, clock, count, sender, message;
  Layout(int height, bool paper) {
    bool tall = height >= 120;
    status = tall ? 3 : 1;
    clock = tall ? 35 : (paper ? 11 : 17);
    count = tall ? 56 : (paper ? 29 : height - 12);
    sender = tall ? 78 : 40;
    message = tall ? 96 : 51;
  }
};

// Shared drawing path for monochrome panels and the host rendering tests.
template<class Display>
void drawClock(Display& d, const Layout& layout, bool paper, int dx, int dy,
               const char* time, bool dashboard, int pct, const char* wifi, int unread) {
  const int mid = d.width()/2 + dx;
  d.setTextSize(paper && d.height() < 100 ? 2 : 3);
  d.drawTextCentered(mid, layout.clock + dy, time);
  if (!dashboard) return;
  char line[32] = "--%";
  if (pct >= 0) snprintf(line, sizeof(line), "%d%%", pct);
  d.setTextSize(1);
  d.drawTextLeftAlign(4 + dx, layout.status, line);
  if (wifi && wifi[0]) d.drawTextRightAlign(d.width()-4+dx, layout.status, wifi);
  snprintf(line, sizeof(line), "%d unread", unread);
  d.drawTextCentered(mid, layout.count + dy, line);
}
}
