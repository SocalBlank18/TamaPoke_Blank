// Battle Tower runs through the real screens: gym chooser, tower, picker,
// battles. Fights are rigged one way or the other; what is checked is the run.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "moves.h"
#include "battle.h"
#include "trainers.h"
#include "tower.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed=9; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false;
void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void setup(); void render(); void onTap(int16_t,int16_t); void onSwipe(int); void onSwipeV(int);
uint8_t uiCurrentScreen(); uint8_t squadCap(uint8_t,bool);
extern const char *const SCREEN_NAME[];
extern Pet pet; extern Combatant btlYou, btlFoe, btlSquad[], btlFoeSquad[];
extern bool btlForcedPick;
extern bool battleOpen, btlOver, gymOpen, gymPick, pickOpen, towerOpen, towerRun, btlTower, btlHard;
extern uint8_t btlMsgCount, btlMenu, btlSquadN, btlFoeSquadN, towerGain;
extern uint16_t towerWins; extern TowerFoe towerCur, towerNext;
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}
static bool on(const char*n){ return !strcmp(SCREEN_NAME[uiCurrentScreen()],n); }

#define CELL_X(i) (69 + ((i) % 2) * 168)
#define CELL_Y(i) (286 + ((i) / 2) * 52)
static uint8_t sureHit=0;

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

// Plays the current fight to its end and the tap after. Returns true if won.
static bool fight(bool win){
  for(int taps=0;battleOpen&&taps<4000;taps++){
    if(btlMsgCount){ onTap(233,320); continue; }
    // after a faint you choose who goes in: take the first one standing
    if(btlForcedPick){ for(int i=0;i<btlSquadN&&btlForcedPick;i++) onTap(CELL_X(i)+40,CELL_Y(i)+20); continue; }
    if(win){ btlYou.hp=btlYou.maxHp; btlYou.ailment=AIL_NONE; if(btlFoe.hp>1) btlFoe.hp=1; }
    else { btlFoe.hp=btlFoe.maxHp; if(btlYou.hp>1) btlYou.hp=1; }
    if(btlMenu!=1){ onTap(233,CELL_Y(0)+20); continue; }
    btlYou.moves[0]=landsOn(btlYou,btlFoe); onTap(CELL_X(0)+40,CELL_Y(0)+20);
  }
  return !battleOpen;
}
static void toTower(){ gymOpen=true; gymPick=true; render(); onTap(239+78,336+20); }
#define GO 233,284
#define QUIT 233,344
#define BACK 233,400

int main(){
  emuSetTimeScale(50);
  setup(); for(int i=0;i<3;i++) render();
  for(int m=1;m<MOVE_COUNT&&!sureHit;m++)
    if(MOVE_TBL[m].type==T_WATER&&MOVE_TBL[m].cat!=MC_STATUS&&MOVE_TBL[m].effect==EF_NONE) sureHit=m;
  pet.dbgHatchAs(150,false);
  pet.ageMinutes=98*MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while(pet.hasLearnOffer()) pet.declineLearn();
  pet.trAtk=pet.trDef=pet.trSpe=0;
  for(int i=0;i<4;i++){ PartyMon m; m.dex=9+i; m.level=70; m.ivAtk=m.ivDef=m.ivSpe=m.ivHp=20; m.moves[0]=sureHit; party.replaceAt(i,m); }
  gRegionArt = 0x3;                                 // Kanto and Johto on the card

  toTower();
  ck(on("tower"),"the gym chooser's TOWER button opens it"); render();
  ck(!towerRun&&pet.towerBest==0,"no run yet, no record");
  onTap(GO);
  ck(pickOpen&&squadCap(0xFE,false)==TOWER_TEAM,"START picks a team of three"); render();
  onTap(300,366);
  ck(battleOpen&&btlTower&&btlSquadN==3,"and the first fight begins");
  ck(btlSquad[0].level==TOWER_LEVEL&&btlSquad[1].level==TOWER_LEVEL,"a Lv.99 pet and Lv.70 party fight at Lv.50");
  ck(btlFoeSquadN==3&&btlFoe.level==TOWER_LEVEL,"against three at Lv.50");
  { bool ok=true; for(int i=0;i<btlFoeSquadN;i++) ok&=btlFoeSquad[i].dex>=1&&btlFoeSquad[i].dex<=251;
    ck(ok,"all from regions whose sprites are on the card"); }
  render();

  uint16_t tr0=pet.trAtk+pet.trDef+pet.trSpe;
  bool sawBoss=false, bossHard=false, foesAll=true;
  for(int b=1;b<=7;b++){
    if(b>1){ ck(on("tower")||b>2,"(between fights)"); onTap(GO); }
    if(towerCur.boss){ sawBoss=b==7; bossHard=btlHard&&towerCur.name[0]; }
    uint8_t sent=0; 
    for(int taps=0;battleOpen&&taps<4000;taps++){
      if(btlMsgCount){ onTap(233,320); continue; }
      sent|=1<<0; btlYou.hp=btlYou.maxHp; if(btlFoe.hp>1) btlFoe.hp=1;
      if(btlMenu!=1){ onTap(233,CELL_Y(0)+20); continue; }
      btlYou.moves[0]=landsOn(btlYou,btlFoe); onTap(CELL_X(0)+40,CELL_Y(0)+20);
    }
    foesAll&=towerWins==b;
    if(b==1){ ck(on("tower")&&towerRun,"a win brings you back to the tower, run still on"); render(); }
  }
  ck(foesAll&&towerWins==7,"seven wins counted one by one");
  ck(sawBoss&&bossHard,"battle 7 was a Champion, playing hard");
  ck(pet.towerBest==7,"the record follows the run");
  { Pet again; again.begin(); ck(again.towerBest==7,"and survives a restart"); }
  ck(pet.trAtk+pet.trDef+pet.trSpe>tr0,"wins trained the live pet");

  onTap(BACK); ck(!on("tower")&&towerRun,"leaving the screen keeps the run");
  toTower(); ck(towerRun&&towerWins==7,"and coming back finds it"); render();
  onTap(QUIT); ck(towerRun,"QUIT on a streak asks first"); render();
  onTap(233,200);
  onTap(GO); ck(btlTower&&btlHard&&!towerCur.boss,"battle 8 plays hard");
  onTap(277,358);                                   // RUN
  onTap(CELL_X(2)+80,CELL_Y(2)+22);                 // ...and YES
  ck(on("tower")&&!towerRun&&pet.towerBest==7,"running away ends the run, the record stays"); render();

  onTap(GO); onTap(300,366); fight(false);
  ck(on("tower")&&!towerRun&&towerWins==0&&pet.towerBest==7,"losing battle 1 is a 0-win run");
  onTap(GO); onTap(300,366); fight(true);
  onTap(QUIT); ck(towerRun,"(one win: QUIT still asks)"); onTap(QUIT);
  ck(!towerRun,"and a second tap quits");
  onSwipeV(1); ck(gymOpen&&gymPick&&!towerOpen,"a vertical swipe goes back to the gym chooser");

  // every language, both states
  for(int l=0;l<LANG_COUNT;l++){ gLang=(Lang)l;
    const StrId s[]={S_TOWER_RULES,S_TOWER_BEST,S_TOWER_STREAK,S_TOWER_BOSS,S_TOWER_OVER,S_TOWER_RECORD,S_TOWER_BATTLE};
    for(StrId i:s) if((strlen(T(i))+12)*6>380){ printf("FAIL  too wide in %d: %s\n",l,T(i)); bad++; }
    const StrId b[]={S_TOWER_START,S_TOWER_QUIT,S_FIGHT};
    for(StrId i:b) if(strlen(T(i))*12>214){ printf("FAIL  button too wide in %d: %s\n",l,T(i)); bad++; }
    if(strlen(T(S_TOWER_BTN))*12>156-12){ printf("FAIL  chooser button too wide in %d\n",l); bad++; }
    toTower(); render(); towerRun=true; render(); towerRun=false; gymOpen=gymPick=true; render(); }
  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
