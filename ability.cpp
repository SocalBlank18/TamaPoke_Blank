#include "ability.h"
#include "dex.h"

uint8_t abilityFor(int16_t dex, uint8_t ivAtk, uint8_t ivDef, uint8_t ivSpe, uint8_t ivHp) {
  if (dex < 1 || dex > DEX_COUNT) return AB_NONE;
  const uint8_t *a = SPECIES_ABILITY[dex];
  if (a[1] == AB_NONE) return a[0];
  // A different mix from natureOf(), so the two are independent of each other.
  uint32_t h = (uint32_t)ivHp | (uint32_t)ivSpe << 8 | (uint32_t)ivDef << 16 |
               (uint32_t)ivAtk << 24;
  h ^= 0x9E3779B9u;
  h ^= h >> 15; h *= 0x2C1B3C6Du;
  h ^= h >> 12; h *= 0x297A2D39u;
  h ^= h >> 15;
  return a[(h >> 7) & 1];
}
