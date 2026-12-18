#pragma once
#include <stdint.h>
#include "ability_data.h"

// Abilities. Which one a creature has is worked out, like its nature, from its
// species and its IVs -- never stored -- so existing saves have one with no
// migration and it survives evolving, banking, raising and trading. A species
// with two usable abilities gives each creature one of the two.
//
// Pet::ability() and Party::abilityOf() both call abilityFor(), so the live pet
// and the same creature banked cannot disagree.
//
// Every EFFECT is in battle.cpp. An id at or above AB_IMPL_COUNT is shown on
// the card but does nothing here (weather and field abilities -- TamaPoke has
// no weather), and the card says so.

uint8_t abilityFor(int16_t dex, uint8_t ivAtk, uint8_t ivDef, uint8_t ivSpe, uint8_t ivHp);
static inline bool abilityWorks(uint8_t ab) { return ab > AB_NONE && ab < AB_IMPL_COUNT; }
