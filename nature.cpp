#include "nature.h"

uint8_t natureOf(uint8_t ivAtk, uint8_t ivDef, uint8_t ivSpe, uint8_t ivHp) {
  if (ivAtk == ivDef && ivDef == ivSpe && ivSpe == ivHp) return 0;   // HARDY
  // A full avalanche hash, so neighbouring IVs land on unrelated natures and
  // all 25 come out about equally often (nature_test measures it).
  uint32_t h = (uint32_t)ivAtk | (uint32_t)ivDef << 8 | (uint32_t)ivSpe << 16 |
               (uint32_t)ivHp << 24;
  h ^= h >> 16; h *= 0x85ebca6bu;
  h ^= h >> 13; h *= 0xc2b2ae35u;
  h ^= h >> 16;
  return (uint8_t)(h % NATURE_COUNT);
}

bool natureNeutral(uint8_t n) { return n / 5 == n % 5; }
NatStat natureUp(uint8_t n) { return natureNeutral(n) ? NS_HP : (NatStat)(n / 5); }
NatStat natureDown(uint8_t n) { return natureNeutral(n) ? NS_HP : (NatStat)(n % 5); }

// The formula pet.cpp documents: TamaPoke's flat base + level, the games' exact
// IV contribution, and training. The nature then scales the result, as in the
// games, rounding down.
uint16_t creatureStat(uint8_t base, uint8_t iv, uint16_t lvl, uint8_t tr,
                      uint8_t nature, NatStat which) {
  uint32_t v = (uint32_t)base + lvl + (uint32_t)iv * lvl / 100 + tr;
  if (which != NS_HP) {
    if (natureUp(nature) == which) v = v * 11 / 10;
    else if (natureDown(nature) == which) v = v * 9 / 10;
  }
  return (uint16_t)v;
}
