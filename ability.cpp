#include <Arduino.h>
#include "ability.h"
#include "dex.h"
#include "trainer_abilities.h"

uint8_t abilityFor(int16_t dex, uint8_t slot) {
  if (dex < 1 || dex > DEX_COUNT) return AB_NONE;
  const uint8_t *a = SPECIES_ABILITY[dex];
  return (slot == 2 && a[1] != AB_NONE) ? a[1] : a[0];
}

uint8_t abilityRollSlot() { return (uint8_t)(1 + random(2)); }

uint8_t abilitySlotOf(int16_t dex, uint8_t ability) {
  if (dex < 1 || dex > DEX_COUNT) return 1;
  const uint8_t *a = SPECIES_ABILITY[dex];
  return (a[1] != AB_NONE && ability == a[1]) ? 2 : 1;
}

uint8_t trainerAbilityFor(uint8_t region, uint8_t trainer, uint8_t slot, int16_t dex) {
  if (region < TA_REGIONS && trainer < TA_TRAINERS && slot < TA_TEAM) {
    const TrainerAbility &e = TRAINER_ABILITIES[region][trainer][slot];
    if (e.dex == dex && e.ability != AB_NONE) return e.ability;
  }
  return abilityFor(dex, 1);
}
