#pragma once
#include <Arduino.h>
#include "SerenityPet.h"
#include "DisplayDriver.h"

inline void drawPet(DisplayDriver& d, const char* clock, int unread) {
  int w = d.width(), h = d.height(), z = w >= 240 ? 2 : 1;
  d.setTextSize(z);
  d.setColor(UIColor::primary_txt);
  d.drawTextLeftAlign(3, 2, clock);
  char count[24];
  snprintf(count, sizeof count, "%d new", unread);
  if (unread >= 0) d.drawTextRightAlign(w - 3, 2, count);
  unsigned frame = millis() / 250;
  auto fish = [&](int y, unsigned stage, unsigned colour, bool visitor) {
    int scale = z * (stage >= 2 ? 2 : 1);
    int range = w - 16 * scale;
    int t = ((visitor ? frame + 31 : frame) * 2 * z) % (range * 2);
    bool left = t > range;
    int x = (left ? range * 2 - t : t) + scale;
    if (!visitor && pet.sleeping) {
      x = w / 2 - 6 * scale;
      left = false;
    }
    static const char* rows[] = {"      ###    ", " #  #######  ", " ## ######## ", " ########### ",
                                 " ## ######## ", " #  #######  ", "      ###    "};
#ifdef PET_COLOR
    static const uint16_t palette[] = {0xf986, 0xfc00, 0xffe0, 0x07e0, 0x07ff, 0xf81f};
    d.setColor(palette[colour % 6]);
#else
    d.setColor(UIColor::primary_txt);
#endif
    for (int j = 0; j < 7; j++)
      for (int i = 0; i < 13; i++) {
        if (rows[j][i] != '#' || (i == 9 && j == 2) || (i == 1 && frame % 2 && (j == 1 || j == 5))) continue;
        d.fillRect(x + (left ? 12 - i : i) * scale, y + (j - 3) * scale, scale, scale);
      }
  };
  bool guest = pet.visitor == pet.Present;
  if (pet.visible()) {
    if (pet.s.age < 5)
      d.drawRect(w / 2 - 3 * z, h / 2 - 6 * z, 6 * z, 9 * z);
    else
      fish(guest ? h / 3 : h / 2, pet.stage(), pet.s.colour, false);
  }
  if (guest) fish(2 * h / 3, pet.guestStage, pet.guestColour, true);
  d.setColor(UIColor::primary_txt);
  for (int i = 0; i < pet.s.dirt; i++) d.fillRect(4 + i * 5 * z, h - 13 * z, 2 * z, 2 * z);
  d.drawTextCentered(w / 2, h - 9 * z,
                     pet.sleeping                 ? "Sleeping"
                     : pet.phase == pet.Home      ? pet.life()
                     : pet.phase == pet.Uncertain ? "Retry recall"
                                                  : pet.result);
}
