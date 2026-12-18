// Natures: derived from the IVs, +10% / -10%, never HP, the same answer for the
// live pet and the same creature banked, and neutral for every equal-IV foe.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "battle.h"
#include "nature.h"
#include "i18n.h"
#include "dex.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed = 5; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
uint32_t millis() { return 0; }
void sfxPlay(uint8_t) {}
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
static Pet pet;
static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

static void setIVs(Pet &p, uint8_t a, uint8_t d, uint8_t s, uint8_t h) {
  p.ivAtk = a; p.ivDef = d; p.ivSpe = s; p.ivHp = h;
}

int main() {
  pet.begin(); party.begin();
  // --- the table is the games' -------------------------------------------
  int neutral = 0;
  for (int n = 0; n < NATURE_COUNT; n++) if (natureNeutral(n)) neutral++;
  ck(neutral == 5, "exactly five natures are neutral");
  ck(natureUp(3) == NS_ATK && natureDown(3) == NS_SPA, "ADAMANT is +ATK -SP.ATK");
  ck(natureUp(10) == NS_SPE && natureDown(10) == NS_ATK, "TIMID is +SPEED -ATK");
  ck(natureUp(15) == NS_SPA && natureDown(15) == NS_ATK, "MODEST is +SP.ATK -ATK");
  ck(natureUp(13) == NS_SPE && natureDown(13) == NS_SPA, "JOLLY is +SPEED -SP.ATK");

  // --- every nature turns up, about evenly, over every IV combination ------
  static uint32_t hist[NATURE_COUNT];
  for (int a = 0; a < 32; a++) for (int d = 0; d < 32; d++)
    for (int s = 0; s < 32; s++) for (int h = 0; h < 32; h++)
      hist[natureOf(a, d, s, h)]++;
  uint32_t lo = 0xFFFFFFFF, hi = 0;
  for (int n = 0; n < NATURE_COUNT; n++) { if (hist[n] < lo) lo = hist[n]; if (hist[n] > hi) hi = hist[n]; }
  printf("      spread over 32^4 IV sets: min %u max %u (ideal %u)\n", lo, hi, (1u << 20) / 25);
  ck(lo > 0, "all 25 natures can occur");
  ck(hi - lo < (1u << 20) / 25 / 10, "no nature is 10% more common than another");

  // --- equal IVs, which is how every trainer and tower foe is built --------
  bool allNeutral = true;
  for (int v = 0; v < 32; v++) if (!natureNeutral(natureOf(v, v, v, v))) allNeutral = false;
  ck(allNeutral, "equal IVs (EASY_IV / HARD_IV foes) give a neutral nature");

  // --- applied: the live pet --------------------------------------------
  pet.dbgHatchAs(6, false);              // CHARIZARD
  pet.ageMinutes = 49 * MINUTES_PER_LEVEL;
  // find IVs whose nature raises ATK and lowers SP.ATK, and IVs that are neutral
  int ia = -1, in = -1;
  for (int a = 0; a < 32 && (ia < 0 || in < 0); a++)
    for (int s = 0; s < 32; s++) {
      uint8_t n = natureOf(a, 20, s, 20);
      if (ia < 0 && n == 3) ia = a * 32 + s;
      if (in < 0 && natureNeutral(n) && !(a == 20 && s == 20)) in = a * 32 + s;
    }
  ck(ia >= 0 && in >= 0, "found an ADAMANT and a neutral IV set to compare");
  setIVs(pet, in / 32, 20, in % 32, 20);
  uint16_t nAtk = pet.atkStat();
  // the same base number the formula gives with no nature at all
  uint16_t rawAtk = creatureStat(DEX_TBL[6].bAtk, pet.ivAtk, pet.level(), pet.trAtk, 0, NS_ATK);
  ck(nAtk == rawAtk, "a neutral nature leaves ATK exactly as it was");

  setIVs(pet, ia / 32, 20, ia % 32, 20);
  ck(pet.nature() == 3, "the pet reports ADAMANT for those IVs");
  uint16_t aRaw = creatureStat(DEX_TBL[6].bAtk, pet.ivAtk, pet.level(), pet.trAtk, 0, NS_ATK);
  uint16_t sRaw = creatureStat(DEX_TBL[6].bSpA, pet.ivAtk, pet.level(), pet.trAtk, 0, NS_SPA);
  printf("      ADAMANT CHARIZARD L50: ATK %u -> %u, SP.ATK %u -> %u\n",
         aRaw, pet.atkStat(), sRaw, pet.spaStat());
  ck(pet.atkStat() == aRaw * 11 / 10, "ADAMANT raises ATK by 10%");
  ck(pet.spaStat() == sRaw * 9 / 10, "ADAMANT lowers SP.ATK by 10%");
  ck(pet.defStat() == creatureStat(DEX_TBL[6].bDef, pet.ivDef, pet.level(), pet.trDef, 0, NS_DEF),
     "ADAMANT leaves DEF alone");
  ck(pet.vitStat() == creatureStat(DEX_TBL[6].bHp, pet.ivHp, pet.level(), 10, 0, NS_HP),
     "no nature ever touches HP");

  // --- the same creature banked: one formula, so they must agree ----------
  PartyMon m = pet.asPartyMon();
  ck(party.natureOf(m) == pet.nature(), "banked creature keeps its nature");
  bool same = party.atkOf(m) == pet.atkStat() && party.defOf(m) == pet.defStat() &&
              party.speOf(m) == pet.speStat() && party.vitOf(m) == pet.vitStat() &&
              party.spaOf(m) == pet.spaStat() && party.spdOf(m) == pet.spdStat();
  ck(same, "every stat of the banked copy equals the live pet's");
  // ...for every nature, not just one
  int disagree = 0;
  for (int a = 0; a < 32; a++) for (int s = 0; s < 32; s += 3) {
    setIVs(pet, a, 17, s, 9);
    PartyMon c = pet.asPartyMon();
    if (party.atkOf(c) != pet.atkStat() || party.spaOf(c) != pet.spaStat() ||
        party.speOf(c) != pet.speStat() || party.spdOf(c) != pet.spdStat()) disagree++;
  }
  ck(disagree == 0, "pet and party agree across 352 IV sets");

  // --- it reaches the fight ---------------------------------------------
  setIVs(pet, ia / 32, 20, ia % 32, 20);
  Combatant c; combatantFromPet(c, pet);
  ck(c.base[SI_ATK] == pet.atkStat() && c.base[SI_SPA] == pet.spaStat(),
     "the battle combatant carries the nature-adjusted stats");

  // --- names: 25 per language, ASCII, and the line fits the panel ----------
  bool ok = true; size_t longest = 0;
  for (int l = 0; l < LANG_COUNT; l++) {
    setLang((Lang)l);
    for (int n = 0; n < NATURE_COUNT; n++) {
      const char *nm = natureName(n);
      if (!nm || !*nm) ok = false;
      for (const char *p = nm; p && *p; p++) if ((unsigned char)*p > 126 || *p < 32) ok = false;
      char line[40]; natureLine(line, sizeof(line), n);
      if (strlen(line) > longest) longest = strlen(line);
    }
  }
  setLang(LANG_EN);
  printf("      longest nature line: %zu chars (%zu px at size 2)\n", longest, longest * 12);
  ck(ok, "every nature name is present and plain ASCII");
  ck(longest * 12 <= 400, "the card's nature line fits the round panel at y=300");
  char line[40]; natureLine(line, sizeof(line), 3);
  ck(strcmp(line, "ADAMANT +ATK -SP.A") == 0, "English line reads ADAMANT +ATK -SP.A");
  natureLine(line, sizeof(line), 0);
  ck(strcmp(line, "HARDY") == 0, "a neutral nature shows its name alone");

  printf(bad ? "\n%d FAILED\n" : "\nall passed\n", bad);
  return bad ? 1 : 0;
}
