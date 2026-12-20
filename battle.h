#pragma once
#include <Arduino.h>
#include "pet.h"
#include "party.h"
#include "moves.h"
#include "ability.h"

// Turn resolution. Deliberately free of any UI or hardware so the whole thing
// can be simulated headlessly -- see tools/emu.
//
// Integer maths only, like types.h: no floats anywhere on the MCU.

enum : uint8_t { SI_ATK = 0, SI_DEF, SI_SPA, SI_SPD, SI_SPE, SI_COUNT };

// A creature as it exists inside a battle. Built from the live pet or from a
// banked party member; nothing here is ever written back, which is what keeps
// ailments battle-only.
struct Combatant {
  int16_t dex = 0;
  uint8_t level = 1;
  uint16_t maxHp = 1, hp = 1;
  uint16_t base[SI_COUNT] = { 1, 1, 1, 1, 1 };  // before stat stages
  uint8_t moves[MOVE_SLOTS] = { 0, 0, 0, 0 };
  int8_t stage[SI_COUNT] = { 0, 0, 0, 0, 0 };   // -6..+6
  uint8_t ailment = AIL_NONE;
  uint8_t ailTurns = 0;      // sleep/freeze countdown
  uint8_t confuseTurns = 0;  // confusion runs alongside a real ailment
  bool recharge = false;     // EF_RECHARGE spent this creature's next turn
  uint8_t charging = 0;      // EF_CHARGE move already wound up
  bool shiny = false;        // which sprite variant to stream
  uint8_t ability = AB_NONE; // see ability.h; effects all live in battle.cpp
  bool entered = false;      // switch-in abilities (Intimidate) have fired
  bool loafing = false;      // Truant: acted last turn, so this one is lost
  char name[12] = "";

  bool fainted() const { return hp == 0; }
};

void combatantFromPet(Combatant &c, const Pet &p);
void combatantFromParty(Combatant &c, const PartyMon &m);

// What one action did, so the UI can narrate it without recomputing anything.
struct TurnLog {
  uint8_t move = 0;
  uint16_t damage = 0;
  uint16_t effPct = 100;   // type effectiveness, percent
  uint8_t hits = 0;        // >1 for EF_MULTI
  uint8_t inflicted = AIL_NONE;
  int8_t stageDelta = 0;   // for EF_STAGE, so the UI can say "rose sharply"
  uint8_t stageMask = 0;
  bool missed = false;
  bool crit = false;
  bool immune = false;     // type chart says it does nothing
  bool skipped = false;    // asleep, frozen, fully paralysed or recharging
  bool hurtSelf = false;   // confusion
  bool charged = false;    // spent the turn winding up
  bool dodged = false;     // missed because the target was underground / in the air
  bool healed = false;
  bool targetFainted = false;
  // Abilities that visibly did something, in order, so the UI can name them:
  // abil[i] is the ability, abilWho[i] is 0 for the one acting, 1 for its target.
  uint8_t abil[2] = { AB_NONE, AB_NONE };
  uint8_t abilWho[2] = { 0, 0 };
  void noteAbility(uint8_t ab, uint8_t who) {
    for (int i = 0; i < 2; i++)
      if (abil[i] == AB_NONE) { abil[i] = ab; abilWho[i] = who; return; }
  }
};

uint16_t stagedStat(uint16_t base, int8_t stage);
uint16_t battleDamage(const Combatant &atk, const Combatant &def, uint8_t mv,
                      bool crit, uint8_t roll);

// True if `a` using `ma` acts before `b` using `mb`. Priority first, then the
// staged speed, and paralysis halves it.
bool battleMovesFirst(const Combatant &a, uint8_t ma,
                      const Combatant &b, uint8_t mb);

// One creature's action. Applies damage, ailments, stat stages and recoil.
void battleAct(Combatant &atk, Combatant &def, uint8_t mv, TurnLog &log);

// Burn and poison chip damage, applied to one creature after both have acted,
// and the end-of-turn abilities (Speed Boost, Shed Skin, Poison Heal).
void battleEndTurn(Combatant &c, TurnLog &log);

// DIG and FLY: while one is winding up, its user is underground or in the air
// and the other side's moves cannot reach it (`param 1` on an EF_CHARGE move in
// moves.h). One answer for the turn, the AI and the screen.
bool battleHidden(const Combatant &c);

// Switch-in abilities (Intimidate, Download). Fires once per creature, the
// first time it is called for it -- so the turn code calls it for both sides at
// the top of every turn, and nobody has to remember the ten places a creature
// can enter a battle. abilWho 0 = `in`, 1 = `foe`.
void battleSwitchIn(Combatant &in, Combatant &foe, TurnLog &log);

// The defender's ability that makes `mv` do nothing to it (Levitate, Volt
// Absorb...), or AB_NONE. One answer for the damage formula, the turn and the
// AI, so the AI cannot aim an Earthquake at a Gengar it thinks it can hit.
uint8_t battleAbilityImmunity(const Combatant &atk, const Combatant &def, uint8_t mv);

// Picks the attacker's move. `smart` is what separates hard mode from easy:
// easy picks uniformly at random, hard reads the type chart, accuracy, whether
// a move kills this turn, and whether a status or a stat boost is worth the
// turn it costs.
uint8_t aiChooseMove(const Combatant &self, const Combatant &foe, bool smart);
