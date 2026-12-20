#pragma once
#include <stdint.h>
#include "ability_data.h"

// Abilities. A species has one or two (SPECIES_ABILITY); which of the two a
// creature has is ROLLED AT RANDOM when it hatches (or is met in the wild) and
// stored with it as a SLOT, 1 or 2:
//   - the live pet keeps it under its own NVS key, "abls"
//   - a banked creature keeps it in PartyMon::abil, so it travels with banking,
//     the box, RAISE and trades
// 0 means "never rolled" (a creature from before abilities existed) and reads
// as slot 1 until it is rolled: the pet rolls at load, the party once trade
// recovery has finished (Party::rollMissingAbilities).
//
// A slot rather than the ability itself, so regenerating the data can never
// leave a creature holding an ability its species does not have. Slot 2 on a
// species with only one ability reads as that one, and carries over to an
// evolution that has two -- as in the games.
//
// Pet::ability() and Party::abilityOf() both ask abilityFor(), so the live pet
// and the same creature banked cannot disagree.
//
// Every EFFECT is in battle.cpp. An id at or above AB_IMPL_COUNT is shown on
// the card but does nothing here (weather and field abilities -- TamaPoke has
// no weather), and the card says so.

uint8_t abilityFor(int16_t dex, uint8_t slot);
uint8_t abilityRollSlot();                              // 1 or 2, at random
uint8_t abilitySlotOf(int16_t dex, uint8_t ability);    // the inverse, 1 or 2

// A gym leader's, Elite 4 member's or champion's Pokemon: the ability it has in
// the game that ladder comes from (tools/gen_trainer_abilities.py), FIXED, not
// rolled. An entry whose dex no longer matches the roster is not trusted and
// falls back to the species' first ability.
uint8_t trainerAbilityFor(uint8_t region, uint8_t trainer, uint8_t slot, int16_t dex);
static inline bool abilityWorks(uint8_t ab) { return ab > AB_NONE && ab < AB_IMPL_COUNT; }
