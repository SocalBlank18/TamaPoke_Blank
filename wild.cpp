#include "wild.h"
#include <Arduino.h>
#include "dex.h"
#include "moves.h"
#include "pet.h"

// Which species evolves INTO each one. Built once; 0 = nothing does.
static uint16_t parentOf(int16_t d) {
  static uint16_t parent[DEX_COUNT + 1];
  static bool built = false;
  if (!built) {
    for (int16_t p = 1; p <= DEX_COUNT; p++) {
      uint16_t c = DEX_TBL[p].evolvesTo;
      if (c >= 1 && c <= DEX_COUNT && !parent[c]) parent[c] = (uint16_t)p;
    }
    built = true;
  }
  return (d >= 1 && d <= DEX_COUNT) ? parent[d] : 0;
}

uint8_t wildLevel(uint8_t petLevel) {
  int l = (int)petLevel - 2 - (int)random(6);
  if (l < 2) l = 2 + (int)random(3);
  if (l > MAX_LEVEL) l = MAX_LEVEL;
  return (uint8_t)l;
}

uint16_t wildWeight(int16_t d, uint8_t level, bool night) {
  if (d < 1 || d > DEX_COUNT) return 0;
  const DexEntry &e = DEX_TBL[d];
  uint16_t w;
  switch (e.rarity) {
    case R_COMUN: w = WILD_W_COMMON; break;
    case R_RARO: w = WILD_W_RARE; break;
    case R_LEGENDARIO: w = WILD_W_LEGEND; break;
    default: {
      // An evolved form, once the wild one is old enough to have evolved.
      // Forms nothing points at (Eevee's other branches) stay egg-only.
      uint16_t p = parentOf(d);
      if (!p || !DEX_TBL[p].evolveLevel || level < DEX_TBL[p].evolveLevel) return 0;
      w = WILD_W_EVOLVED;
    }
  }
  if (night && (e.type1 == T_GHOST || e.type1 == T_DARK ||
                e.type2 == T_GHOST || e.type2 == T_DARK)) w *= WILD_NIGHT_MULT;
  return w;
}

static bool shown(int16_t d) { return regionAvailable(regionOfDex(d)); }

bool wildRoll(uint8_t petLevel, bool night, Wild &out) {
  out = Wild();
  out.level = wildLevel(petLevel);
  // Two passes: total, then draw. With too few sprites, use the whole dex.
  for (int pass = 0; pass < 2; pass++) {
    bool needShown = pass == 0;
    uint32_t total = 0;
    for (int16_t d = 1; d <= DEX_COUNT; d++)
      if (!needShown || shown(d)) total += wildWeight(d, out.level, night);
    if (!total) continue;
    uint32_t pick = (uint32_t)random((long)total);
    for (int16_t d = 1; d <= DEX_COUNT; d++) {
      if (needShown && !shown(d)) continue;
      uint16_t w = wildWeight(d, out.level, night);
      if (pick < w) { out.dex = d; break; }
      pick -= w;
    }
    break;
  }
  if (!out.dex) return false;
  // IVs roll like an egg's, 8..31; legendaries get three perfect, as in the games.
  uint8_t *iv[4] = { &out.ivAtk, &out.ivDef, &out.ivSpe, &out.ivHp };
  for (auto p : iv) *p = (uint8_t)(8 + random(24));
  if (DEX_TBL[out.dex].rarity == R_LEGENDARIO) {
    uint8_t skip = (uint8_t)random(4);
    for (uint8_t i = 0; i < 4; i++) if (i != skip) *iv[i] = 31;
  }
  out.shiny = random(WILD_SHINY) == 0;
  return true;
}

uint8_t wildCatchRate(int16_t d) {
  if (d < 1 || d > DEX_COUNT) return 0;
  switch (DEX_TBL[d].rarity) {
    case R_COMUN: return 190;
    case R_RARO: return 90;
    case R_LEGENDARIO: return 15;
    default: return 60;
  }
}

uint16_t wildCatchChance(int16_t d, uint16_t hp, uint16_t maxHp, uint8_t ailment) {
  if (!maxHp) return 0;
  if (hp > maxHp) hp = maxHp;
  // Gen 3: a = (3*max - 2*hp) * rate / (3*max), times 2 asleep or frozen and
  // 1.5 for the other statuses. Out of 255; here out of 1000.
  uint32_t a = (uint32_t)(3 * maxHp - 2 * hp) * wildCatchRate(d) * 1000 / (3 * (uint32_t)maxHp);
  if (ailment == AIL_SLEEP || ailment == AIL_FREEZE) a = a * 2;
  else if (ailment == AIL_PARA || ailment == AIL_BURN || ailment == AIL_POISON) a = a * 3 / 2;
  a /= 255;
  return (uint16_t)(a > 1000 ? 1000 : a);
}

uint8_t wildThrow(uint16_t chance) {
  if (random(1000) < chance) return 3;
  // A miss still shakes more often the closer it was: each shake passes with
  // the cube root of the chance, as in the games.
  float p = cbrtf(chance / 1000.0f);
  uint8_t s = 0;
  while (s < 2 && random(1000) < (long)(p * 1000)) s++;
  return s;
}
