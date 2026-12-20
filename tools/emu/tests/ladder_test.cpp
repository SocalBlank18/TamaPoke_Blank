// Every leader of every region, fought through the REAL screens: gym list, team
// picker, battle, win. touch_test only ever fought BROCK, and region 0 is the
// one region where forgetting to set btlRegion is invisible -- so Falkner sent
// out an Onix, earned you Brock's badge, and Johto never opened its second gym.
//
// The fights are rigged (the foe is left on 1 HP) because balance is not the
// subject. What is: WHO the leader sends out, WHICH badge is written, and that
// no other region's badges move.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "moves.h"
#include "battle.h"
#include "trainers.h"
#include <cstdio>

uint32_t g_seed = 0xC0FFEE;
FakeSerial Serial;
FakeESP ESP;
FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0;
volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }

void setup();
void render();
void onTap(int16_t x, int16_t y);
extern Pet pet;
extern Combatant btlYou, btlFoe;
extern bool battleOpen, btlOver, btlWon, gymOpen, gymPick, gymHard, pickOpen;
extern uint8_t gymRegion, gymPage, btlFoeAt, btlMsgCount, btlMenu;
extern uint32_t btlWinUntil;

#define GYM_ROWS 5
#define GYM_ROW_Y(i) (110 + (i) * 50)
#define BTL_CELL_X(i) (69 + ((i) % 2) * 168)
#define BTL_CELL_Y(i) (286 + ((i) / 2) * 52)

static int fails = 0;
static void fail(uint8_t r, uint8_t i, bool hard, const char *why) {
  if (++fails <= 12)
    printf("FAIL: %s %s (%s): %s\n", TRAINER_SETS[r].region,
           TRAINER_SETS[r].list[i].name, hard ? "hard" : "easy", why);
}

// A plain Water attack: no type is immune to Water, where a Psychic/Normal
// moveset can never finish a Sableye.
static uint8_t sureHit = 0;

// A plain attack that actually lands on THIS foe. Always using one Water move
// stopped working once abilities existed: Poliwrath and Cacturne have Water
// Absorb, so the "sure hit" healed them and the run could never be won.
static uint8_t landsOn(const Combatant &you, const Combatant &foe) {
  for (int m = 1; m < MOVE_COUNT; m++) {
    const MoveEntry &e = MOVE_TBL[m];
    if (e.cat != MC_STATUS && e.effect == EF_NONE && e.acc == 100 && e.power &&
        battleDamage(you, foe, (uint8_t)m, false, 255) > 0) return (uint8_t)m;
  }
  return sureHit;
}

static void fight(uint8_t r, uint8_t i, bool hard) {
  const Trainer &t = TRAINER_SETS[r].list[i];
  uint16_t want[GYM_REGIONS][2];
  for (int g = 0; g < GYM_REGIONS; g++)
    for (int h = 0; h < 2; h++) want[g][h] = pet.badgeMask(g, h);
  want[r][hard] |= (uint16_t)1 << i;

  gymOpen = true; gymPick = false; gymHard = hard;
  gymRegion = r; gymPage = i / GYM_ROWS;
  onTap(233, GYM_ROW_Y(i % GYM_ROWS) + 20);
  if (!pickOpen) { gymOpen = false; return fail(r, i, hard, "still locked after beating the one before"); }
  onTap(300, 366);                                   // FIGHT
  if (!battleOpen) { pickOpen = false; return fail(r, i, hard, "the fight did not start"); }

  uint16_t sent = 0;
  for (int taps = 0; battleOpen && !btlWinUntil && taps < 3000; taps++) {
    if (btlFoeAt < t.count && btlFoe.dex == t.team[btlFoeAt].dex &&
        btlFoe.level == t.team[btlFoeAt].level) sent |= 1 << btlFoeAt;
    if (btlMsgCount) { onTap(233, 320); continue; }
    btlYou.hp = btlYou.maxHp;
    btlYou.ailment = AIL_NONE;
    if (btlFoe.hp > 1) btlFoe.hp = 1;
    if (btlMenu != 1) { onTap(233, BTL_CELL_Y(0) + 20); continue; }
    btlYou.moves[0] = landsOn(btlYou, btlFoe);
    onTap(BTL_CELL_X(0) + 40, BTL_CELL_Y(0) + 20);
  }
  if (!btlWinUntil) { battleOpen = false; return fail(r, i, hard, "never reached the win screen"); }
  render();                                          // the win screen must draw
  onTap(233, 390);
  if (battleOpen) { battleOpen = false; fail(r, i, hard, "the win screen did not close"); }

  if (sent != (1 << t.count) - 1) fail(r, i, hard, "did not send out their own team");
  if (!pet.hasBadge(r, i, hard)) fail(r, i, hard, "their badge was not awarded");
  for (int g = 0; g < GYM_REGIONS; g++)
    for (int h = 0; h < 2; h++)
      if (pet.badgeMask(g, h) != want[g][h] && !(g == r && h == (int)hard))
        fail(r, i, hard, "the win changed ANOTHER ladder's badges");
}

int main() {
  setup();
  pet.dbgHatchAs(150, false);
  pet.ageMinutes = 99 * MINUTES_PER_LEVEL;
  pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();

  for (int m = 1; m < MOVE_COUNT && !sureHit; m++)
    if (MOVE_TBL[m].type == T_WATER && MOVE_TBL[m].cat != MC_STATUS &&
        MOVE_TBL[m].effect == EF_NONE) sureHit = (uint8_t)m;
  if (!sureHit) { printf("FAIL: no plain Water attack to fight with\n"); return 1; }

  // Johto first: run last, Kanto would already hold every badge and a win
  // credited to the wrong region would change nothing.
  for (int h = 0; h < 2; h++)
    for (int n = 1; n <= GYM_REGIONS; n++)
      for (int i = 0; i < TRAINER_COUNT; i++) fight(n % GYM_REGIONS, i, h);

  // and they have to survive a reboot
  Pet again;
  again.begin();
  for (int r = 0; r < GYM_REGIONS; r++)
    for (int h = 0; h < 2; h++)
      if (again.badgeCountIn(r, h) != TRAINER_COUNT) fail(r, 0, h, "badges lost on reload");

  if (fails) { printf("%d failures\n", fails); return 1; }
  printf("PASS: %d leaders over %d regions, easy and hard, each with their own team and badge\n",
         TRAINER_COUNT * GYM_REGIONS, GYM_REGIONS);
  return 0;
}
