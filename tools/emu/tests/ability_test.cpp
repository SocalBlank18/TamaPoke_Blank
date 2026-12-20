// Abilities: who has which, that the live pet and its banked copy agree, that
// a sample of each family really does what it says in the engine, that the AI
// respects them, and that one crosses the LAN link intact.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "battle.h"
#include "link.h"
#include "trade.h"
#include "trainers.h"
#include "trainer_abilities.h"
#include <cstddef>
#include "ability.h"
#include "i18n.h"
#include "dex.h"
#include "types.h"
#include <cstdio>
#include <cstring>
#include <string>
uint32_t g_seed = 11; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
uint32_t millis() { return 0; }
void sfxPlay(uint8_t) {}
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
static Pet pet;
static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

static uint8_t mv(const char *name) {
  for (uint8_t i = 1; i < MOVE_COUNT; i++) if (!strcmp(MOVE_TBL[i].name, name)) return i;
  printf("no move %s\n", name); exit(2);
}
// A creature with its natural ability replaced -- the point is the ability,
// not the species. `dex` matters only for typing and STAB.
static Combatant mon(int16_t dex, uint8_t lvl, uint8_t ab) {
  Pet p; p.dbgHatchAs(dex, false);
  p.ivAtk = p.ivDef = p.ivSpe = p.ivHp = 20;
  p.ageMinutes = (uint32_t)(lvl - 1) * MINUTES_PER_LEVEL;
  p.relearnFromLevel();
  Combatant c; combatantFromPet(c, p);
  c.ability = ab;
  return c;
}
static bool noted(const TurnLog &l, uint8_t ab) { return l.abil[0] == ab || l.abil[1] == ab; }

int main() {
  pet.begin(); party.begin();
  TurnLog lg;
  const uint8_t TACKLE = mv("TACKLE"), EQ = mv("EARTHQUAKE"), TBOLT = mv("THUNDERBOLT"),
                SURF = mv("SURF"), FURY = mv("FURY ATTACK"), STING = mv("POISON STING"),
                SDANCE = mv("SWORDS DANCE"), GROWL = mv("GROWL"), FPUNCH = mv("FIRE PUNCH");

  // ================= data =================
  int none = 0, works = 0, twoWay = 0;
  for (int d = 1; d <= DEX_COUNT; d++) {
    if (SPECIES_ABILITY[d][0] == AB_NONE) none++;
    if (abilityWorks(SPECIES_ABILITY[d][0])) works++;
    if (SPECIES_ABILITY[d][1] != AB_NONE) twoWay++;
  }
  printf("      %d species, %d with a working ability, %d with a choice of two\n",
         DEX_COUNT, works, twoWay);
  ck(none == 0, "every species has an ability");
  ck(works * 100 / DEX_COUNT >= 80, "at least 80% of species have one that works in battle");
  ck(SPECIES_ABILITY[6][0] == AB_BLAZE && SPECIES_ABILITY[130][0] == AB_INTIMIDATE &&
     SPECIES_ABILITY[94][0] != AB_LEVITATE,
     "spot check: CHARIZARD Blaze, GYARADOS Intimidate, GENGAR not Levitate (modern data)");

  // ---- which of the two: rolled at random, NOT derived from the IVs ----
  int16_t two = 0, one = 0;
  for (int d = 1; d <= DEX_COUNT && (!two || !one); d++) {
    if (!two && SPECIES_ABILITY[d][1] != AB_NONE) two = d;
    if (!one && SPECIES_ABILITY[d][1] == AB_NONE) one = d;
  }
  ck(abilityFor(two, 1) == SPECIES_ABILITY[two][0] && abilityFor(two, 2) == SPECIES_ABILITY[two][1],
     "slot 1 and slot 2 name the species' two abilities");
  ck(abilityFor(one, 2) == SPECIES_ABILITY[one][0] && abilityFor(two, 0) == SPECIES_ABILITY[two][0],
     "slot 2 on a one-ability species, and an unrolled 0, both read as the first");
  int seen[2] = { 0, 0 }; bool stray = false;
  for (int k = 0; k < 400; k++) {
    pet.dbgHatchAs(two, false);
    pet.ivAtk = pet.ivDef = pet.ivSpe = pet.ivHp = 20;   // identical IVs every time
    uint8_t ab = pet.ability();
    if (ab == SPECIES_ABILITY[two][0]) seen[0]++;
    else if (ab == SPECIES_ABILITY[two][1]) seen[1]++;
    else stray = true;
  }
  printf("      %s, 400 hatches with identical IVs: %d / %d\n", DEX_TBL[two].name, seen[0], seen[1]);
  ck(!stray && seen[0] > 140 && seen[1] > 140,
     "hatching rolls either ability at random, independent of the IVs");
  pet.abilSlot = 2;
  pet.ivAtk = 3; uint8_t before = pet.ability();
  pet.ivAtk = 29;
  ck(pet.ability() == before, "changing the IVs does not change the ability");

  // ---- it is stored: survives a save and a reload ----
  pet.dbgHatchAs(two, false);
  pet.abilSlot = 2; pet.saveNow();
  { Pet again; again.begin(); ck(again.abilSlot == 2 && again.ability() == SPECIES_ABILITY[two][1],
                                 "the rolled ability survives a restart"); }
  pet.abilSlot = 1; pet.saveNow();
  { Pet again; again.begin(); ck(again.abilSlot == 1, "...and so does the other one"); }
  // a save from before abilities: no key, rolled once on load, then kept
  { Preferences pr; pr.begin("tamapoke", false); pr.remove("abls"); pr.end(); }
  uint8_t legacy;
  { Pet again; again.begin(); legacy = again.abilSlot; }
  { Pet again; again.begin();
    ck((legacy == 1 || legacy == 2) && again.abilSlot == legacy,
       "an old save gets an ability rolled once, and it then stays"); }

  // ---- live pet, banked copy, combatant, and back ----
  pet.dbgHatchAs(two, false); pet.abilSlot = 2;
  PartyMon pm = pet.asPartyMon();
  Combatant cb; combatantFromPet(cb, pet);
  ck(pm.abil == 2 && party.abilityOf(pm) == pet.ability() && cb.ability == pet.ability(),
     "banking keeps it: pet, banked copy and battle combatant agree");
  Pet other; other.dbgHatchAs(two, false); other.abilSlot = 1;
  other.reviveFrom(pm);
  ck(other.abilSlot == 2, "BRING BACK keeps the banked creature's ability");
  pet.abilSlot = 1;
  PartyMon out = pet.swapWith(pm);
  ck(pet.abilSlot == 2 && out.abil == 1, "RAISE swaps the abilities with the creatures");
  int disagree = 0;
  for (int k = 0; k < 200; k++) {
    pet.dbgHatchAs(two, false);
    PartyMon m2 = pet.asPartyMon();
    Combatant c2; combatantFromPet(c2, pet);
    if (party.abilityOf(m2) != pet.ability() || c2.ability != pet.ability()) disagree++;
  }
  ck(disagree == 0, "...over 200 random hatches as well");

  // ---- banked creatures from before abilities ----
  for (int k = 0; k < PARTY_SLOTS; k++) party.releaseAt(k);
  PartyMon oldm; oldm.dex = two; oldm.level = 30; oldm.abil = 0;
  party.add(oldm);
  ck(party.abilityOf(party.slots[0]) == SPECIES_ABILITY[two][0], "an unrolled banked creature reads as slot 1");
  ck(party.rollMissingAbilities() == 1 && (party.slots[0].abil == 1 || party.slots[0].abil == 2),
     "rollMissingAbilities gives it one");
  ck(party.rollMissingAbilities() == 0, "...once: a second call rolls nothing");
  party.releaseAt(0);

  // ---- the box loads an OLDER, shorter record instead of coming up empty ----
  {
    const size_t OLD = 30;                    // PartyMon before v3.19
    uint8_t blob[BOX_SLOTS * OLD];
    memset(blob, 0, sizeof blob);
    PartyMon b; b.dex = 25; b.level = 42; b.ivAtk = 7; b.moves[0] = 33;
    snprintf(b.nick, sizeof b.nick, "SPARKY");
    memcpy(blob + 3 * OLD, &b, OLD);          // slot 3, in the old layout
    Preferences pr; pr.begin("tamapoke", false); pr.putBytes("box", blob, sizeof blob); pr.end();
    party.begin();
    const PartyMon &got = party.box[3];
    ck(got.dex == 25 && got.level == 42 && got.ivAtk == 7 && got.moves[0] == 33 &&
       !strcmp(got.nick, "SPARKY") && got.abil == 0,
       "a box saved by v3.18 loads intact after PartyMon grew");
    Preferences pr2; pr2.begin("tamapoke", true);
    ck(pr2.getBytesLength("box") == sizeof(party.box), "...and is rewritten in the new layout");
    pr2.end();
    party.box[3] = PartyMon(); party.boxSave();
  }

  // ---- a trade journal written by v3.18 is converted, not dropped ----
  {
    TradeJournal nj; memset((void *)&nj, 0, sizeof nj);
    nj.magic = 0x54524431u; nj.dev = 77; nj.tid = 1234; nj.state = TJ_COMMITTED; nj.where = 2;
    nj.mine = PartyMon(); nj.theirs = PartyMon();
    nj.mine.dex = 4; nj.mine.level = 20; nj.theirs.dex = 7; nj.theirs.level = 21;
    snprintf(nj.peer, sizeof nj.peer, "ASH");
    const size_t OLD = 30, m = offsetof(TradeJournal, mine);
    const size_t oldSize = (m + 2 * OLD + TRADE_NAME_LEN + 3) & ~(size_t)3;
    uint8_t old[512]; memset(old, 0, sizeof old);
    memcpy(old, &nj, m);
    memcpy(old + m, &nj.mine, OLD);
    memcpy(old + m + OLD, &nj.theirs, OLD);
    memcpy(old + m + 2 * OLD, nj.peer, TRADE_NAME_LEN);
    Preferences pr; pr.begin("tamapoke", false); pr.putBytes("trade", old, oldSize); pr.end();
    TradeJournal back; memset((void *)&back, 0xAA, sizeof back);
    bool ok = tradeFlash.load(nullptr, back);
    ck(ok && back.tid == 1234 && back.state == TJ_COMMITTED && back.where == 2 &&
       back.mine.dex == 4 && back.theirs.dex == 7 && back.theirs.level == 21 &&
       back.mine.abil == 0 && back.mine.spare == 0 && !strcmp(back.peer, "ASH"),
       "a half-finished trade saved by v3.18 survives the upgrade");
    Preferences p3; p3.begin("tamapoke", false); p3.remove("trade"); p3.end();
  }

  // ---- off the wire ----
  {
    PartyMon w; w.dex = 7; w.level = 5; w.abil = 9; w.spare = 5;
    tradeSane(w);
    ck(w.abil == 0 && w.spare == 0, "a traded creature's impossible ability slot is refused");
  }

  // names: present, ASCII, short enough for the card at size 2
  bool namesOk = true;
  for (int l = 0; l < LANG_COUNT; l++) {
    setLang((Lang)l);
    for (int a = 1; a < ABILITY_COUNT; a++) {
      const char *n = abilityName(a);
      if (!n || !*n || strlen(n) * 12 > 300) namesOk = false;
      for (const char *p = n; p && *p; p++) if (*p < 32 || *p > 126) namesOk = false;
    }
  }
  setLang(LANG_EN);
  ck(namesOk, "every ability name exists in all 6 languages, ASCII, fits the card");
  ck(!strcmp(abilityName(AB_INTIMIDATE), "INTIMIDATE"), "English name reads INTIMIDATE");

  // every implemented ability is actually referenced by the engine
  {
    std::string path = __FILE__;
    path = path.substr(0, path.rfind("/tools/")) + "/battle.cpp";
    FILE *f = fopen(path.c_str(), "r");
    std::string src;
    if (f) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) src.append(b, n); fclose(f); }
    // the enum names, read back out of the generated header the same way
    std::string hp = path.substr(0, path.rfind('/')) + "/ability_data.h";
    FILE *h = fopen(hp.c_str(), "r");
    std::string hdr;
    if (h) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, h))) hdr.append(b, n); fclose(h); }
    int missing = 0, implSeen = 0;
    size_t pos = 0;
    while ((pos = hdr.find("  AB_", pos)) != std::string::npos) {
      size_t e = hdr.find(' ', pos + 2);
      std::string nm = hdr.substr(pos + 2, e - pos - 2);
      size_t eq = hdr.find("= ", e);
      int id = atoi(hdr.c_str() + eq + 2);
      pos = e;
      if (id <= 0 || id >= AB_IMPL_COUNT) continue;
      implSeen++;
      if (src.find(nm) == std::string::npos) { printf("      not wired: %s\n", nm.c_str()); missing++; }
    }
    ck(src.size() > 1000 && implSeen == AB_IMPL_COUNT - 1, "read battle.cpp and every implemented id");
    ck(missing == 0, "every ability marked implemented appears in battle.cpp");
  }

  // ================= gym leaders: the ability their game gives them =================
  {
    int stale = 0, slots = 0;
    for (int r = 0; r < GYM_REGIONS; r++)
      for (int t = 0; t < TRAINER_COUNT; t++) {
        const Trainer &tr = TRAINER_SETS[r].list[t];
        for (int k = 0; k < tr.count; k++) {
          slots++;
          if (TRAINER_ABILITIES[r][t][k].dex != tr.team[k].dex) {
            printf("      stale: %s %s slot %d\n", TRAINER_SETS[r].region, tr.name, k);
            stale++;
          }
        }
      }
    printf("      %d trainer Pokemon checked against the generated table\n", slots);
    ck(slots > 300 && stale == 0, "every leader's Pokemon has an ability entry for THAT species (table not stale)");
    const Trainer *K = TRAINER_SETS[0].list;
    ck(trainerAbilityFor(0, 0, 1, K[0].team[1].dex) == AB_ROCK_HEAD,
       "Brock's ONIX has ROCK HEAD, as in FireRed");
    int agatha = 10;  // Kanto: gyms 0-7, then LORELEI, BRUNO, AGATHA
    ck(K[agatha].team[0].dex == 94 && trainerAbilityFor(0, agatha, 0, 94) == AB_LEVITATE &&
       abilityFor(94, 1) != AB_LEVITATE,
       "Agatha's GENGAR has LEVITATE (its Gen 3 ability), not today's CURSED BODY");
    ck(!TRAINER_ABILITIES_VERIFIED[4] && TRAINER_ABILITIES_VERIFIED[0] && TRAINER_ABILITIES_VERIFIED[3],
       "Unova is flagged unverified; Kanto and Sinnoh are verified");
    bool same = true;
    for (int i = 0; i < 50; i++) if (trainerAbilityFor(0, 0, 1, K[0].team[1].dex) != AB_ROCK_HEAD) same = false;
    ck(same, "fixed: the same every time, never rolled");
    ck(trainerAbilityFor(0, 0, 1, 25) == abilityFor(25, 1),
       "an entry whose dex does not match the roster is not trusted");
  }

  // ================= immunities =================
  Combatant a, d;
  a = mon(50, 50, AB_NONE); d = mon(25, 50, AB_LEVITATE);           // DIGLETT vs PIKACHU
  battleAct(a, d, EQ, lg);
  ck(lg.immune && noted(lg, AB_LEVITATE) && d.hp == d.maxHp, "Levitate: EARTHQUAKE does nothing");
  d.ability = AB_NONE; battleAct(a, d, EQ, lg);
  ck(!lg.immune && d.hp < d.maxHp, "...and without it the same EARTHQUAKE lands");

  a = mon(25, 50, AB_NONE); d = mon(7, 50, AB_VOLT_ABSORB);           // PIKACHU vs SQUIRTLE
  d.hp = d.maxHp / 2;
  battleAct(a, d, TBOLT, lg);
  ck(lg.immune && d.hp > d.maxHp / 2, "Volt Absorb: THUNDERBOLT heals instead of hurting");

  a = mon(7, 50, AB_NONE); d = mon(1, 50, AB_STORM_DRAIN);
  battleAct(a, d, SURF, lg);
  ck(lg.immune && d.stage[SI_SPA] == 1, "Storm Drain: SURF absorbed, +1 SP.ATK");

  a = mon(19, 50, AB_MOLD_BREAKER); d = mon(25, 50, AB_LEVITATE);
  a.moves[0] = EQ;
  battleAct(a, d, EQ, lg);
  ck(!lg.immune && d.hp < d.maxHp, "Mold Breaker: EARTHQUAKE hits through Levitate");

  a = mon(19, 50, AB_NONE); d = mon(292, 50, AB_WONDER_GUARD);         // vs SHEDINJA
  battleAct(a, d, TACKLE, lg);
  ck(lg.immune && noted(lg, AB_WONDER_GUARD), "Wonder Guard: a neutral TACKLE does nothing");
  battleAct(a, d, FPUNCH, lg);
  ck(!lg.immune && lg.damage, "...but a super-effective FIRE PUNCH lands");

  a = mon(68, 50, AB_SCRAPPY); d = mon(92, 50, AB_NONE);               // vs GASTLY
  battleAct(a, d, TACKLE, lg);
  ck(!lg.immune && lg.damage, "Scrappy: TACKLE touches a GHOST");
  a.ability = AB_NONE; battleAct(a, d, TACKLE, lg);
  ck(lg.immune, "...and without it, it does not");

  // ================= the AI sees them =================
  a = mon(50, 50, AB_NONE); d = mon(25, 50, AB_LEVITATE);
  a.moves[0] = EQ; a.moves[1] = TACKLE; a.moves[2] = 0; a.moves[3] = 0;
  ck(battleDamage(a, d, EQ, false, 255) == 0, "battleDamage reports 0 into Levitate");
  ck(aiChooseMove(a, d, true) == TACKLE, "hard AI does not aim EARTHQUAKE at Levitate");
  d.ability = AB_NONE;
  ck(aiChooseMove(a, d, true) == EQ, "...and does when the ability is gone");

  // ================= damage =================
  a = mon(68, 50, AB_NONE); d = mon(68, 50, AB_NONE);
  uint16_t base = battleDamage(a, d, TACKLE, false, 255);
  a.ability = AB_HUGE_POWER;
  uint16_t huge = battleDamage(a, d, TACKLE, false, 255);
  printf("      TACKLE %u -> %u with Huge Power\n", base, huge);
  ck(huge > base * 17 / 10, "Huge Power roughly doubles physical damage");
  a.ability = AB_GUTS; a.ailment = AIL_BURN;
  uint16_t guts = battleDamage(a, d, TACKLE, false, 255);
  a.ability = AB_NONE;
  uint16_t burnt = battleDamage(a, d, TACKLE, false, 255);
  ck(guts > base && burnt < base * 6 / 10, "Guts: burned it hits HARDER; without Guts the burn halves");
  a.ailment = AIL_NONE;

  a = mon(4, 50, AB_BLAZE); d = mon(1, 50, AB_NONE);
  uint16_t fresh = battleDamage(a, d, FPUNCH, false, 255);
  a.hp = a.maxHp / 4;
  uint16_t pinch = battleDamage(a, d, FPUNCH, false, 255);
  ck(pinch > fresh * 13 / 10, "Blaze: FIRE moves 1.5x below a third of HP");

  a = mon(68, 50, AB_NONE); d = mon(68, 50, AB_MULTISCALE);
  uint16_t ms = battleDamage(a, d, TACKLE, false, 255);
  d.hp--;
  ck(ms * 18 / 10 < battleDamage(a, d, TACKLE, false, 255), "Multiscale halves a hit only at full HP");

  // ================= survival =================
  a = mon(150, 100, AB_NONE); d = mon(74, 5, AB_STURDY);               // vs GEODUDE
  battleAct(a, d, SURF, lg);
  ck(d.hp == 1 && noted(lg, AB_STURDY), "Sturdy: a one-hit KO from full leaves 1 HP");
  battleAct(a, d, SURF, lg);
  ck(d.fainted(), "...and does not save it twice");

  // ================= contact =================
  int para = 0;
  for (int i = 0; i < 200; i++) {
    a = mon(68, 50, AB_NONE); d = mon(25, 50, AB_STATIC);
    battleAct(a, d, TACKLE, lg);
    if (a.ailment == AIL_PARA) para++;
  }
  printf("      Static paralysed the attacker %d/200 times\n", para);
  ck(para > 35 && para < 85, "Static paralyses a physical attacker about 30% of the time");
  para = 0;
  for (int i = 0; i < 200; i++) {
    a = mon(68, 50, AB_LIMBER); d = mon(25, 50, AB_STATIC);
    battleAct(a, d, TACKLE, lg);
    if (a.ailment == AIL_PARA) para++;
  }
  ck(para == 0, "Limber: never paralysed by Static");

  // Steel types cannot be poisoned. A POISON move cannot even touch STEEL, so
  // that would prove nothing: the poison has to come from Poison Point instead,
  // when the STEEL creature is the one attacking.
  int poisoned = 0;
  for (int i = 0; i < 300; i++) {
    a = mon(208, 50, AB_NONE); d = mon(73, 50, AB_POISON_POINT);       // STEELIX into TENTACRUEL
    battleAct(a, d, TACKLE, lg);
    if (a.ailment == AIL_POISON) poisoned++;
  }
  ck(poisoned == 0, "a STEEL type is never poisoned, even by Poison Point");
  poisoned = 0;
  for (int i = 0; i < 300; i++) {
    a = mon(68, 50, AB_NONE); d = mon(73, 50, AB_POISON_POINT);        // MACHAMP into the same
    battleAct(a, d, TACKLE, lg);
    if (a.ailment == AIL_POISON) poisoned++;
  }
  printf("      Poison Point poisoned a non-STEEL attacker %d/300 times\n", poisoned);
  ck(poisoned > 50, "...while a non-STEEL attacker is (so the check above can fail)");

  // ================= stat stages =================
  a = mon(130, 50, AB_INTIMIDATE); d = mon(68, 50, AB_NONE);
  battleSwitchIn(a, d, lg);
  ck(d.stage[SI_ATK] == -1 && noted(lg, AB_INTIMIDATE), "Intimidate: foe ATK -1 on entry");
  battleSwitchIn(a, d, lg);
  ck(d.stage[SI_ATK] == -1, "...once, not every turn");
  a = mon(130, 50, AB_INTIMIDATE); d = mon(68, 50, AB_CLEAR_BODY);
  battleSwitchIn(a, d, lg);
  ck(d.stage[SI_ATK] == 0 && noted(lg, AB_CLEAR_BODY), "Clear Body blocks Intimidate");
  a = mon(130, 50, AB_INTIMIDATE); d = mon(68, 50, AB_INNER_FOCUS);
  battleSwitchIn(a, d, lg);
  ck(d.stage[SI_ATK] == 0, "Inner Focus shrugs off Intimidate");
  a = mon(130, 50, AB_INTIMIDATE); d = mon(68, 50, AB_DEFIANT);
  battleSwitchIn(a, d, lg);
  ck(d.stage[SI_ATK] == 1, "Defiant: -1 from Intimidate, then +2");
  a = mon(1, 50, AB_NONE); d = mon(68, 50, AB_HYPER_CUTTER);
  battleAct(a, d, GROWL, lg);
  ck(d.stage[SI_ATK] == 0, "Hyper Cutter: GROWL cannot lower ATK");
  a = mon(68, 50, AB_CONTRARY);
  battleAct(a, d, SDANCE, lg);
  ck(a.stage[SI_ATK] == -2 && lg.stageDelta == -2, "Contrary: SWORDS DANCE lowers ATK, and says so");

  // ================= turns =================
  a = mon(289, 50, AB_TRUANT); d = mon(68, 50, AB_NONE);               // SLAKING
  int acted = 0;
  for (int t = 0; t < 6; t++) { d.hp = d.maxHp; battleAct(a, d, TACKLE, lg); if (!lg.skipped) acted++; }
  ck(acted == 3, "Truant: acts on exactly every other turn");

  a = mon(68, 50, AB_STALL); d = mon(68, 5, AB_NONE);                  // faster, but stalls
  ck(!battleMovesFirst(a, TACKLE, d, TACKLE), "Stall moves last even when faster");
  a.ability = AB_NONE;
  ck(battleMovesFirst(a, TACKLE, d, TACKLE), "...and first without it");
  a = mon(68, 5, AB_PRANKSTER); d = mon(68, 50, AB_NONE);
  ck(battleMovesFirst(a, GROWL, d, TACKLE), "Prankster: a slow GROWL goes first");

  a = mon(68, 50, AB_SPEED_BOOST);
  battleEndTurn(a, lg);
  ck(a.stage[SI_SPE] == 1 && noted(lg, AB_SPEED_BOOST), "Speed Boost: +1 SPEED each turn end");
  a = mon(68, 50, AB_MAGIC_GUARD); a.ailment = AIL_BURN;
  battleEndTurn(a, lg);
  ck(a.hp == a.maxHp, "Magic Guard: no burn damage");
  a.ability = AB_NONE; battleEndTurn(a, lg);
  ck(a.hp < a.maxHp, "...which does happen without it");

  a = mon(68, 50, AB_SKILL_LINK); d = mon(143, 100, AB_NONE);
  bool always5 = true;
  for (int i = 0; i < 40; i++) { d.hp = d.maxHp; battleAct(a, d, FURY, lg); if (!lg.missed && lg.hits != 5) always5 = false; }
  ck(always5, "Skill Link: multi-hit moves always hit 5 times");

  a = mon(68, 50, AB_SUPER_LUCK); d = mon(143, 100, AB_SHELL_ARMOR);
  int crits = 0;
  for (int i = 0; i < 2000; i++) { d.hp = d.maxHp; battleAct(a, d, TACKLE, lg); if (lg.crit) crits++; }
  ck(crits == 0, "Shell Armor: no critical hits in 2000 tries");
  d.ability = AB_NONE; crits = 0;
  for (int i = 0; i < 2000; i++) { d.hp = d.maxHp; battleAct(a, d, TACKLE, lg); if (lg.crit) crits++; }
  printf("      Super Luck crits: %d/2000\n", crits);
  ck(crits > 180 && crits < 330, "Super Luck: about 1 in 8 crits (base rate is 1 in 16)");

  // ================= the wire =================
  Combatant src = mon(130, 50, AB_INTIMIDATE), back;
  LinkMon w; linkMonFrom(w, src); linkMonTo(back, w);
  ck(back.ability == AB_INTIMIDATE, "a LAN creature arrives with its ability");
  w.ability = 250; linkMonTo(back, w);
  ck(back.ability == AB_NONE, "...and a garbage ability off the air is refused");

  printf(bad ? "\n%d FAILED\n" : "\nall passed\n", bad);
  return bad ? 1 : 0;
}
