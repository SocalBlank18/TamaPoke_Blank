#pragma once
#include <stdint.h>

// The Battle Tower: back-to-back fights with a team of three, everyone at
// level 50, until you lose. Only the opponents live here, so they can be tested
// without a screen; the run itself is in TamaPoke.ino with the other battles.
//
//   - a fresh trainer every battle, three fully evolved non-legendaries
//   - they get better: IVs climb from the easy ladder's to perfect by battle 16,
//     and from battle 8 on they choose moves like hard-mode leaders
//   - every 7th battle is a boss: a region's Champion with their last three
//
// Opponents come from regions whose sprites are on the card when there are
// enough of them, so a fight never shows a blank where a creature should be.

#define TOWER_TEAM 3
#define TOWER_LEVEL 50
#define TOWER_SET 7            // battles per set; the last of each is a boss
#define TOWER_MIN_BST 450      // weaker final forms (Unown, Luvdisc...) stay out
#define TOWER_NAME_LEN 12

struct TowerFoe {
  char name[TOWER_NAME_LEN];   // a Champion's name; empty for an ordinary trainer
  uint8_t n;
  int16_t dex[TOWER_TEAM];
  uint8_t level;
  uint8_t iv;
  bool hardAi;
  bool boss;
};

bool towerEligible(int16_t dex);
bool towerIsBoss(uint16_t battle);              // 1-based
uint8_t towerIv(uint16_t battle);
// Draws the opponent for that battle (1-based) with random().
void towerFoe(uint16_t battle, TowerFoe &out);
