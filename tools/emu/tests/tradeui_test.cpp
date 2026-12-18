// A whole trade through the real screens: taps in, creatures out. trade_test
// owns the protocol; this is the half that lives in TamaPoke.ino -- that the
// buttons do what they say, that nothing lets you walk out halfway, and that
// what arrives is in the party, in the Pokedex and on flash.
//
// The other device is a second Link and Trade with storage of its own.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "link.h"
#include "trade.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <thread>
uint32_t g_seed=5; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false;
void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void setup(); void render(); void onTap(int16_t,int16_t); void onSwipe(int); void onSwipeV(int);
void tradeTick(uint32_t); uint8_t uiCurrentScreen(); void lanLeave();
extern const char *const SCREEN_NAME[];
extern Pet pet; extern Link lan;
extern bool lanOpen, tradeOpen, tradePick, tradeGot, galleryOpen, partyOpen, gymOpen;
extern uint8_t tradePage; extern uint32_t tradeKeepUntil;
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}
static bool on(const char*n){ return !strcmp(SCREEN_NAME[uiCurrentScreen()],n); }

// ---- the other device
static Link pl; static Trade pt; static PartyMon ps[TRADE_SLOTS]; static TradeJournal pj; static bool pjHas=false;
static bool mute=false;                              // they have gone quiet
static PartyMon *sSlot(void*,uint8_t w){return &ps[w];}
static bool sSave(void*,uint8_t){return true;}
static bool sLoad(void*,TradeJournal&j){ if(pjHas) j=pj; return pjHas; }
static bool sJ(void*,const TradeJournal&j){ pj=j; pjHas=true; return true; }
static void toPeer(void*,const uint8_t*b,uint8_t n){ uint8_t t[256]; memcpy(t,b,n); if(!mute) pl.onPacket(t,n); }
static void toMe(void*,const uint8_t*b,uint8_t n){ uint8_t t[256]; memcpy(t,b,n); if(!mute) lan.onPacket(t,n); }
static void pTrade(void*,const uint8_t*b,uint8_t n){ pt.onPacket(b,n,pl.peerName); }
// One clock for everything, the emulator's own, run fast.
static uint32_t NOW;
static void run(uint32_t ms){ uint32_t t0=millis(); while((NOW=millis())-t0<ms){ std::this_thread::sleep_for(std::chrono::microseconds(500));
  if(lan.live()) lan.tick(NOW);
  tradeTick(NOW); pl.tick(NOW);
  if(pl.state==LINK_READY&&!pt.linked) pt.begin(pl.isHost);
  if(pl.state!=LINK_READY&&pt.linked) pt.end();
  if(pt.wantsSend(NOW)) pl.sendTrade(&pt.me,sizeof(TradePkt)); } }
// The sketch has no radio here, so pairing is restarted by hand where the radio
// would have come up.
static void pairUp(uint16_t mine,uint16_t theirs){
  pl.beginTrade("MISTY"); pl.id=theirs; pl.send=toMe; pl.onTrade=pTrade; pt.end();
  lan.beginTrade(pet.trainerName); lan.id=mine; lan.send=toPeer; trade.end();
  pl.start(); lan.start(); run(1000); }
static PartyMon mon(int16_t d,const char*n){ PartyMon m; m.dex=d; m.level=40; m.ivAtk=m.ivDef=m.ivSpe=m.ivHp=20; m.moves[0]=1;
  snprintf(m.nick,sizeof(m.nick),"%s",n); return m; }

#define CARD0 150,160
#define GO 233,310
#define BACKBTN 233,395
#define HANG0 233,215
#define HANG1 233,280

int main(){
  emuSetTimeScale(20);
  setup(); for(int i=0;i<4;i++) render();
  if(pet.awaitingStarter()) pet.chooseStarter(4);
  if(pet.isEgg()) pet.dbgHatchAs(6,false);
  pet.renameTrainer("ASH");
  for(int i=0;i<PARTY_SLOTS;i++) party.releaseAt(i);
  party.replaceAt(0,mon(25,"SPARKY")); party.replaceAt(3,mon(9,""));
  for(int i=0;i<7;i++) party.box[i*2]=mon(10+i,"");
  party.boxSave();
  pt.load({sSlot,sSave,sLoad,sJ,nullptr});
  ps[0]=mon(448,"AURA"); ps[0].shiny=1; ps[1]=mon(131,"");

  // ---- in
  lanOpen=true; lan.state=LINK_OFF;
  onTap(233,288);
  ck(on("trade"),"the third button opens trading");
  render();
  ck(lan.state==LINK_REFUSED,"and with no radio it says so instead of hanging");
  pairUp(0x2222,0x1111);
  ck(lan.state==LINK_READY&&trade.linked&&trade.known,"two devices find each other");
  render();

  // ---- choosing
  onTap(GO); ck(!trade.accepted(),"there is no TRADE button until both have offered");
  onTap(CARD0); ck(tradePick,"tapping your side opens the picker"); render();
  onSwipe(-1); ck(tradePick&&tradePage==1,"a swipe pages it"); render();
  onSwipe(1); ck(tradePage==0&&tradePick,"both ways");
  onSwipeV(1); ck(!tradePick&&tradeOpen,"vertical closes the picker, not the trade");
  onTap(CARD0); onTap(150,120);
  ck(trade.me.hasOffer&&trade.me.mon.dex==25&&!tradePick,"a tap puts a creature on the table");
  onTap(CARD0); onTap(310,120);
  ck(trade.me.mon.dex==9,"and another tap replaces it, skipping empty slots");
  onTap(CARD0); onSwipe(-1); onTap(150,120);
  ck(trade.me.mon.dex==14,"page two reaches into the box");
  onTap(CARD0); onTap(150,120);
  pt.offer(0); run(1000); render();
  ck(trade.theyOffer()&&trade.them.mon.dex==448,"their offer appears");
  onSwipe(1); onSwipe(-1);
  ck(on("trade")&&!partyOpen&&!gymOpen,"a sideways swipe on the table opens nothing behind it");

  // ---- agreeing
  onTap(GO); ck(trade.accepted(),"TRADE says yes"); render();
  onTap(GO); ck(!trade.accepted(),"and takes it back");
  onTap(GO); run(500); ck(party.slots[0].dex==25,"nothing moves on one yes");
  bool sh=pet.dexShinyReg[447>>3]&(1<<(447&7));
  pt.accept();
  // step it finely enough to catch the commit in progress
  bool held=false;
  for(int i=0;i<3000&&!tradeGot;i++){ run(1); if(trade.settling()){ onTap(BACKBTN); onSwipeV(1); held = held||tradeOpen; if(!tradeOpen){held=false;break;} } }
  ck(held,"you cannot walk out halfway through the swap");
  ck(tradeGot&&trade.got.dex==448,"the arrival gets a screen of its own"); render();
  run(1500);
  ck(party.slots[0].dex==448&&!strcmp(party.slots[0].nick,"AURA")&&party.slots[0].shiny,"it took the old one's slot, name and colour intact");
  ck(ps[0].dex==25&&!strcmp(ps[0].nick,"SPARKY"),"and the other device has ours");
  ck(pet.isRegistered(448),"it counts for the Pokedex");
  ck(!sh&&(pet.dexShinyReg[447>>3]&(1<<(447&7))),"shiny too");
  { Party p; p.begin(); ck(p.slots[0].dex==448,"and it is on flash"); }
  onTap(233,200); ck(!tradeGot&&tradeOpen&&!trade.me.hasOffer,"a tap goes back to an empty table");

  // ---- cut off at the worst moment, as the guest
  lanLeave(); pairUp(0x0001,0x1111);
  ck(!trade.host,"(this time they host)");
  onTap(CARD0); onTap(150,120); pt.offer(1); run(1000);
  pt.accept(); onTap(GO);
  for(int i=0;i<60&&!trade.pending();i++) run(10);
  mute=true; run(14000);
  ck(lan.state==LINK_LOST&&trade.pending(),"losing them mid-swap is remembered"); render();
  onTap(HANG1); ck(trade.pending()&&millis()<tradeKeepUntil,"giving up asks first"); render();
  onTap(233,130); ck(trade.pending()&&!tradeKeepUntil,"and a tap anywhere else forgets it");
  onTap(BACKBTN); ck(!tradeOpen,"you can leave and come back to it");
  lanOpen=true; lan.state=LINK_OFF; onTap(233,288);
  ck(tradeOpen&&lan.state==LINK_OFF&&trade.pending(),"coming back shows the question before searching"); render();
  mute=false; pairUp(0x0001,0x1111); run(2000);
  ck(!trade.pending()&&!trade.busy(),"meeting again settles it");
  { int m448=0,m131=0; for(int i=0;i<TRADE_SLOTS;i++){ int a=tradeFlash.slot(nullptr,i)->dex; m448+=(a==448)+(ps[i].dex==448); m131+=(a==131)+(ps[i].dex==131); }
    ck(m448==1&&m131==1,"with one of each in the world"); }
  if(tradeGot) onTap(233,200);

  // ---- giving up for good
  { TradeJournal j=trade.j; j.state=TJ_PREPARED; j.mine=party.slots[3]; j.theirs=mon(1,""); trade.j=j;
    lan.state=LINK_LOST; trade.end();
    onTap(HANG1); onTap(HANG1);
    ck(!trade.pending()&&party.slots[3].dex==9,"two taps give up and keep yours"); }

  // ---- every language, every state: no crash, and nothing wider than the panel
  for(int l=0;l<LANG_COUNT;l++){ gLang=(Lang)l;
    const StrId big[]={S_TRADE_SAVING,S_TRADE_DONE,S_TRADE_OPEN,S_TRADE_BOTH,S_TRADE_YES,S_TRADE_WAIT,S_TRADE_KEEPW,S_TRADE_MODE,S_TRADE_FULL,S_TRADE_NONE};
    for(StrId s:big) if((strlen(T(s))+11)*6>380){ printf("FAIL  too wide in language %d: %s\n",l,T(s)); bad++; }
    const StrId btn[]={S_TRADE,S_TRADE_UNDO,S_TRADE_FINISH,S_TRADE_KEEP,S_TRADE_KEEPQ,S_LAN_REMATCH};
    for(StrId s:btn) if(strlen(T(s))*12>214){ printf("FAIL  button too wide in language %d: %s\n",l,T(s)); bad++; }
    if(strlen(T(S_TRADE_PICK))*6>156){ printf("FAIL  card hint too wide in %d\n",l); bad++; }
    render(); }
  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
