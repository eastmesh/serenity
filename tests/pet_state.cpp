// g++ -std=c++17 -Isrc/helpers/ui tests/pet_state.cpp -o /tmp/pet-state && /tmp/pet-state
#include "SerenityPet.h"
#include <cassert>
#include <string>
int main() {
  SerenityPet p;
  p.s.enabled = 1;
  p.minute = UINT32_MAX - 1000;
  p.tick(59000, 0, 0);
  assert(p.s.age == 1);
  p.tick(299000, 0, 0);
  assert(!strcmp(p.life(), "Fry"));
  p.tick(3599000, 0, 0);
  assert(!strcmp(p.life(), "Young"));
  p.tick(21599000, 0, 0);
  assert(!strcmp(p.life(), "Adult"));
  p.tick(259199000, 0, 0);
  assert(!strcmp(p.life(), "Elder"));
  p.tick(259199000, 1735689600 + 20 * 3600, 60);
  assert(p.sleeping);
  p.s.food = 10;
  for (int i = 0; i < 10; i++) p.activity();
  assert(p.s.food == 10);
  p.tick(259199000, 1735689600 + 7 * 3600, 0);
  assert(!p.sleeping && p.s.food == 10);
  for (int i = 0; i < 10; i++) p.activity();
  assert(p.s.food == 30);
  std::string out;
  auto send = [&](const uint8_t*, const char* msg) { out = msg; };
  uint8_t a[32] = {2}, b[32] = {9};
  p.receive(a, "LFG1|REQ|3|4|2|test", 1000, send);
  assert(out == "LFG1|BUSY|3|4");
  p.s.hosting = 1;
  p.receive(a, "LFG1|REQ|3|4|2|test", 2000, send);
  assert(out == "LFG1|ACK|3|4");
  p.receive(b, "LFG1|REQ|3|4|2|test", 3000, send);
  assert(out == "LFG1|BUSY|3|4");
  p.receive(a, "LFG1|COMMIT|3|4", 4000, send);
  assert(out == "LFG1|ARRIVED|3|4");
  p.receive(a, "LFG1|COMMIT|3|4", 5000, send);
  assert(out == "LFG1|ARRIVED|3|4");
  p.receive(a, "LFG1|RECALL|3|4", 6000, send);
  p.receive(a, "LFG1|COMMIT|3|4", 7000, send);
  assert(out.find("LFG1|RETURN|3|4") == 0 && p.visitor == p.Returned);
  p.s.id = 42;
  p.start(a, 18, 8000);
  for (unsigned i = 0; i < 5; i++) p.poll(p.due, send);
  assert(p.phase == p.Home);
  p.start(a, 19, 9000);
  p.receive(a, "LFG1|ACK|19|42", 10000, send);
  for (unsigned i = 0; i < 5; i++) p.poll(p.due, send);
  assert(p.phase == p.Uncertain);
  p.recall(200000);
  p.receive(b, "LFG1|RETURN|19|42|C", 201000, send);
  assert(p.phase == p.Recall);
  p.receive(a, "LFG1|RETURN|19|42|C|CANCEL1", 202000, send);
  assert(p.phase == p.Home && !strcmp(p.result, "Visit cancelled"));
  p.setName("1234567890123456789012é|bad");
  assert(strlen(p.name) == 22);
}
