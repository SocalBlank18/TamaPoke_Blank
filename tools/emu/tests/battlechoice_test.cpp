// Three battle rules (v3.19), each driven through the real sketch or engine:
//   1. after YOUR creature faints you choose who goes in, any of up to six,
//      and the choice is free -- over LAN the guest chooses its own
//   2. RUN asks first, and a double tap on RUN cannot throw a fight away
//   3. DIG and FLY take their user out of reach while they wind up
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "battle.h"
#include "link.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed = 21; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }

void setup(); void render(); void battleTap(int16_t, int16_t);
void startTrainerBattle(uint8_t idx, bool hard);
void startLinkBattle();
extern Pet pet;
extern Link lan;
extern bool battleOpen, btlOver, btlLink, btlLinkHost;
extern bool btlPickDue, btlForcedPick, btlAwaitPeerPick, btlRunAsk;
extern Combatant btlYou, btlFoe, btlSquad[], btlFoeSquad[];
extern uint8_t btlSquadN, btlSquadAt, btlFoeAt, btlFoeSquadN, btlMenu, btlMsgCount, btlMyAct;
extern char btlMsg[6][40];
extern uint16_t squadMask;
extern uint8_t gymRegion;

static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

// the battle screen's own geometry (TamaPoke.ino, BTL_CELL_* / BTL_PICK6_*)
#define CX_(i) (69 + ((i) % 2) * 168 + 80)
#define CY_(i) (274 + ((i) / 2) * 52 + 22)
#define FIGHT 233, 290
#define RUN CX_(3), CY_(3)
#define YES CX_(2), CY_(2)
#define BACKB 233, 400
#define MSG 233, 320
// rows drop 10 px after a faint (no BACK below them)
static void pick6(int i, int &x, int &y) { x = CX_(i); y = 268 + (i / 2) * 42 + 19; }

static uint8_t mv(const char *n) {
  for (uint8_t i = 1; i < MOVE_COUNT; i++) if (!strcmp(MOVE_TBL[i].name, n)) return i;
  printf("no move %s\n", n); exit(2);
}
static bool said(const char *frag) {
  for (int i = 0; i < btlMsgCount && i < 6; i++) if (strstr(btlMsg[i], frag)) return true;
  return false;
}
static Combatant mon(int16_t dex, uint8_t lvl, uint8_t ab = AB_NONE) {
  Pet p; p.dbgHatchAs(dex, false); p.ivAtk = p.ivDef = p.ivSpe = p.ivHp = 20;
  p.ageMinutes = (uint32_t)(lvl - 1) * MINUTES_PER_LEVEL; p.relearnFromLevel();
  Combatant c; combatantFromPet(c, p); c.ability = ab; return c;
}
static LinkMon lmon(int16_t dex, uint8_t lvl, const char *nm) {
  Combatant c = mon(dex, lvl); snprintf(c.name, sizeof c.name, "%s", nm);
  LinkMon m; linkMonFrom(m, c); return m;
}
static int sent = 0; static uint8_t lastPkt[64];
static void capture(void *, const uint8_t *b, uint8_t n) { sent++; memcpy(lastPkt, b, n < 64 ? n : 64); }

// Taps until your active creature has fainted and the pick is up, keeping the
// foe healthy and you on 1 HP so the foe's first hit does it.
static bool faintYours(int maxTaps = 400) {
  for (int t = 0; t < maxTaps && battleOpen && !btlForcedPick; t++) {
    if (btlMsgCount) { battleTap(MSG); continue; }
    btlFoe.hp = btlFoe.maxHp;
    if (!btlYou.fainted() && btlYou.hp > 1) btlYou.hp = 1;
    if (btlMenu != 1) { battleTap(FIGHT); continue; }
    btlYou.moves[0] = mv("GROWL");
    battleTap(CX_(0) - 40, CY_(0));
  }
  render();
  return btlForcedPick;
}

int main() {
  setup();
  for (int i = 0; i < 4; i++) render();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  if (pet.isEgg()) pet.dbgHatchAs(6, false);
  pet.ageMinutes = 20 * MINUTES_PER_LEVEL;
  pet.relearnFromLevel();
  while (pet.hasLearnOffer()) pet.declineLearn();
  setLang(LANG_EN);
  TurnLog lg;

  // ===================== 3. DIG and FLY (the engine) =====================
  {
    const uint8_t DIG = mv("DIG"), FLY = mv("FLY"), TACKLE = mv("TACKLE"),
                  SWIFT = mv("SWIFT"), GROWL = mv("GROWL"), SD = mv("SWORDS DANCE"),
                  SOLAR = mv("SOLAR BEAM");
    Combatant a = mon(50, 40, AB_NONE), d = mon(68, 40, AB_NONE);
    battleAct(a, d, DIG, lg);
    ck(lg.charged && battleHidden(a), "DIG's first turn: the user goes underground");
    battleAct(d, a, TACKLE, lg);
    ck(lg.missed && lg.dodged && a.hp == a.maxHp, "a TACKLE at it misses");
    battleAct(d, a, SWIFT, lg);
    ck(lg.dodged && a.hp == a.maxHp, "so does SWIFT, which otherwise never misses");
    battleAct(d, a, GROWL, lg);
    ck(lg.dodged && a.stage[SI_ATK] == 0, "and a GROWL aimed at it");
    battleAct(d, a, SD, lg);
    ck(!lg.dodged && d.stage[SI_ATK] == 2, "a move on yourself still works meanwhile");
    battleAct(a, d, TACKLE, lg);          // the picked move is ignored: DIG fires
    ck(lg.move == DIG && lg.damage && !battleHidden(a), "turn two: DIG strikes and it is back");
    battleAct(d, a, TACKLE, lg);
    ck(!lg.dodged, "...and can be hit again");

    Combatant f = mon(18, 40, AB_NONE);
    battleAct(f, d, FLY, lg);
    ck(lg.charged && battleHidden(f), "FLY's first turn: up in the air");
    battleAct(d, f, TACKLE, lg);
    ck(lg.dodged, "nothing reaches it there either");

    Combatant s = mon(1, 40, AB_NONE);
    battleAct(s, d, SOLAR, lg);
    ck(lg.charged && !battleHidden(s), "SOLAR BEAM also winds up, but stays in reach");
    battleAct(d, s, TACKLE, lg);
    ck(!lg.dodged, "so it can be hit while it charges");

    a = mon(50, 40, AB_NONE); d = mon(68, 40, AB_NO_GUARD);
    battleAct(a, d, DIG, lg);
    battleAct(d, a, TACKLE, lg);
    ck(!lg.dodged && a.hp < a.maxHp, "No Guard reaches it anyway, as in the games");

    // the hard AI does not waste its turn on a creature it cannot reach
    a = mon(50, 40, AB_NONE); d = mon(68, 40, AB_NONE);
    battleAct(a, d, DIG, lg);
    d.moves[0] = TACKLE; d.moves[1] = SD; d.moves[2] = d.moves[3] = 0;
    ck(aiChooseMove(d, a, true) == SD, "the hard AI sets up while its target is underground");
    Combatant low = mon(50, 40, AB_NONE); low.hp = 1;
    ck(aiChooseMove(d, low, true) == TACKLE, "...and attacks when it can reach (a kill is on)");
  }

  // ===================== 0. a leader's Pokemon have FIXED abilities =====================
  for (int i = 0; i < PARTY_SLOTS; i++) party.releaseAt(i);
  squadMask = 0xFFFF;
  gymRegion = 0;
  {
    bool fixed = true;
    for (int k = 0; k < 12; k++) {            // twelve fresh starts against Brock
      startTrainerBattle(0, false);
      if (btlFoe.dex != 74 || btlFoe.ability != AB_ROCK_HEAD) fixed = false;
      battleTap(RUN); battleTap(YES);
    }
    ck(fixed, "Brock's GEODUDE has ROCK HEAD every time, as in FireRed (not rolled)");
    // ROCK HEAD is one of ONIX's two modern abilities, so a single look could
    // pass by luck with the rule broken: eight replacements cannot (1 in 256).
    int onixRight = 0;
    for (int k = 0; k < 8; k++) {
      startTrainerBattle(0, false);
      render();
      btlYou.hp = btlYou.maxHp; btlFoe.hp = 1;
      for (int t = 0; t < 200 && battleOpen && btlFoe.dex == 74; t++) {
        if (btlMsgCount) { battleTap(MSG); continue; }
        btlYou.hp = btlYou.maxHp; if (btlFoe.hp > 1) btlFoe.hp = 1;
        if (btlMenu != 1) { battleTap(FIGHT); continue; }
        btlYou.moves[0] = mv("SWIFT"); battleTap(CX_(0) - 40, CY_(0));
      }
      if (btlFoe.dex == 95 && btlFoe.ability == AB_ROCK_HEAD) onixRight++;
      battleTap(RUN); battleTap(YES);
    }
    ck(onixRight == 8, "and the ONIX he sends out next is built the same way: ROCK HEAD, 8 of 8");
  }

  // ===================== 2. RUN asks first =====================
  for (int i = 0; i < PARTY_SLOTS; i++) party.releaseAt(i);
  squadMask = 0xFFFF;
  startTrainerBattle(0, false);
  render();
  ck(battleOpen && !btlRunAsk, "a gym battle starts");
  battleTap(RUN);
  ck(battleOpen && btlRunAsk, "RUN asks instead of leaving");
  render();
  battleTap(FIGHT);
  ck(battleOpen && btlRunAsk, "a tap elsewhere leaves the question up");
  battleTap(RUN);
  ck(battleOpen && !btlRunAsk, "tapping RUN twice lands on NO, so the fight goes on");
  battleTap(RUN); battleTap(YES);
  ck(!battleOpen, "RUN, then YES, leaves the battle");

  // ===================== 1. choose who goes in =====================
  for (int i = 0; i < 5; i++) {
    PartyMon m; m.dex = 25 + i; m.level = 30; m.ivAtk = m.ivDef = m.ivSpe = m.ivHp = 20;
    m.moves[0] = mv("TACKLE");
    party.add(m);
  }
  startTrainerBattle(0, false);
  render();
  ck(battleOpen && btlSquadN == 6, "a squad of six: the pet and five banked");
  ck(faintYours(), "when yours faints, the pick opens");
  ck(battleOpen && !btlOver && btlMenu == 2 && btlSquadAt == 0, "nothing was sent out for you");
  battleTap(BACKB);
  ck(btlForcedPick, "there is no backing out of it");
  battleTap(CX_(0), CY_(0) - 20);
  ck(btlForcedPick && btlSquadAt == 0, "the fainted one cannot be chosen");
  uint16_t foeHp = btlFoe.hp;
  int x, y; pick6(5, x, y);
  battleTap(x, y);
  ck(!btlForcedPick && btlSquadAt == 5 && btlYou.dex == 29,
     "the SIXTH can be chosen (the old screen only ever drew four)");
  // a spent turn would show up as the foe's move in the narration, not in its HP
  ck(btlFoe.hp == foeHp && btlMsgCount == 1 && said("Go"),
     "and it comes in free: the only message is \"Go\", the foe did not get a move");

  // the old by-index rule ended the fight while a switched-out one still stood
  for (int i = 0; i < PARTY_SLOTS; i++) party.releaseAt(i);
  { PartyMon m; m.dex = 25; m.level = 30; m.ivAtk = m.ivDef = m.ivSpe = m.ivHp = 20;
    m.moves[0] = mv("TACKLE"); party.add(m); }
  startTrainerBattle(0, false);
  render();
  ck(btlSquadN == 2, "a squad of two");
  btlMenu = 2; battleTap(CX_(1), CY_(1));     // switch to the banked one (costs a turn)
  for (int t = 0; t < 20 && btlMsgCount; t++) battleTap(MSG);
  ck(btlSquadAt == 1, "switched to the second");
  ck(faintYours(), "the second faints with the FIRST still standing: you choose, it is not over");
  ck(!btlOver, "the battle carries on");
  battleTap(CX_(0), CY_(0));
  ck(btlSquadAt == 0 && !btlYou.fainted(), "and the first goes back in");
  battleTap(RUN); battleTap(YES);

  // ===================== 1b. over LAN, the guest chooses its own =====================
  lan.begin(true, "HOST");
  snprintf(lan.peerName, sizeof lan.peerName, "%s", "RIVAL");
  lan.addMon(lmon(150, 60, "MEW2"));
  lan.theirs[0] = lmon(25, 30, "A"); lan.theirs[1] = lmon(7, 30, "B"); lan.theirs[2] = lmon(1, 30, "C");
  lan.theirsN = 3;
  lan.state = LINK_READY;
  lan.send = capture;
  startLinkBattle();
  ck(battleOpen && btlLinkHost && btlFoeSquadN == 3, "host: a linked battle against three");
  btlYou.moves[0] = mv("SWIFT");
  btlFoe.hp = 1;
  btlMyAct = LINK_ACT_MOVE(0);
  lan.pendingAct = LINK_ACT_MOVE(0);
  render();
  ck(btlFoe.fainted() && btlAwaitPeerPick && btlFoeAt == 0,
     "host: the rival's creature faints and the host WAITS -- it does not pick for them");
  btlMsgCount = 0;
  sent = 0;
  lan.pendingAct = LINK_ACT_SWITCH_TO(2);
  render();
  ck(!btlAwaitPeerPick && btlFoeAt == 2 && btlFoe.dex == 1, "host: the rival's choice comes in (C, not the next in line)");
  ck(sent >= 1 && lastPkt[0] == LM_RESULT, "host: and the guest is answered with a result");

  // a choice that makes no sense must not stall the fight
  btlFoe.hp = 1; btlMsgCount = 0;
  btlMyAct = LINK_ACT_MOVE(0); lan.pendingAct = LINK_ACT_MOVE(0);
  render();
  ck(btlAwaitPeerPick, "host: waits again");
  btlMsgCount = 0;
  lan.pendingAct = LINK_ACT_SWITCH_TO(2);         // the one that just fainted
  render();
  ck(!btlAwaitPeerPick && btlFoeAt == 1, "host: an impossible pick falls back to the one still standing");

  // the host TELLS the guest its creature has gone underground (read off the packet it sent)
  btlMsgCount = 0; sent = 0;
  btlYou.moves[0] = mv("DIG");
  btlMyAct = LINK_ACT_MOVE(0); lan.pendingAct = LINK_ACT_MOVE(0);
  render();
  {
    LinkResult got{};
    memcpy(&got, lastPkt + 3, sizeof got);
    ck(sent >= 1 && lastPkt[0] == LM_RESULT && battleHidden(btlYou) && (got.flags & 0x08),
       "host: its DIG goes out flagged, so the guest can hide it too");
  }
  btlYou.charging = 0;

  // the guest side
  btlLinkHost = false; btlLink = true; btlOver = false; btlMsgCount = 0; btlMenu = 0;
  btlSquadN = 3; btlSquadAt = 0;
  btlSquad[0] = mon(25, 30, AB_NONE); btlSquad[1] = mon(7, 30, AB_NONE); btlSquad[2] = mon(1, 30, AB_NONE);
  btlYou = btlSquad[0];
  lan.state = LINK_READY;
  LinkResult r{};
  r.hostHp = 50; r.guestHp = 0; r.hostMove = mv("TACKLE"); r.guestDmg = 30;
  r.hostIdx = 0; r.guestIdx = 0; r.flags = 0x04;
  memcpy(lan.result, &r, sizeof r); lan.resultN = sizeof r; lan.resultNew = true;
  render();
  ck(btlYou.fainted() && btlPickDue, "guest: its creature fainted, a pick is due");
  for (int t = 0; t < 10 && btlMsgCount; t++) battleTap(MSG);
  render();
  ck(btlForcedPick, "guest: after the narration, it chooses");
  sent = 0;
  battleTap(CX_(2), CY_(2) - 20);
  ck(sent == 1 && lastPkt[0] == LM_ACT && LINK_ACT_IS_SWITCH(lastPkt[3]) && LINK_ACT_SLOT(lastPkt[3]) == 2,
     "guest: its choice goes to the host");
  ck(btlSquadAt == 0, "guest: and it does not switch until the host says so");
  r.guestHp = btlSquad[2].maxHp; r.guestIdx = 2; r.hostMove = 0; r.guestDmg = 0; r.flags = 0;
  memcpy(lan.result, &r, sizeof r); lan.resultNew = true;
  render();
  ck(btlSquadAt == 2, "guest: the host's answer brings it in");

  // DIG on the guest's screen: it is told by the host's flag, not by guessing
  r.hostMove = mv("DIG"); r.flags = 0x08; r.guestIdx = 2;
  memcpy(lan.result, &r, sizeof r); lan.resultNew = true;
  render();
  ck(said("underground"), "guest: the host's DIG reads as burrowing underground");
  btlLink = false;

  printf(bad ? "\n%d FAILED\n" : "\nall passed\n", bad);
  return bad ? 1 : 0;
}
