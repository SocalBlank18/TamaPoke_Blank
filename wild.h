#pragma once
#include <stdint.h>

// Wild Pokemon: who turns up, and how hard they are to catch. No screen and no
// clock here, so it can be tested on its own; the visit and the battle are in
// TamaPoke.ino.
//
// Who: anything an egg could be (weighted like eggs: commons far more often,
// a legendary about one time in a hundred), plus evolved forms once the wild
// one is past the level its line evolves at. Ghost and Dark types are three
// times as likely at night. Only regions whose sprites are on the card.
//
// Catching is the classic formula: a lower HP and a status make it likelier,
// rarer creatures are harder, and the ball shakes up to three times.

#define WILD_W_COMMON 100
#define WILD_W_RARE 30
#define WILD_W_EVOLVED 40
#define WILD_W_LEGEND 5
#define WILD_NIGHT_MULT 3
#define WILD_SHINY 128          // 1 in this many

struct Wild {
  int16_t dex;
  uint8_t level;
  uint8_t ivAtk, ivDef, ivSpe, ivHp;
  bool shiny;
};

// Level near the pet's own, a little below it.
uint8_t wildLevel(uint8_t petLevel);
// How likely this species is at this level and time, 0 = never.
uint16_t wildWeight(int16_t dex, uint8_t level, bool night);
// Rolls a visitor. False only if nothing at all can appear.
bool wildRoll(uint8_t petLevel, bool night, Wild &out);

uint8_t wildCatchRate(int16_t dex);     // 3..255, higher is easier
// Chance in 1000 that one ball works.
uint16_t wildCatchChance(int16_t dex, uint16_t hp, uint16_t maxHp, uint8_t ailment);
// Throws one ball: how many times it shook (0..3); 3 means caught.
uint8_t wildThrow(uint16_t chance);
