// Raising a party or box creature instead of the one you have: through the
// real sheets, both directions, and the rules that keep it honest.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed=3; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false;
void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void setup(); void render(); void onTap(int16_t,int16_t); bool sheetRaises(bool);
extern Pet pet; extern bool partyOpen, boxOpen; extern uint8_t partyDetail, boxDetail;
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}
#define RAISE 70+90,336+24

static PartyMon mon(int16_t d,uint16_t lv,const char*n){ PartyMon m; m.dex=d; m.level=lv; m.medals=3;
  m.ivAtk=11; m.ivDef=12; m.ivSpe=13; m.ivHp=14; m.trAtk=5; m.trDef=6; m.trSpe=7; m.moves[0]=33; m.moves[1]=16;
  snprintf(m.nick,sizeof(m.nick),"%s",n); return m; }
static int total(){ return party.count()+party.boxCount()+(pet.isEgg()?0:1); }
static void sheet(uint8_t slot){ partyOpen=true; boxOpen=false; partyDetail=slot+1; render(); }
static void boxSheet(uint8_t slot){ partyOpen=true; boxOpen=true; boxDetail=slot+1; render(); }

int main(){
  setup(); for(int i=0;i<3;i++) render();
  pet.dbgHatchAs(4,false); pet.ageMinutes=19*MINUTES_PER_LEVEL; pet.relearnFromLevel();
  while(pet.hasLearnOffer()) pet.declineLearn();
  snprintf(pet.nick,sizeof(pet.nick),"EMBER"); pet.bond=50; pet.careMistakes=2;
  pet.fullness=31; pet.joy=42; pet.energy=53; pet.hygiene=64;
  for(int i=0;i<PARTY_SLOTS;i++) party.releaseAt(i);
  for(int i=0;i<BOX_SLOTS;i++) party.box[i]=PartyMon(); party.boxSave();
  party.replaceAt(0,mon(16,12,"BIRDY"));
  int n0=total();
  uint8_t charMoves[MOVE_SLOTS]; memcpy(charMoves,pet.moves,sizeof(charMoves));

  sheet(0);
  ck(sheetRaises(false)&&pet.canSwap(),"a hatched pet turns BRING BACK into RAISE");
  onTap(RAISE);
  ck(!partyOpen,"RAISE swaps and goes back to the main screen");
  ck(pet.speciesId==16&&pet.level()==12&&!strcmp(pet.nick,"BIRDY"),"BIRDY is the one you raise now, at its level");
  ck(pet.ivAtk==11&&pet.trSpe==7&&pet.moves[0]==33&&pet.medals==3,"with its IVs, training, moves and medals");
  ck(!pet.frozen,"and it grows");
  ck(party.slots[0].dex==4&&party.slots[0].level==20&&!strcmp(party.slots[0].nick,"EMBER"),"EMBER took its slot at Lv.20");
  ck(!memcmp(party.slots[0].moves,charMoves,sizeof(charMoves)),"with its moves");
  ck(pet.fullness==31&&pet.joy==42&&pet.energy==53&&pet.hygiene==64&&pet.careMistakes==2,"your care stays with you: bars and slip-ups");
  ck(pet.bond==0,"bond belongs to the creature, and starts fresh");
  ck(total()==n0,"nobody gained or lost");
  { uint32_t a=pet.ageMinutes; pet.dbgTick(); ck(pet.ageMinutes==a+1,"(it aged a minute)"); }
  { Party p; p.begin(); Pet q; q.begin(); ck(p.slots[0].dex==4&&q.speciesId==16&&q.level()==12,"saved, both sides"); }

  sheet(0); onTap(RAISE);
  ck(pet.speciesId==4&&pet.level()==20&&party.slots[0].dex==16&&party.slots[0].level==12,"and swapped back");

  // ---- the box
  for(int i=1;i<PARTY_SLOTS;i++) party.replaceAt(i,mon(10+i,5,""));
  party.box[3]=mon(25,30,"VOLT"); party.boxSave();
  ck(party.firstFree()<0&&sheetRaises(true),"with the party full, the box sheet offers RAISE");
  boxSheet(3); onTap(RAISE);
  ck(pet.speciesId==25&&pet.level()==30&&party.box[3].dex==4&&party.box[3].level==20,"straight from the box, and yours goes in its place");
  party.releaseAt(5);
  ck(!sheetRaises(true),"with room in the party it is TO PARTY again");
  boxSheet(3); onTap(RAISE);
  ck(party.slots[5].dex==4&&party.box[3].empty()&&pet.speciesId==25,"(which moves it to the party)");

  // ---- not when it would be a way out
  { int16_t was=pet.speciesId; pet.dbgRunawayReady(); 
    ck(!pet.canSwap(),"not on the brink of running away"); sheet(0); onTap(RAISE);
    ck(pet.speciesId==was&&party.slots[0].dex==16,"the tap does nothing"); render();
    pet.fullness=pet.joy=pet.energy=pet.hygiene=80; pet.dbgTick(); }
  { uint8_t c=pet.ceremony; pet.ceremony=CER_FAREWELL; ck(!pet.canSwap(),"not during a farewell"); pet.ceremony=c; }

  // ---- a BRING BACK companion stops being one when it is swapped
  { PartyMon c=party.slots[1]; pet.reviveFrom(c); party.releaseAt(1);
    ck(pet.frozen,"(a companion, brought back the old way)");
    sheet(0); onTap(RAISE);
    ck(!pet.frozen&&pet.speciesId==16&&party.slots[0].dex==c.dex,"swapping it out banks it, and the new one grows"); }

  // ---- every language, both sheets
  for(int l=0;l<LANG_COUNT;l++){ gLang=(Lang)l;
    if(strlen(T(S_SWAP))*12>180-12){ printf("FAIL  RAISE too wide in %d\n",l); bad++; }
    if((strlen(T(S_SWAP_CARE)))*6>340){ printf("FAIL  reason too wide in %d\n",l); bad++; }
    sheet(0); boxSheet(0); partyOpen=boxOpen=false; partyDetail=boxDetail=0; }
  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
