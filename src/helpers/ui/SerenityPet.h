#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// All calls run on the radio loop. Only Save survives reboot.
struct SerenityPet {
  struct Save {
    uint32_t version = 1, id = 0, age = 0, events = 0;
    uint8_t enabled = 0, hosting = 0, colour = 0, food = 75, happy = 75, dirt = 0;
  } s;
  struct Trip {
    uint8_t key[32] = {};
    uint32_t tx = 0, id = 0;
    bool matches(const uint8_t* who, uint32_t t, uint32_t f) const {
      return tx == t && id == f && !memcmp(who, key, 32);
    }
    void set(const uint8_t* who, uint32_t t, uint32_t f) {
      memcpy(key, who, 32);
      tx = t;
      id = f;
    }
  } dest, host;
  enum Phase { Home, Request, Commit, Away, Recall, Uncertain } phase = Home;
  enum Visitor { Empty, Reserved, Present, Returned } visitor = Empty;
  uint32_t due = 0, expiry = 0, minute = 0, lastReply = 0;
  unsigned attempts = 0, guestStage = 0, guestColour = 0;
  bool sleeping = false, dirty = false;
  char name[24] = "Serenity", guest[24] = {};
  const char* result = "Home";
#ifdef PET_COLOR
  static constexpr char mode = 'C';
#else
  static constexpr char mode = 'M';
#endif
  unsigned stage() const { return s.age < 60 ? 0 : s.age < 360 ? 1 : s.age < 4320 ? 2 : 3; }
  const char* life() const {
    return s.age < 5      ? "Egg"
           : stage() == 0 ? "Fry"
           : stage() == 1 ? "Young"
           : stage() == 2 ? "Adult"
                          : "Elder";
  }
  bool visible() const { return phase == Home || phase == Request; }
  void feed() {
    if (sleeping || !visible()) return;
    s.food = s.food > 80 ? 100 : s.food + 20;
    s.happy = s.happy > 95 ? 100 : s.happy + 5;
    dirty = true;
  }
  void activity() {
    if (s.enabled && ++s.events % 10 == 0) feed();
  }
  void tick(uint32_t now, uint32_t utc, int offset) {
    unsigned hour = ((utc + offset * 60) / 3600) % 24;
    sleeping = utc >= 1735689600UL && (hour >= 21 || hour < 7);
    if (!s.enabled) {
      minute = now;
      return;
    }
    while (now - minute >= 60000) {
      minute += 60000;
      ++s.age;
      if (s.age % 15 == 0) {
        if (!sleeping && s.food) --s.food;
        if (s.age % 60 == 0 && s.dirt < 5) ++s.dirt;
        if ((!s.food || s.dirt) && s.happy) --s.happy;
      }
      if (s.age % 5 == 0) dirty = true;
    }
    if (visitor != Empty && int32_t(now - expiry) >= 0) visitor = Empty;
  }
  void setName(const char* node) {
    size_t length = strnlen(node, sizeof(name) - 1);
    while (length && ((unsigned char)node[length] & 0xc0) == 0x80) --length;
    memcpy(name, node, length);
    name[length] = 0;
    for (char* p = name; *p; p++)
      if (*p == '|' || (unsigned char)*p < 32) *p = '_';
    if (!name[0]) strcpy(name, "Serenity");
  }
  void start(const uint8_t* key, uint32_t tx, uint32_t now) {
    dest.set(key, tx, s.id);
    phase = Request;
    due = now;
    attempts = 0;
    result = "Requesting";
  }
  void recall(uint32_t now) {
    phase = Recall;
    due = now;
    attempts = 0;
    result = "Recalling";
  }
  template <class Send>
  void poll(uint32_t now, Send send) {
    if ((phase != Request && phase != Commit && phase != Recall) || int32_t(now - due) < 0) return;
    if (attempts >= 4) {
      if (phase == Request) {
        phase = Home;
        result = "No reply";
      } else {
        phase = Uncertain;
        result = "Unconfirmed - retry recall";
      }
      return;
    }
    char buf[112];
    if (phase == Request) snprintf(buf, sizeof buf, "LFG1|REQ|%u|%u|%u|%s", dest.tx, dest.id, stage(), name);
    // Extended appearance is required by Aquarium RX. Classic DX reads the first colour.
    if (phase == Commit)
      snprintf(buf, sizeof buf, "LFG1|COMMIT|%u|%u|%c|%u|6|6|65535", dest.tx, dest.id, mode, s.colour);
    if (phase == Recall) snprintf(buf, sizeof buf, "LFG1|RECALL|%u|%u", dest.tx, dest.id);
    due = now + (12000UL << attempts++);
    send(dest.key, buf);
  }
  static bool number(const char* p, uint32_t& out) {
    if (!p || !*p) return false;
    out = 0;
    for (; *p; p++) {
      unsigned d = *p - '0';
      if (d > 9 || out > (UINT32_MAX - d) / 10) return false;
      out = 10 * out + d;
    }
    return true;
  }
  template <class Send>
  bool receive(const uint8_t* key, const char* msg, uint32_t now, Send send) {
    if (!s.enabled || !msg || strncmp(msg, "LFG1|", 5) || strlen(msg) >= 160) return false;
    char b[160];
    strcpy(b, msg);
    char* f[18] = {b};
    unsigned n = 1;
    for (char* p = b; *p; p++)
      if (*p == '|') {
        if (n == 18 || !p[1] || p[1] == '|') return false;
        *p = 0;
        f[n++] = p + 1;
      }
    uint32_t t, id;
    if (n < 4 || !number(f[2], t) || !number(f[3], id)) return false;
    auto is = [&](const char* v) { return !strcmp(v, f[1]); };
    if (is("ACK") || is("ARRIVED") || is("RETURN") || is("BUSY")) {
      if (phase == Home || !dest.matches(key, t, id)) return true;
      if (is("ACK") && phase == Request) {
        phase = Commit;
        result = "Sending";
        attempts = 0;
        due = now;
      } else if (is("BUSY") && phase == Request) {
        phase = Home;
        result = "Host busy";
      } else if (is("ARRIVED") && (phase == Commit || phase == Uncertain)) {
        phase = Away;
        result = "Visiting";
      } else if (is("RETURN")) {
        phase = Home;
        result = n >= 6 && !strcmp(f[5], "AQUARIUM1") ? "Aquarium saved a copy"
                 : n >= 6 && !strcmp(f[5], "CANCEL1") ? "Visit cancelled"
                                                      : "Returned";
      }
      return true;
    }
    bool same = visitor != Empty && host.matches(key, t, id);
    auto reply = [&](const char* verb) {
      if (lastReply && now - lastReply < 800 && !strcmp(verb, "BUSY")) return;
      lastReply = now;
      char out[80];
      snprintf(out, sizeof out, "LFG1|%s|%u|%u%s", verb, t, id,
               !strcmp(verb, "RETURN") ? (mode == 'C' ? "|C" : "|M") : "");
      send(key, out);
    };
    if (is("REQ")) {
      uint32_t st;
      if (n < 5 || !number(f[4], st) || st > 3) return false;
      if (same && visitor == Returned) {
        reply("RETURN");
        return true;
      }
      if (!same) {
        if (!s.hosting || sleeping || visitor == Reserved || visitor == Present) {
          reply("BUSY");
          return true;
        }
        host.set(key, t, id);
        guestStage = st;
        guestColour = 0;
        snprintf(guest, sizeof guest, "%.23s", n > 5 ? f[5] : "DX Fish");
        visitor = Reserved;
        expiry = now + 300000;
      }
      reply("ACK");
    } else if (is("COMMIT")) {
      if (!same) return true;
      if (visitor == Returned) {
        reply("RETURN");
        return true;
      }
      uint32_t c = 0;
      if (n != 4 && (n < 6 || (strcmp(f[4], "M") && strcmp(f[4], "C")) || !number(f[5], c) || c > 6))
        return false;
      guestColour = (n >= 6 && !strcmp(f[4], "C") && c < 6) ? c : 4;
      visitor = Present;
      expiry = now + 86400000;
      reply("ARRIVED");
    } else if (is("RECALL")) {
      if (same) {
        visitor = Returned;
        expiry = now + 300000;
        reply("RETURN");
      }
    } else
      return false;
    return true;
  }
};
extern SerenityPet pet;
