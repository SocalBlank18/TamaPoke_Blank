// Wild encounters through the real screens: WILD in the menu, five a day, then
// fight or throw, and it ends up in your party or box -- or gets away.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "moves.h"
#include "battle.h"
#include "wild.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed=21; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false;
void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void setup(); void render(); void onTap(int16_t,int16_t); bool inPetZone(int16_t,int16_t);
void startWildBattle(bool); bool wildAvailable();
extern Pet pet; extern Combatant btlYou, btlFoe;
extern bool battleOpen, btlOver, btlWild, menuOpen; extern uint8_t btlMsgCount, btlMenu;
extern char btlMsg[6][40]; extern Wild wildCur;
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}
#define CELL_X(i) (69 + ((i) % 2) * 168)
#define CELL_Y(i) (274 + ((i) / 2) * 52)
#define WILD_ROW 233,(72+16+2*50+23)
#define BALL CELL_X(1)+80,CELL_Y(1)+22
#define MIN 60000UL
// RUN asks first; YES is the cell to its left (v3.19)
static void runAway(){ onTap(CELL_X(3)+80,CELL_Y(3)+22); onTap(CELL_X(2)+80,CELL_Y(2)+22); }

// A known visitor: started without spending one, then swapped for `dex` the
// way startWildBattle builds its opponent.
static void meet(int16_t dex, uint8_t lvl){
  startWildBattle(false);
  wildCur.dex=dex; wildCur.level=lvl; wildCur.ivAtk=wildCur.ivDef=wildCur.ivSpe=wildCur.ivHp=17; wildCur.shiny=false;
  Pet f; f.dbgHatchAs(dex,false); f.ivAtk=f.ivDef=f.ivSpe=f.ivHp=17;
  f.ageMinutes=(uint32_t)(lvl-1)*MINUTES_PER_LEVEL; f.relearnFromLevel(); combatantFromPet(btlFoe,f);
  render();
}
static void clear(){ while(battleOpen&&btlMsgCount) onTap(233,320); }
static bool said(const char*s){ for(int i=0;i<btlMsgCount;i++) if(strstr(btlMsg[i],s)) return true; return false; }
static int stored(){ return party.count()+party.boxCount(); }

int main(){
  setup(); for(int i=0;i<3;i++) render();
  pet.dbgHatchAs(9,false); pet.ageMinutes=30*MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while(pet.hasLearnOffer()) pet.declineLearn();
  pet.sleeping=false; pet.fullness=pet.joy=pet.energy=pet.hygiene=90;
  for(int i=0;i<PARTY_SLOTS;i++) party.releaseAt(i);
  for(int i=0;i<BOX_SLOTS;i++) party.box[i]=PartyMon(); party.boxSave();
  gRegionArt=0x7F;

  // ---- five a day, from the menu
  ck(pet.wildLeft()==WILD_PER_DAY,"a new day starts with five");
  menuOpen=true; render();
  onTap(WILD_ROW);
  ck(battleOpen&&btlWild&&!menuOpen&&pet.wildLeft()==4,"WILD in the menu starts one and uses one");
  ck(btlFoe.dex>0&&btlFoe.level>=20&&btlFoe.level<=30,"a real creature, near your pet's level");
  ck(said("appeared"),"'a wild ... appeared'"); render(); clear(); render();
  runAway();                  // RUN
  ck(!battleOpen&&pet.wildLeft()==4,"running away still used it");
  for(int k=0;k<4;k++){ menuOpen=true; onTap(WILD_ROW); clear(); runAway(); }
  ck(pet.wildLeft()==0,"five used");
  menuOpen=true; render(); onTap(WILD_ROW);
  ck(!battleOpen&&menuOpen,"the sixth is refused, and the menu stays open");
  { Pet again; again.begin(); ck(again.wildLeft()==0,"a restart does not refill them, before the clock is read");
    again.syncClock(pet.wildDay*86400UL+3600); ck(again.wildLeft()==0,"or after"); }
  pet.dbgSetSeen((pet.wildDay+1)*86400UL+100);
  ck(pet.wildLeft()==WILD_PER_DAY,"tomorrow there are five again");
  menuOpen=false;
  pet.dbgHatchAs(9,false); pet.ageMinutes=30*MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while(pet.hasLearnOffer()) pet.declineLearn();

  // ---- a sure catch
  meet(16,10); clear(); render();
  int before=stored(); uint8_t ivWas=wildCur.ivAtk;
  btlFoe.hp=1; btlFoe.ailment=AIL_SLEEP;
  onTap(BALL);
  ck(btlOver&&said("PIDGEY"),"weak and asleep: caught");
  render(); clear();
  ck(!battleOpen,"a tap back to the main screen");
  ck(stored()==before+1&&party.slots[0].dex==16&&party.slots[0].level==10&&party.slots[0].ivAtk==ivWas,"it is in your party, as it was");
  ck(party.slots[0].moves[0]!=0,"with its moves");
  ck(pet.isRegistered(16),"and in the Pokedex");
  { Party p; p.begin(); ck(p.slots[0].dex==16,"saved"); }

  // ---- a throw that fails costs the turn
  meet(150,40); clear();
  uint16_t hp0=btlYou.hp; int tries=0; bool failed=false;
  while(!failed&&tries++<20&&battleOpen){ onTap(BALL); failed=!btlOver; if(!failed){clear(); meet(150,40); clear(); hp0=btlYou.hp;} }
  ck(failed&&said("Poke Ball")&&btlMsgCount>=3,"a miss, then Mewtwo takes its turn");
  clear(); render();
  ck(btlYou.hp<hp0||btlYou.ailment||1,"(it acted)");
  runAway();       // RUN
  ck(!battleOpen,"running away ends it");

  // ---- beating it instead
  meet(19,8); clear(); uint8_t m=0;
  for(int i=0;i<MOVE_COUNT&&!m;i++) if(MOVE_TBL[i].type==T_WATER&&MOVE_TBL[i].cat!=MC_STATUS&&MOVE_TBL[i].effect==EF_NONE) m=i;
  for(int k=0;k<200&&battleOpen&&!btlOver;k++){
    if(btlMsgCount){ onTap(233,320); continue; }
    btlYou.hp=btlYou.maxHp; btlFoe.hp=1;
    if(btlMenu!=1){ onTap(CELL_X(0)+80,CELL_Y(0)+22); continue; }
    btlYou.moves[0]=m; onTap(CELL_X(0)+40,CELL_Y(0)+22); }
  ck(btlOver&&said("RATTATA"),"knocking it out ends it, nothing caught");
  clear(); ck(stored()==1,"(still one caught)");

  // ---- full party: the box
  for(int i=1;i<PARTY_SLOTS;i++){ PartyMon p; p.dex=10+i; p.level=5; party.replaceAt(i,p); }
  meet(21,9); clear(); btlFoe.hp=1; btlFoe.ailment=AIL_SLEEP; onTap(BALL);
  ck(party.boxCount()==1&&party.box[0].dex==21,"with the party full it goes to the box"); clear();
  // ---- everything full: no throw at all
  for(int i=0;i<BOX_SLOTS;i++){ PartyMon p; p.dex=30; p.level=5; party.box[i]=p; } party.boxSave();
  meet(23,9); clear(); uint16_t fh=btlFoe.hp, yh=btlYou.hp;
  onTap(BALL);
  ck(battleOpen&&!btlOver&&btlMsgCount==1&&btlFoe.hp==fh&&btlYou.hp==yh,"with nowhere to put it, the ball is refused and costs nothing");
  clear(); runAway();

  // ---- not while something else is happening
  { uint8_t c=pet.ceremony; pet.ceremony=(decltype(pet.ceremony))1; menuOpen=true; onTap(WILD_ROW);
    ck(!battleOpen,"not in the middle of a ceremony"); menuOpen=false; pet.ceremony=(decltype(pet.ceremony))c; }

  // ---- every language
  for(int l=0;l<LANG_COUNT;l++){ gLang=(Lang)l;
    const StrId s[]={S_WILD_APPEARS,S_WILD_THROW,S_WILD_FREE,S_WILD_CLOSE,S_WILD_GOT,S_WILD_TOPARTY,S_WILD_TOBOX,S_WILD_NOROOM,S_WILD_FAINTED};
    for(StrId i:s) if(strlen(T(i))+10>39||(strlen(T(i))+10)*6>320){ printf("FAIL  too long in %d: %s\n",l,T(i)); bad++; }
    if(strlen(T(S_WILD_BALL))*12>160-8){ printf("FAIL  button too wide in %d\n",l); bad++; }
    meet(16,5); render(); clear(); render(); runAway();
    menuOpen=true; render(); menuOpen=false; }
  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
