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

// The title and page dots end at row 17. The square panel uses scaled
// FreeSans baselines while the shorter panels use the top of each text cell.
struct PaperHome {
  int clock, clockSize, unread, address, noise, footer;
  PaperHome(int height) {
    const bool square = height >= 120;
    clock = square ? 43 : 18;
    clockSize = square ? 3 : 2;
    unread = square ? 63 : 34;
    address = square ? 76 : 43;
    noise = square ? 96 : 52;
    footer = square ? 110 : 0;
  }
};

// Four seven-segment digits, independent of each panel's available fonts.
// Reserve room for OLED drift and, on T-Deck, the optional am/pm suffix.
template<class Display>
void fullClock(Display& d, const char* time, int dx, int dy) {
  static const uint8_t masks[] = {63,6,91,79,102,109,125,7,127,111};
  const char* colon = time + (time[1] == ':' ? 1 : 2);
  const int w = (d.width()-8)/5;
  const int t = w/6;
  const int available = d.height()-6-(colon[3] ? 32 : 0);
  const int h = available < 3*w ? available : 3*w;
  const int y = (available+6-h)/2 + dy;
  const int mid = d.width()/2 + dx - (colon == time+1 ? w/2 : 0);
  for (int i=0; i<4; ++i) {
    if (i==0 && colon==time+1) continue;
    const char c = colon[i<2 ? i-2 : i-1];
    const int bits = c>='0' && c<='9' ? masks[c-'0'] : 64;
    const int x = mid + (i-2)*w + (i<2 ? -t : 2*t);
    const int r = x+w-2*t, half = (h-t)/2;
    if (bits&1)  d.fillRect(x,y,w-t,t);
    if (bits&2)  d.fillRect(r,y,t,half);
    if (bits&4)  d.fillRect(r,y+half,t,half+t);
    if (bits&8)  d.fillRect(x,y+2*half,w-t,t);
    if (bits&16) d.fillRect(x,y+half,t,half+t);
    if (bits&32) d.fillRect(x,y,t,half);
    if (bits&64) d.fillRect(x,y+half,w-t,t);
  }
  d.fillRect(mid-t/2,y+h/3,t,t);
  d.fillRect(mid-t/2,y+2*h/3,t,t);
  if (colon[3]) {
    d.setTextSize(3);
    d.drawTextCentered(d.width()/2,d.height()-30,colon+3);
  }
}

// Shared drawing path for monochrome panels and the host rendering tests.
template<class Display>
void drawClock(Display& d, const Layout& layout, bool paper, int dx, int dy,
               const char* time, bool dashboard, int pct, const char* wifi, int unread) {
  if (!dashboard) return fullClock(d,time,dx,dy);
  const int mid = d.width()/2 + dx;
  d.setTextSize(paper && d.height() < 100 ? 2 : 3);
  d.drawTextCentered(mid, layout.clock + dy, time);
  char line[32] = "--%";
  if (pct >= 0) snprintf(line, sizeof(line), "%d%%", pct);
  d.setTextSize(1);
  d.drawTextLeftAlign(4 + dx, layout.status, line);
  if (wifi && wifi[0]) d.drawTextRightAlign(d.width()-4+dx, layout.status, wifi);
  snprintf(line, sizeof(line), "%d unread", unread);
  d.drawTextCentered(mid, layout.count + dy, line);
}
}
