// Who a wild visitor is, and how catching it goes.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "dex.h"
#include "moves.h"
#include "wild.h"
#include <cstdio>
uint32_t g_seed=123; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false; bool wasPressed=false;
uint32_t millis(){return 0;} void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void sfxPlay(uint8_t){}
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}

int main(){
  { bool ok=true; for(int i=0;i<2000;i++){ uint8_t a=wildLevel(1),b=wildLevel(50),c=wildLevel(100);
      ok&=a>=2&&a<=4&&b>=42&&b<=48&&c>=92&&c<=98; }
    ck(ok,"a visitor is a few levels below your pet, never under 2"); }

  ck(wildWeight(16,5,false)==WILD_W_COMMON,"a common one is common");
  ck(wildWeight(6,20,false)==0&&wildWeight(6,40,false)==WILD_W_EVOLVED,"Charizard only once past the level Charmeleon evolves at");
  ck(wildWeight(135,99,false)==0,"Eevee's other branches stay egg-only");
  ck(wildWeight(92,10,true)==WILD_NIGHT_MULT*wildWeight(92,10,false),"Gastly is likelier at night");
  ck(wildWeight(16,10,true)==wildWeight(16,10,false),"Pidgey is not");

  gRegionArt=0x7F;
  int legend=0, shiny=0, n=20000, ivBad=0, legPerfect=0, legN=0, evolved=0;
  for(int i=0;i<n;i++){ Wild w; wildRoll(60,false,w);
    if(DEX_TBL[w.dex].rarity==R_LEGENDARIO){ legend++; legN++;
      legPerfect+=(w.ivAtk==31)+(w.ivDef==31)+(w.ivSpe==31)+(w.ivHp==31)>=3; }
    if(DEX_TBL[w.dex].rarity==R_EVO) evolved++;
    shiny+=w.shiny;
    for(uint8_t v:{w.ivAtk,w.ivDef,w.ivSpe,w.ivHp}) ivBad+=v<8||v>31; }
  printf("      in %d visits at Lv.60: %d legendary, %d evolved, %d shiny\n",n,legend,evolved,shiny);
  ck(legend>n/400&&legend<n/40,"legendaries are about one in a hundred");
  ck(evolved>n/10,"higher levels bring evolved forms");
  ck(shiny>n/WILD_SHINY/2&&shiny<n*2/WILD_SHINY,"shinies are about one in 128");
  ck(!ivBad,"IVs roll 8 to 31");
  ck(legPerfect==legN,"legendaries have three perfect IVs");

  gRegionArt=1; int out=0;
  for(int i=0;i<3000;i++){ Wild w; wildRoll(40,true,w); out+=w.dex>151; }
  ck(!out,"only regions whose sprites are on the card");
  gRegionArt=0; { Wild w; ck(wildRoll(10,false,w)&&w.dex>0,"with no sprites, anything can still appear"); }

  uint16_t full=wildCatchChance(16,100,100,AIL_NONE), half=wildCatchChance(16,50,100,AIL_NONE), low=wildCatchChance(16,1,100,AIL_NONE);
  printf("      Pidgey: %u / %u / %u in 1000 at full, half and 1 HP\n",full,half,low);
  ck(full<half&&half<low,"lower HP makes it likelier");
  ck(full>200&&full<300,"a common one at full health: about 1 in 4");
  ck(wildCatchChance(16,1,100,AIL_SLEEP)==1000,"weak and asleep, a common one is certain");
  ck(wildCatchChance(16,50,100,AIL_PARA)>half&&wildCatchChance(16,50,100,AIL_SLEEP)>wildCatchChance(16,50,100,AIL_PARA),
     "status helps, sleep the most");
  uint16_t mew=wildCatchChance(150,100,100,AIL_NONE);
  ck(mew<30&&wildCatchChance(150,1,100,AIL_SLEEP)<130,"a legendary is hard even at its weakest");
  { int got=0,shakes[4]={0}; for(int i=0;i<20000;i++){ uint8_t s=wildThrow(300); shakes[s]++; got+=s==3; }
    ck(got>5400&&got<6600,"a 30% ball catches about 30% of the time");
    ck(shakes[0]&&shakes[1]&&shakes[2],"misses shake zero, one or two times");
    int always=0,never=0; for(int i=0;i<1000;i++){ always+=wildThrow(1000)==3; never+=wildThrow(0)==3; }
    ck(always==1000&&never==0,"certain is certain, impossible is impossible"); }

  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
