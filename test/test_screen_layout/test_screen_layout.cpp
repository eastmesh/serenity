#include <gtest/gtest.h>
#include "../../src/helpers/ui/ScreenLayout.h"

namespace {
struct Panel {
  int w,h,size,draws;
  int width() { return w; }
  int height() { return h; }
  void fillRect(int x,int y,int width,int height) {
    EXPECT_GE(x,0);
    EXPECT_GE(y,0);
    EXPECT_GT(width,0);
    EXPECT_GT(height,0);
    EXPECT_LE(x+width,w);
    EXPECT_LE(y+height,h);
    ++draws;
  }
  void setTextSize(int s) { size=s; }
  void drawTextLeftAlign(int x,int y,const char* str) {
    EXPECT_GE(x,0);
    EXPECT_GE(y,0);
    EXPECT_LE(x+6*size*int(strlen(str)),w);
    EXPECT_LE(y+8*size,h);
    ++draws;
  }
  void drawTextRightAlign(int x,int y,const char* str) {
    drawTextLeftAlign(x-6*size*int(strlen(str)),y,str);
  }
  void drawTextCentered(int x,int y,const char* str) {
    drawTextLeftAlign(x-3*size*int(strlen(str)),y,str);
  }
};

TEST(Display, DashboardFitsAtEveryDriftOffset) {
  for (Panel p : {Panel{128,64}, Panel{125,61}, Panel{148,64}, Panel{128,128}}) {
    bool paper=p.w!=128 || p.h!=64;
    screen::Layout layout(p.h,paper);
    for (int i=0;i<35;i++) {
      p.draws=0;
      screen::drawClock(p,layout,paper,paper?0:i%7-3,paper?0:i%5-2,"23:59",true,100,"-100 dBm",32);
      EXPECT_EQ(p.draws,4);
    }
    if (paper) {
      EXPECT_GE(layout.sender,layout.count+8);
      EXPECT_GE(layout.message,layout.sender+8);
      EXPECT_LE(layout.message+8,p.h);
    }
    p.draws=0;
    screen::drawClock(p,layout,paper,0,0,"--:--",false,-1,nullptr,0);
    EXPECT_EQ(p.draws,6);
    for (int i=0;i<35;i++) {
      p.draws=0;
      screen::fullClock(p,"88:88",i%7-3,i%5-2);
      EXPECT_EQ(p.draws,30);
    }
  }
}

TEST(Display, FullClockFitsTDeckTimeFormats) {
  Panel p{320,240};
  for (const char* time : {"1:08am", "12:59pm", "23:59", "--:--"}) {
    p.draws=0;
    screen::fullClock(p,time,0,0);
    EXPECT_GT(p.draws,0);
  }
}

TEST(Display, PaperHomeFitsCompactAndSquarePanels) {
  for (int height : {61, 64, 128}) {
    screen::PaperHome layout(height);
    EXPECT_GE(layout.clock, 17);
    EXPECT_GE(layout.unread - layout.clock, height < 120 ? 16 : 18);
    EXPECT_GE(layout.address - layout.unread, 8);
    EXPECT_LE(layout.address - layout.unread, 13);
    EXPECT_GE(layout.noise - layout.address, 8);
    if (height < 120) {
      EXPECT_LE(layout.noise + 8, height);
    } else {
      EXPECT_GE(layout.footer - layout.noise, 10);
      // Square panel text uses a baseline and adds a 10-unit y offset.
      EXPECT_LE(layout.footer + 10 + 4, height);
    }
  }
}

TEST(Display, NightAndBattery) {
  EXPECT_FALSE(screen::night(-1,22,6));
  EXPECT_TRUE(screen::night(22,22,6));
  EXPECT_TRUE(screen::night(0,22,6));
  EXPECT_FALSE(screen::night(6,22,6));
  EXPECT_TRUE(screen::night(12,10,13));
  EXPECT_FALSE(screen::night(12,10,10));
  EXPECT_EQ(-1,screen::battery(0));
  EXPECT_EQ(0,screen::battery(2900));
  EXPECT_EQ(50,screen::battery(3600));
  EXPECT_EQ(100,screen::battery(4300));
}
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
