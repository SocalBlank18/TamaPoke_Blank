#pragma once
#include <stdint.h>

// Natures, and the one stat formula everything uses.
//
// A nature raises one stat by 10% and lowers another by 10%, as in the main
// games: 25 of them, five neutral (the same stat up and down), never HP.
//
// It is NOT stored. It is worked out from the four IVs, which never change once
// a creature exists, so:
//   - every creature already saved has one, with no save migration
//   - it survives evolving, banking, BRING BACK, RAISE and the box untouched
//   - a trade carries it for free (the IVs travel), and both devices agree
// The cost is that it cannot be chosen or changed -- which is also true in the
// games, short of items this one does not have.
//
// Four EQUAL IVs give a neutral nature. Trainers, the Battle Tower and the old
// debug foes all build opponents with equal IVs (EASY_IV / HARD_IV), so their
// difficulty is exactly what it was. A natural creature with four equal IVs is
// about 1 in 14,000 and simply comes out neutral.
//
// pet.cpp and party.cpp used to carry their own copy of the stat formula, kept
// in step by hand. Both call creatureStat() now, so the live pet and a banked
// creature cannot disagree about a stat again.

#define NATURE_COUNT 25

// Order is the games': index / 5 is the stat raised, index % 5 the one lowered.
enum NatStat : int8_t { NS_HP = -1, NS_ATK = 0, NS_DEF, NS_SPE, NS_SPA, NS_SPD, NS_COUNT };

uint8_t natureOf(uint8_t ivAtk, uint8_t ivDef, uint8_t ivSpe, uint8_t ivHp);
bool natureNeutral(uint8_t n);
NatStat natureUp(uint8_t n);      // NS_HP (= none) for a neutral nature
NatStat natureDown(uint8_t n);

// base + level + IV x level / 100 + training, then the nature for that stat.
uint16_t creatureStat(uint8_t base, uint8_t iv, uint16_t lvl, uint8_t tr,
                      uint8_t nature, NatStat which);
