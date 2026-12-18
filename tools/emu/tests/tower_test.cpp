// Who the Battle Tower sends out. The run itself is fought in towerui_test.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "dex.h"
#include "trainers.h"
#include "tower.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed=77; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false; bool wasPressed=false;
uint32_t millis(){return 0;} void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void sfxPlay(uint8_t){}
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}

int main(){
  int pool=0, legendIn=0, midIn=0;
  for(int d=1;d<=DEX_COUNT;d++){ if(!towerEligible(d)) continue; pool++;
    if(DEX_TBL[d].rarity==R_LEGENDARIO) legendIn++; if(DEX_TBL[d].evolvesTo) midIn++; }
  printf("      %d species can appear\n",pool);
  ck(pool>150,"there is a real pool to draw from");
  ck(!legendIn&&!midIn,"only fully evolved, never legendary");
  ck(!towerEligible(201)&&!towerEligible(370),"weak final forms stay out (Unown, Luvdisc)");
  ck(towerEligible(6)&&towerEligible(448),"strong ones are in (Charizard, Lucario)");

  ck(!towerIsBoss(1)&&!towerIsBoss(6)&&towerIsBoss(7)&&!towerIsBoss(8)&&towerIsBoss(14),"every 7th battle is a boss");
  ck(towerIv(1)==EASY_IV&&towerIv(2)>towerIv(1)&&towerIv(16)==HARD_IV&&towerIv(40)==HARD_IV&&towerIv(7)==HARD_IV,
     "opponents' IVs climb from easy to perfect");

  gRegionArt = 0x7F;
  int dup=0, wrong=0, notHard=0, hardEarly=0;
  for(int i=0;i<3000;i++){ uint16_t b=1+i%30; TowerFoe f; towerFoe(b,f);
    if(f.n!=TOWER_TEAM||f.level!=TOWER_LEVEL) wrong++;
    for(int a=0;a<f.n;a++) for(int c=a+1;c<f.n;c++) dup+=f.dex[a]==f.dex[c];
    if(!f.boss) for(int a=0;a<f.n;a++) wrong+=!towerEligible(f.dex[a]);
    if(b>TOWER_SET&&!f.hardAi) notHard++; if(b<TOWER_SET&&f.hardAi) hardEarly++; }
  ck(!wrong,"three eligible creatures at Lv.50, every time");
  ck(!dup,"never the same species twice in one team");
  ck(!notHard&&!hardEarly,"they play like hard-mode leaders from battle 8, not before");

  { TowerFoe f; towerFoe(7,f); bool champ=false;
    for(int r=0;r<GYM_REGIONS;r++){ const Trainer&c=TRAINER_SETS[r].list[TRAINER_COUNT-1];
      if(!strcmp(c.name,f.name)) champ = f.dex[0]==c.team[c.count-3].dex && f.dex[2]==c.team[c.count-1].dex; }
    ck(f.boss&&champ&&f.iv==HARD_IV&&f.hardAi,"the boss is a Champion with their last three"); }

  gRegionArt = 1;                                  // only Kanto on the card
  int outside=0, bossOut=0;
  for(int i=0;i<500;i++){ TowerFoe f; towerFoe(1+i%14,f);
    for(int a=0;a<f.n;a++){ bool k=f.dex[a]<=151; if(f.boss) bossOut+=!k; else outside+=!k; } }
  ck(!outside,"with one region's sprites, everyone comes from that region");
  ck(!bossOut,"and so do the bosses");
  gRegionArt = 0;                                  // no card at all
  { TowerFoe f; towerFoe(3,f); ck(f.n==TOWER_TEAM,"with no sprites it still finds opponents"); }

  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
