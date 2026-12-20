// v3.20: status moves and weather, driven through the real engine and screen.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "battle.h"
#include "link.h"
#include "i18n.h"
#include "dex.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed = 33; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }

void setup(); void render(); void battleTap(int16_t, int16_t);
void startTrainerBattle(uint8_t idx, bool hard);
void startLinkBattle();
extern Pet pet;
extern Link lan;
extern bool battleOpen, btlLink, btlLinkHost, btlOver;
extern Combatant btlYou, btlFoe;
extern uint8_t btlMenu, btlMsgCount, btlMyAct;
extern bool battleOpen, btlForcedPick;
extern Combatant btlSquad[];
extern uint8_t btlSquadN, btlSquadAt;
extern char btlMsg[6][40];
extern uint16_t squadMask;
extern uint8_t gymRegion;

static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }
static uint8_t mv(const char *n) {
  for (uint8_t i = 1; i < MOVE_COUNT; i++) if (!strcmp(MOVE_TBL[i].name, n)) return i;
  printf("no move %s\n", n); exit(2);
}
static Combatant mon(int16_t dex, uint8_t lvl, uint8_t ab = AB_NONE) {
  Pet p; p.dbgHatchAs(dex, false); p.ivAtk = p.ivDef = p.ivSpe = p.ivHp = 20;
  p.ageMinutes = (uint32_t)(lvl - 1) * MINUTES_PER_LEVEL; p.relearnFromLevel();
  Combatant c; combatantFromPet(c, p); c.ability = ab; return c;
}
static int sent = 0; static uint8_t lastPkt[64];
static void capture(void *, const uint8_t *b, uint8_t n) { sent++; memcpy(lastPkt, b, n < 64 ? n : 64); }
static bool said(const char *frag) {
  for (int i = 0; i < btlMsgCount && i < 6; i++) if (strstr(btlMsg[i], frag)) return true;
  return false;
}
// a status move that may miss: try until it lands or plainly cannot
static void land(Combatant &a, Combatant &d, uint8_t m, TurnLog &lg) {
  for (int k = 0; k < 60; k++) { battleAct(a, d, m, lg); if (!lg.missed) return; }
}

int main() {
  setLang(LANG_EN);
  TurnLog lg;
  const uint8_t TWAVE = mv("THUNDER WAVE"), SPOWDER = mv("SLEEP POWDER"), TOXIC = mv("TOXIC"),
                WISP = mv("WILL-O-WISP"), CRAY = mv("CONFUSE RAY"), SING = mv("SING"),
                RAIN = mv("RAIN DANCE"), SUN = mv("SUNNY DAY"), SAND = mv("SANDSTORM"), HAIL = mv("HAIL"),
                SURF = mv("SURF"), FLAME = mv("FLAMETHROWER"), THUNDER = mv("THUNDER"),
                BLIZZ = mv("BLIZZARD"), TACKLE = mv("TACKLE"), SOLAR = mv("SOLAR BEAM"),
                PSYCHIC = mv("PSYCHIC");

  // ============ the moves exist, at the END, and can be learned ============
  ck(TWAVE > 89 && HAIL == MOVE_COUNT - 1, "the new moves were appended: no saved moveset shifts");
  { Pet p; p.dbgHatchAs(25, false); bool learns = false;
    for (uint8_t i = 0; i < learnCount(25); i++) if (learnMove(25, i) == TWAVE && learnLevel(25, i) == 8) learns = true;
    ck(learns, "PIKACHU learns THUNDER WAVE at 8, as in FireRed"); }

  // ============ status moves ============
  Combatant a = mon(25, 40), d = mon(68, 40);
  land(a, d, TWAVE, lg);
  ck(lg.inflicted == AIL_PARA && d.ailment == AIL_PARA && d.hp == d.maxHp, "THUNDER WAVE paralyses, and does no damage");
  battleAct(a, d, TWAVE, lg);
  ck(lg.failed || lg.missed, "a second one fails: it is already paralysed");
  d = mon(50, 40);
  battleAct(a, d, TWAVE, lg);
  ck(lg.immune && d.ailment == AIL_NONE, "THUNDER WAVE cannot touch a GROUND type");
  d = mon(68, 40, AB_LIMBER);
  land(a, d, TWAVE, lg);
  ck(lg.failed && d.ailment == AIL_NONE, "Limber refuses it");
  d = mon(68, 40, AB_SYNCHRONIZE); a = mon(25, 40);   // Pikachu is ELECTRIC: immune itself
  Combatant b = mon(68, 40);
  land(b, d, mv("POISONPOWDER"), lg);
  ck(d.ailment == AIL_POISON && b.ailment == AIL_POISON, "Synchronize hands a status move's poison straight back");

  a = mon(1, 40); d = mon(68, 40);
  land(a, d, SPOWDER, lg);
  ck(d.ailment == AIL_SLEEP, "SLEEP POWDER puts it to sleep (something finally can)");
  battleAct(d, a, TACKLE, lg);
  ck(lg.skipped, "and a sleeping creature loses its turn");
  d = mon(43, 40);
  battleAct(a, d, SPOWDER, lg);
  ck(lg.immune || lg.missed, "powders do nothing to a GRASS type");
  for (int k = 0; k < 20 && lg.missed; k++) battleAct(a, d, SPOWDER, lg);
  ck(lg.immune && d.ailment == AIL_NONE, "...checked once it actually connects");
  d = mon(68, 40, AB_INSOMNIA);
  land(a, d, SING, lg);
  ck(lg.failed && d.ailment == AIL_NONE, "Insomnia stays awake through SING -- the ability finally does something");

  a = mon(89, 40); d = mon(68, 40);
  land(a, d, TOXIC, lg);
  ck(d.ailment == AIL_POISON && d.toxicN == 1, "TOXIC badly poisons");
  uint16_t h0 = d.hp; battleEndTurn(d, lg); uint16_t c1 = h0 - d.hp;
  h0 = d.hp; battleEndTurn(d, lg); uint16_t c2 = h0 - d.hp;
  h0 = d.hp; battleEndTurn(d, lg); uint16_t c3 = h0 - d.hp;
  printf("      toxic chip: %u, %u, %u of %u\n", c1, c2, c3, d.maxHp);
  ck(c1 == d.maxHp / 16 && c2 == d.maxHp * 2 / 16 && c3 == d.maxHp * 3 / 16, "and it worsens: 1/16, 2/16, 3/16");
  Combatant plain = mon(68, 40);
  land(a, plain, mv("POISONPOWDER"), lg);
  h0 = plain.hp; battleEndTurn(plain, lg); uint16_t p1 = h0 - plain.hp;
  h0 = plain.hp; battleEndTurn(plain, lg);
  ck(plain.toxicN == 0 && p1 == h0 - plain.hp, "ordinary poison does NOT worsen");
  d = mon(208, 40);
  land(a, d, TOXIC, lg);
  ck(lg.failed && d.ailment == AIL_NONE, "a STEEL type cannot be poisoned by TOXIC");

  a = mon(58, 40); d = mon(68, 40);
  land(a, d, WISP, lg);
  ck(d.ailment == AIL_BURN, "WILL-O-WISP burns");
  d = mon(4, 40);
  land(a, d, WISP, lg);
  ck(lg.failed, "but not a FIRE type");
  a = mon(92, 40); d = mon(68, 40);
  battleAct(a, d, CRAY, lg);
  ck(d.confuseTurns > 0 && lg.inflicted == AIL_CONFUSE, "CONFUSE RAY confuses (status moves ignore NORMAL's immunity to GHOST)");
  d = mon(68, 40, AB_OWN_TEMPO);
  battleAct(a, d, CRAY, lg);
  ck(lg.failed, "Own Tempo refuses it");

  // ============ weather ============
  battleFieldReset();
  a = mon(7, 40); d = mon(68, 40);
  battleAct(a, d, RAIN, lg);
  ck(battleField.weather == WX_RAIN && battleField.turns == WEATHER_TURNS && lg.weatherSet == WX_RAIN,
     "RAIN DANCE: rain for five turns");
  battleAct(a, d, RAIN, lg);
  ck(lg.failed, "a second RAIN DANCE in the rain fails");
  int ended = 0;
  for (int t = 1; t <= 5; t++) { battleWeatherTick(lg); if (lg.weatherEnded == WX_RAIN) ended = t; }
  ck(ended == 5 && battleField.weather == WX_NONE, "and it stops at the end of the fifth turn");

  Combatant wa = mon(9, 50), fa = mon(6, 50), tgt = mon(143, 50);
  battleFieldReset();
  uint16_t surf0 = battleDamage(wa, tgt, SURF, false, 255), fire0 = battleDamage(fa, tgt, FLAME, false, 255);
  battleField.weather = WX_RAIN; battleField.turns = 5;
  uint16_t surfR = battleDamage(wa, tgt, SURF, false, 255), fireR = battleDamage(fa, tgt, FLAME, false, 255);
  battleField.weather = WX_SUN;
  uint16_t surfS = battleDamage(wa, tgt, SURF, false, 255), fireS = battleDamage(fa, tgt, FLAME, false, 255);
  printf("      SURF %u / rain %u / sun %u;  FLAMETHROWER %u / rain %u / sun %u\n", surf0, surfR, surfS, fire0, fireR, fireS);
  ck(surfR > surf0 * 14 / 10 && fireR < fire0 * 6 / 10, "rain: WATER x1.5, FIRE halved");
  ck(fireS > fire0 * 14 / 10 && surfS < surf0 * 6 / 10, "sun: the other way round");
  battleField.weather = WX_RAIN;
  Combatant c9 = mon(9, 50, AB_CLOUD_NINE);
  ck(battleField.weather == WX_RAIN && battleWeather(c9, tgt) == WX_NONE &&
     battleDamage(c9, tgt, SURF, false, 255) < surfR,
     "Cloud Nine: the rain is still up, but does nothing while it is out");

  // THUNDER / BLIZZARD
  battleField.weather = WX_RAIN;
  int miss = 0;
  for (int k = 0; k < 300; k++) { Combatant x = mon(25, 50), y = mon(143, 90); battleAct(x, y, THUNDER, lg); if (lg.missed) miss++; }
  ck(miss == 0, "THUNDER cannot miss in the rain (300 tries)");
  battleField.weather = WX_SUN; miss = 0;
  for (int k = 0; k < 400; k++) { Combatant x = mon(25, 50), y = mon(143, 90); battleAct(x, y, THUNDER, lg); if (lg.missed) miss++; }
  printf("      THUNDER in the sun missed %d/400\n", miss);
  ck(miss > 150 && miss < 250, "and lands only half the time in the sun");
  battleField.weather = WX_HAIL; miss = 0;
  for (int k = 0; k < 300; k++) { Combatant x = mon(131, 50), y = mon(143, 90); battleAct(x, y, BLIZZ, lg); if (lg.missed) miss++; }
  ck(miss == 0, "BLIZZARD cannot miss in hail");

  // speed
  battleFieldReset();
  Combatant slow = mon(7, 30, AB_SWIFT_SWIM), fast = mon(68, 60);
  ck(!battleMovesFirst(slow, TACKLE, fast, TACKLE), "without rain the slow one moves second");
  battleField.weather = WX_RAIN; battleField.turns = 5;
  ck(battleMovesFirst(slow, TACKLE, fast, TACKLE), "Swift Swim doubles its speed in the rain");
  slow.ability = AB_CHLOROPHYLL;
  ck(!battleMovesFirst(slow, TACKLE, fast, TACKLE), "Chlorophyll does nothing in the rain");
  battleField.weather = WX_SUN;
  ck(battleMovesFirst(slow, TACKLE, fast, TACKLE), "but doubles it in the sun");

  // sandstorm and hail at the end of the turn
  battleField.weather = WX_SAND; battleField.turns = 5;
  Combatant m1 = mon(68, 40), rock = mon(74, 40), coat = mon(68, 40, AB_OVERCOAT), guard = mon(68, 40, AB_MAGIC_GUARD);
  battleEndTurn(m1, lg);
  ck(m1.hp == m1.maxHp - m1.maxHp / 16 && lg.weatherHurt == WX_SAND, "sandstorm chips 1/16 off a non-ROCK/GROUND/STEEL");
  battleEndTurn(rock, lg); battleEndTurn(coat, lg); battleEndTurn(guard, lg);
  ck(rock.hp == rock.maxHp && coat.hp == coat.maxHp && guard.hp == guard.maxHp,
     "ROCK types, Overcoat and Magic Guard are spared");
  Combatant spAtk = mon(65, 50);
  battleField.weather = WX_NONE;
  uint16_t ps0 = battleDamage(spAtk, rock, PSYCHIC, false, 255);
  battleField.weather = WX_SAND;
  uint16_t psS = battleDamage(spAtk, rock, PSYCHIC, false, 255);
  ck(psS < ps0 * 75 / 100, "a ROCK type's special defence is 1.5x in a sandstorm");
  battleField.weather = WX_HAIL;
  Combatant m2 = mon(68, 40), ice = mon(87, 40), body = mon(68, 40, AB_ICE_BODY);
  body.hp = body.maxHp / 2;
  battleEndTurn(m2, lg); battleEndTurn(ice, lg); battleEndTurn(body, lg);
  ck(m2.hp < m2.maxHp && lg.weatherHurt == 0, "hail chips a non-ICE type");
  ck(ice.hp == ice.maxHp && body.hp > body.maxHp / 2, "ICE types are spared, and Ice Body heals");

  // rain and sun abilities
  battleField.weather = WX_RAIN;
  Combatant dish = mon(68, 40, AB_RAIN_DISH), dry = mon(68, 40, AB_DRY_SKIN), hyd = mon(68, 40, AB_HYDRATION);
  dish.hp = dry.hp = dish.maxHp / 2;
  hyd.ailment = AIL_BURN;
  battleEndTurn(dish, lg); battleEndTurn(dry, lg); battleEndTurn(hyd, lg);
  ck(dish.hp > dish.maxHp / 2 && dry.hp > dish.hp && hyd.ailment == AIL_NONE,
     "rain: Rain Dish heals 1/16, Dry Skin 1/8, Hydration washes the burn off");
  battleField.weather = WX_SUN;
  Combatant dry2 = mon(68, 40, AB_DRY_SKIN), leaf = mon(1, 40, AB_LEAF_GUARD);
  battleEndTurn(dry2, lg);
  ck(dry2.hp < dry2.maxHp, "sun: Dry Skin loses 1/8");
  Combatant gas = mon(1, 40);
  land(gas, leaf, mv("POISONPOWDER"), lg);       // (Bulbasaur is grass: use a non-powder)
  land(a, leaf, TWAVE, lg);
  ck(leaf.ailment == AIL_NONE, "Leaf Guard keeps any status off in the sun");

  // SOLAR BEAM
  battleField.weather = WX_SUN;
  Combatant sb = mon(3, 60), sbT = mon(143, 90);
  battleAct(sb, sbT, SOLAR, lg);
  ck(!lg.charged && lg.damage > 0, "SOLAR BEAM fires at once in the sun");
  battleField.weather = WX_NONE;
  uint16_t sol0 = battleDamage(sb, sbT, SOLAR, false, 255);
  battleField.weather = WX_RAIN;
  ck(battleDamage(sb, sbT, SOLAR, false, 255) < sol0 * 6 / 10, "and is half power in the rain");

  // Drizzle on entry
  battleFieldReset();
  Combatant kyo = mon(130, 50, AB_DRIZZLE), opp = mon(68, 50);
  battleSwitchIn(kyo, opp, lg);
  ck(battleField.weather == WX_RAIN && lg.weatherSet == WX_RAIN && (lg.abil[0] == AB_DRIZZLE),
     "Drizzle brings rain when it comes in");

  // the easy AI is random, but never pointless
  battleField.weather = WX_SAND; battleField.turns = 5;
  { Combatant e = mon(74, 20), f = mon(7, 20);
    e.moves[0] = SAND; e.moves[1] = TACKLE; e.moves[2] = e.moves[3] = 0;
    int sandPicks = 0;
    for (int k = 0; k < 200; k++) if (aiChooseMove(e, f, false) == SAND) sandPicks++;
    ck(sandPicks == 0, "the easy AI does not call a sandstorm into its own sandstorm");
    battleFieldReset();
    sandPicks = 0;
    for (int k = 0; k < 200; k++) if (aiChooseMove(e, f, false) == SAND) sandPicks++;
    ck(sandPicks > 60, "...but still does, at random, when the sky is clear"); }

  // the hard AI
  battleFieldReset();
  Combatant ai = mon(25, 40), gnd = mon(50, 40), norm = mon(143, 40);
  ai.moves[0] = TWAVE; ai.moves[1] = TACKLE; ai.moves[2] = ai.moves[3] = 0;
  ck(aiChooseMove(ai, gnd, true) == TACKLE, "the hard AI never aims THUNDER WAVE at a GROUND type");
  norm.ailment = AIL_BURN;
  ck(aiChooseMove(ai, norm, true) == TACKLE, "...or at one that already has a status");
  norm.ailment = AIL_NONE;
  ck(aiChooseMove(ai, norm, true) == TWAVE, "but paralyses a healthy, bulky foe it cannot hurt much");
  ai.moves[0] = RAIN;
  battleField.weather = WX_RAIN; battleField.turns = 5;
  ck(aiChooseMove(ai, norm, true) == TACKLE, "and does not call rain when it is already raining");
  battleFieldReset();

  // ============ on the battle screen ============
  setup();
  for (int i = 0; i < 4; i++) render();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  if (pet.isEgg()) pet.dbgHatchAs(7, false);
  for (int i = 0; i < PARTY_SLOTS; i++) party.releaseAt(i);
  squadMask = 0xFFFF; gymRegion = 0;
  battleField.weather = WX_SUN; battleField.turns = 3;       // left over from somewhere
  startTrainerBattle(0, false);
  render();
  ck(battleField.weather == WX_NONE, "every battle starts with clear skies");
  btlYou.moves[0] = RAIN;
  btlYou.hp = btlYou.maxHp;
  // Brock's GEODUDE knows SANDSTORM, which would replace the rain: TACKLE only
  btlFoe.moves[0] = TACKLE; btlFoe.moves[1] = btlFoe.moves[2] = btlFoe.moves[3] = 0;
  battleTap(233, 290);                 // FIGHT
  battleTap(149, 296);                 // move 0
  ck(battleField.weather == WX_RAIN && said("started to rain"), "RAIN DANCE on screen: it says so");
  render();
  bool stopped = false;
  btlYou.moves[0] = mv("GROWL");
  for (int t = 0; t < 400 && battleOpen && !stopped; t++) {
    if (btlMsgCount) { if (said("rain stopped")) stopped = true; battleTap(233, 320); continue; }
    btlYou.hp = btlYou.maxHp; btlFoe.hp = btlFoe.maxHp;
    // Brock's GEODUDE knows SANDSTORM, which would replace the rain: keep it to TACKLE
    btlFoe.moves[0] = TACKLE; btlFoe.moves[1] = btlFoe.moves[2] = btlFoe.moves[3] = 0;
    if (btlMenu != 1) { battleTap(233, 290); continue; }
    battleTap(149, 296);
  }
  ck(stopped && battleField.weather == WX_NONE, "and says when it stops");
  battleTap(317, 348); battleTap(149, 348);   // RUN, YES

  // ============ switching out restarts TOXIC's count (through the real switch list) ============
  {
    startTrainerBattle(0, false);
    render();
    btlSquadN = 2; btlSquadAt = 0;
    btlSquad[1] = mon(25, 20); btlSquad[1].hp = btlSquad[1].maxHp;
    btlYou.ailment = AIL_POISON; btlYou.toxicN = 5;
    btlFoe.ailment = AIL_POISON; btlFoe.toxicN = 5;
    btlMsgCount = 0; btlForcedPick = true; btlMenu = 2;
    battleTap(69 + 168 + 80, 274 + 22);        // slot 1 of the switch list
    ck(btlSquadAt == 1 && btlSquad[0].ailment == AIL_POISON && btlSquad[0].toxicN == 1,
       "switching out: still badly poisoned, but the count starts over at 1/16");
    ck(btlFoe.toxicN == 5, "...and the foe that stayed in keeps its count");
    battleOpen = false;
  }

  // ============ over LAN: the host SENDS the weather (read off the real packet) ============
  {
    lan.begin(true, "HOST");
    snprintf(lan.peerName, sizeof lan.peerName, "%s", "RIVAL");
    Combatant me = mon(130, 50), them = mon(68, 50);
    LinkMon lm; linkMonFrom(lm, me); lan.addMon(lm);
    linkMonFrom(lm, them); lan.theirs[0] = lm; lan.theirsN = 1;
    lan.state = LINK_READY;
    lan.send = capture;
    startLinkBattle();
    btlYou.ability = AB_NONE; btlFoe.ability = AB_NONE;
    btlYou.moves[0] = HAIL; btlFoe.moves[0] = TACKLE;
    btlMyAct = LINK_ACT_MOVE(0); lan.pendingAct = LINK_ACT_MOVE(0);
    sent = 0;
    render();
    LinkResult got{}; memcpy(&got, lastPkt + 3, sizeof got);
    ck(sent >= 1 && lastPkt[0] == LM_RESULT && battleField.weather == WX_HAIL &&
       ((got.flags >> 5) & 7) == WX_HAIL, "host: the hail it called goes out in the result");
    battleOpen = false; btlLink = false;
  }

  // ============ over LAN: the guest is told the weather ============
  battleFieldReset();
  btlLink = true; btlLinkHost = false; btlOver = false; btlMsgCount = 0;
  battleOpen = true;
  lan.state = LINK_READY;
  LinkResult r{};
  r.hostHp = btlFoe.hp ? btlFoe.hp : 10; r.guestHp = btlYou.hp ? btlYou.hp : 10;
  r.hostMove = SAND; r.flags = (uint8_t)(WX_SAND << 5);
  memcpy(lan.result, &r, sizeof r); lan.resultN = sizeof r; lan.resultNew = true;
  render();
  ck(battleField.weather == WX_SAND && said("sandstorm"), "guest: the host's SANDSTORM is shown and announced");
  r.flags = 0; r.hostMove = 0;
  memcpy(lan.result, &r, sizeof r); lan.resultNew = true;
  render();
  ck(battleField.weather == WX_NONE && said("subsided"), "guest: and so is its end");
  btlLink = false; battleOpen = false;

  printf(bad ? "\n%d FAILED\n" : "\nall passed\n", bad);
  return bad ? 1 : 0;
}
