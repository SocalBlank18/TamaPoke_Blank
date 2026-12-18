#include "tower.h"
#include <Arduino.h>
#include <string.h>
#include "dex.h"
#include "pet.h"
#include "trainers.h"

bool towerEligible(int16_t d) {
  if (d < 1 || d > DEX_COUNT) return false;
  const DexEntry &e = DEX_TBL[d];
  if (e.evolvesTo || e.rarity == R_LEGENDARIO) return false;
  int bst = e.bHp + e.bAtk + e.bDef + e.bSpe + e.bSpA + e.bSpD;
  return bst >= TOWER_MIN_BST;
}

bool towerIsBoss(uint16_t battle) { return battle && battle % TOWER_SET == 0; }

uint8_t towerIv(uint16_t battle) {
  if (towerIsBoss(battle)) return HARD_IV;
  uint16_t up = battle ? battle - 1 : 0;
  uint16_t iv = EASY_IV + up;
  return (uint8_t)(iv > HARD_IV ? HARD_IV : iv);
}

static bool shown(int16_t d) { return regionAvailable(regionOfDex(d)); }

void towerFoe(uint16_t battle, TowerFoe &out) {
  memset(&out, 0, sizeof(out));
  out.level = TOWER_LEVEL;
  out.iv = towerIv(battle);
  out.boss = towerIsBoss(battle);
  out.hardAi = out.boss || battle > TOWER_SET;

  if (out.boss) {
    // Champions whose whole team can be drawn come first.
    uint8_t ok[GYM_REGIONS], n = 0;
    for (uint8_t r = 0; r < GYM_REGIONS; r++) {
      const Trainer &c = TRAINER_SETS[r].list[TRAINER_COUNT - 1];
      bool all = c.count >= TOWER_TEAM;
      for (uint8_t k = c.count - TOWER_TEAM; all && k < c.count; k++)
        all = shown(c.team[k].dex);
      if (all) ok[n++] = r;
    }
    uint8_t r = n ? ok[random(n)] : (uint8_t)random(GYM_REGIONS);
    const Trainer &c = TRAINER_SETS[r].list[TRAINER_COUNT - 1];
    snprintf(out.name, sizeof(out.name), "%s", c.name);
    // Their last three are their aces.
    for (uint8_t k = 0; k < TOWER_TEAM; k++)
      out.dex[out.n++] = c.team[c.count - TOWER_TEAM + k].dex;
    return;
  }

  // Count first, then draw by index: no pool array, and every eligible
  // species is equally likely.
  bool useShown = true;
  uint16_t pool = 0;
  for (int16_t d = 1; d <= DEX_COUNT; d++) if (towerEligible(d) && shown(d)) pool++;
  if (pool < TOWER_TEAM * 2) {           // too few sprites on the card: use them all
    useShown = false;
    pool = 0;
    for (int16_t d = 1; d <= DEX_COUNT; d++) if (towerEligible(d)) pool++;
  }
  while (out.n < TOWER_TEAM) {
    uint16_t pick = (uint16_t)random(pool);
    int16_t got = 0;
    for (int16_t d = 1; d <= DEX_COUNT && !got; d++)
      if (towerEligible(d) && (!useShown || shown(d)) && pick-- == 0) got = d;
    bool dup = false;
    for (uint8_t k = 0; k < out.n; k++) dup |= out.dex[k] == got;
    if (got && !dup) out.dex[out.n++] = got;
  }
}
