// Trading, over a radio that loses frames, between two boards that can lose
// power between any two flash writes.
//
// The assertion that matters is the same everywhere: count the creatures. Two
// go in and two come out, one on each side, whatever happened in between. The
// power-cut sweep below pulls the plug at EVERY write on EITHER board, reboots,
// lets the two meet again, and counts.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "link.h"
#include "trade.h"
#include <cstdio>
#include <cstring>
uint32_t g_seed=41; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false; bool wasPressed=false;
uint32_t millis(){return 0;} void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void sfxPlay(uint8_t){}
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}

struct PowerCut {};

// One board: RAM that a reboot loses, flash that it does not.
struct Board {
  PartyMon ram[TRADE_SLOTS], flash[TRADE_SLOTS];
  TradeJournal fj; bool hasJ=false;
  int writes=0, cutAt=-1; bool cutAfter=false; bool refuse=false;
  bool on=true;
  Link link; Trade tr;
  Board *peer=nullptr;
  uint16_t id; const char *name;
};
static Board A, B;

// Before the write lands, or after it has but before anyone hears about it.
static bool writing(Board &b) {
  int n = b.writes++;
  if (n == b.cutAt && !b.cutAfter) throw PowerCut();
  return !b.refuse;
}
static void wrote(Board &b) { if (b.writes-1 == b.cutAt && b.cutAfter) throw PowerCut(); }
static PartyMon *ioSlot(void *c, uint8_t w){ return w<TRADE_SLOTS ? &((Board*)c)->ram[w] : nullptr; }
static bool ioSaveSlot(void *c, uint8_t){ Board &b=*(Board*)c; if(!writing(b))return false;
  memcpy((void*)b.flash,(void*)b.ram,sizeof(b.ram)); wrote(b); return true; }
static bool ioLoad(void *c, TradeJournal &j){ Board &b=*(Board*)c; if(b.hasJ) j=b.fj; return b.hasJ; }
static bool ioSave(void *c, const TradeJournal &j){ Board &b=*(Board*)c; if(!writing(b))return false;
  b.fj=j; b.hasJ=true; wrote(b); return true; }

static int lossPct=0; static bool cable=true;
static uint32_t lr=12345;
static int dice(){ lr=lr*1103515245u+12345u; return (lr>>16)%100; }
static void tx(void *c, const uint8_t *p, uint8_t n){
  Board &me=*(Board*)c, &to=*me.peer;
  if(!cable || !to.on || dice()<lossPct) return;
  uint8_t t[256]; memcpy(t,p,n);
  int copies = (lossPct && dice()<15) ? 2 : 1;       // a bad radio repeats, too
  // A cut in the receiver must not unwind through the sender.
  while(copies--) try { to.link.onPacket(t,n); } catch(PowerCut&) { to.on=false; return; }
}
static void onTrade(void *c, const uint8_t *b, uint8_t n){ Board &x=*(Board*)c; x.tr.onPacket(b,n,x.link.peerName); }

static void boot(Board &b){
  memcpy((void*)b.ram,(void*)b.flash,sizeof(b.ram));
  b.tr=Trade(); b.link=Link(); b.on=true; b.cutAt=-1;
  TradeIo io={ioSlot,ioSaveSlot,ioLoad,ioSave,&b};
  b.tr.load(io);
}
static void open(Board &b){
  b.link.beginTrade(b.name); b.link.id=b.id; b.link.send=tx; b.link.ctx=&b; b.link.onTrade=onTrade;
  b.link.start();
}
// what the sketch does once a frame
static uint32_t T=0;
static void frame(Board &b){
  if(!b.on) return;
  try {
    b.link.tick(T);
    if(b.link.state==LINK_READY && !b.tr.linked) b.tr.begin(b.link.isHost);
    if(b.link.state!=LINK_READY && b.tr.linked) b.tr.end();
    if(b.tr.wantsSend(T)) b.link.sendTrade(&b.tr.me,sizeof(TradePkt));
  } catch(PowerCut&) { b.on=false; }
}
static void run(uint32_t ms){ for(uint32_t t=0;t<ms;t+=50){ T+=50; frame(A); frame(B); } }

static PartyMon mon(int16_t dex,const char*nick){ PartyMon m; m.dex=dex; m.level=50;
  m.ivAtk=m.ivDef=m.ivSpe=m.ivHp=25; m.moves[0]=1; snprintf(m.nick,sizeof(m.nick),"%s",nick); return m; }

static void fresh(){
  lossPct=0; cable=true;
  for(Board*b:{&A,&B}){ for(auto&s:b->ram)s=PartyMon(); for(auto&s:b->flash)s=PartyMon();
    b->hasJ=false; b->writes=0; b->cutAt=-1; b->cutAfter=false; b->refuse=false; }
  A.peer=&B; B.peer=&A; A.name="ASH"; B.name="MISTY"; A.id=0x2222; B.id=0x1111;   // A hosts
  A.flash[0]=mon(25,"SPARKY"); A.flash[1]=mon(6,"BLAZE");
  B.flash[3]=mon(121,"STAR");  B.flash[8]=mon(54,"PSY");      // 8 is in the box
  boot(A); boot(B);
}
static int count(Board&b,int dex){ int n=0; for(auto&s:b.flash) if(s.dex==dex)n++; return n; }
// Two go in, two come out, one each. 1 = swapped, 0 = not, -1 = WRONG.
static int outcome(int da,int db){
  int aa=count(A,da),ab=count(A,db),ba=count(B,da),bb=count(B,db);
  if(aa==1&&ab==0&&ba==0&&bb==1) return 0;
  if(aa==0&&ab==1&&ba==1&&bb==0) return 1;
  return -1;
}
static bool insist(uint8_t sa,uint8_t sb){          // two players who keep trying
  for(int i=0;i<400;i++){
    if(A.on&&A.tr.linked&&!A.tr.me.hasOffer) A.tr.offer(sa);
    if(B.on&&B.tr.linked&&!B.tr.me.hasOffer) B.tr.offer(sb);
    run(50);
    try { if(A.on&&A.tr.theyOffer()) A.tr.accept(); } catch(PowerCut&){A.on=false;}
    try { if(B.on&&B.tr.theyOffer()) B.tr.accept(); } catch(PowerCut&){B.on=false;}
    run(50);
    if(!A.on||!B.on) return false;
    if(A.tr.event==TE_DONE && B.tr.event==TE_DONE) { run(2000); return true; }
  }
  return false;
}

int main(){
  // ---- the plain case
  fresh(); open(A); open(B); run(1000);
  ck(A.link.state==LINK_READY&&B.link.state==LINK_READY,"two devices pair without squads");
  ck(A.tr.host&&!B.tr.host,"and the ids settle who hosts");
  ck(!strcmp(A.link.peerName,"MISTY")&&!strcmp(B.link.peerName,"ASH"),"each knows the OTHER's name");
  ck(!A.tr.accept(),"nothing can be accepted before both have offered");
  A.tr.offer(0); B.tr.offer(8); run(1000);
  ck(A.tr.theyOffer()&&A.tr.them.mon.dex==54,"each sees what is on offer");
  ck(!A.tr.offer(5),"an empty slot cannot be offered");
  A.tr.accept(); run(3000);
  ck(outcome(25,54)==0,"one yes is not enough");
  B.tr.accept(); run(2000);
  ck(outcome(25,54)==1,"two are: the creatures change places");
  ck(A.flash[0].dex==54&&B.flash[8].dex==25,"each into the slot the other left");
  ck(!strcmp(B.flash[8].nick,"SPARKY")&&B.flash[8].level==50,"nickname and level intact");
  ck(A.tr.event==TE_DONE&&B.tr.event==TE_DONE&&A.tr.got.dex==54,"both are told");
  ck(!A.tr.settling()&&!B.tr.settling()&&!A.tr.busy(),"and nothing is left hanging");

  // ---- and back again, twice: the same pair must not be mistaken for a repeat
  A.tr.event=B.tr.event=TE_NONE;
  ck(insist(0,8)&&outcome(25,54)==0,"the same two can be traded back");
  A.tr.event=B.tr.event=TE_NONE;
  ck(insist(0,8)&&outcome(25,54)==1,"and over again in the same session");

  // ---- the switch at the last second
  fresh(); open(A); open(B); run(1000);
  A.tr.offer(0); B.tr.offer(3); run(1000);
  B.tr.accept(); run(500);
  ck(A.tr.theyAccepted(),"a yes is shown to the other side");
  A.tr.offer(1);                                     // not what B agreed to
  A.tr.accept(); run(3000);
  ck(!B.tr.accepted()&&count(A,6)==1&&count(B,121)==1,
     "changing the offer cancels the other player's yes");
  fresh(); open(A); open(B); run(1000);
  A.tr.offer(0); B.tr.offer(3); run(1000);
  B.tr.accept(); run(500); B.tr.unaccept(); run(500); A.tr.accept(); run(3000);
  ck(outcome(25,121)==0,"and a yes can be taken back");

  // ---- what arrives is not trusted
  { PartyMon m=mon(25,"X"); m.dex=9999; ck(!tradeSane(m),"an impossible species is refused");
    m=mon(25,"X"); m.level=60000; m.ivAtk=255; m.trAtk=255; m.moves[2]=255; memset(m.nick,0xFF,sizeof(m.nick));
    ck(tradeSane(m)&&m.level==MAX_LEVEL&&m.ivAtk==31&&m.trAtk<=100&&m.moves[2]==0&&m.nick[11]==0&&m.nick[0]=='?',
       "everything else is clamped to something real"); }

  // ---- one wants to fight
  fresh(); A.link.begin(true,"ASH"); A.link.id=A.id; A.link.send=tx; A.link.ctx=&A; A.link.start(); open(B);
  run(2000);
  ck(A.link.state==LINK_REFUSED&&B.link.state==LINK_REFUSED&&A.link.wrongMode&&B.link.wrongMode,
     "battle against trade is refused, and both are told why");

  // ---- a terrible radio
  { int done=0,wrong=0;
    for(int r=0;r<300;r++){ fresh(); lossPct=20+r%41; open(A); open(B); run(6000);
      if(insist(0,3)) done++; if(outcome(25,121)<0) wrong++; }
    printf("      %d of 300 finished at 20-60%% loss\n",done);
    ck(wrong==0,"no trade over a lossy radio loses or copies a creature");
    ck(done>=290,"and nearly all of them go through"); }

  // ---- THE PLUG. Every write, both boards, before it lands and after.
  { int cases=0,wrong=0,stuck=0,swapped=0,kept=0;
    for(int who=0;who<2;who++) for(int at=0;at<8;at++) for(int after=0;after<2;after++)
    for(int loss=0;loss<=40;loss+=20) for(int seed=0;seed<6;seed++){
      fresh(); lossPct=loss; lr=seed*7919+at*31+1;
      Board &v = who?B:A;
      open(A); open(B); v.cutAt=at; v.cutAfter=after;
      run(4000); insist(0,3);
      if(v.on) continue;                             // fewer writes than that
      cases++;
      run(15000);                                    // the other one gives up
      boot(v);
      boot(v.peer==&A?A:B);                          // and is switched off as well
      // Safe BEFORE they meet again: each still holds exactly one of the two...
      int here=count(A,25)+count(A,121), there=count(B,25)+count(B,121);
      if(here!=1||there!=1) { wrong++; printf("      board %d write %d after %d: %d/%d\n",who,at,after,here,there); }
      // ...and settled after.
      lossPct=0; open(A); open(B); run(5000);
      int o=outcome(25,121);
      if(o<0) { wrong++; printf("      unsettled: board %d write %d after %d\n",who,at,after); }
      if(A.tr.busy()||B.tr.busy()) stuck++;
      if(o==1) swapped++; if(o==0) kept++;
    }
    printf("      %d power cuts: %d ended swapped, %d ended as they began\n",cases,swapped,kept);
    ck(cases>100,"the plug was pulled at every write on both boards");
    ck(wrong==0,"no creature was ever lost or duplicated");
    ck(stuck==0,"and no trade was left unsettled once they met again");
    ck(swapped&&kept,"including cuts on both sides of the decision"); }

  // ---- a question left hanging, asked of the wrong person, then walked away from
  { fresh(); open(A); open(B); run(1000);
    A.tr.offer(0); B.tr.offer(3); run(1000);
    A.tr.accept(); B.tr.accept();
    for(int i=0;i<200&&!B.tr.pending();i++) run(50);
    cable=false; run(15000);                         // out of range at the worst moment
    ck(B.link.state==LINK_LOST&&B.tr.pending(),"a guest cut off mid-trade remembers it");
    ck(count(B,121)==1,"and still has its own creature");
    ck(!strcmp(B.tr.j.peer,"ASH"),"and who it was with");
    uint32_t dev=A.fj.dev; cable=true;
    boot(A); A.tr.j.dev=dev^0x5A5A5A5A; A.name="GARY"; open(A); open(B); run(5000);
    ck(B.tr.pending(),"somebody else cannot answer for them");
    ck(!B.tr.offer(8),"and nothing new can start meanwhile");
    ck(!B.tr.settling(),"but the screen does not hold you there");
    B.tr.keepMine(); run(500);
    ck(!B.tr.pending()&&B.tr.offer(8),"until you decide to keep yours and move on"); }

  // ---- the creature moved, or left, before the trade was finished
  for(int gone=0;gone<2;gone++){ fresh(); open(A); open(B); run(1000);
    A.tr.offer(0); B.tr.offer(3); run(1000);
    B.cutAt=B.writes+1; A.tr.accept(); B.tr.accept(); run(15000);   // B dies as it hears YES
    ck(!B.on&&count(A,121)==1,"(the host had committed)");
    boot(B); PartyMon m=B.ram[3]; B.ram[3]=PartyMon(); if(!gone) B.ram[12]=m;
    memcpy((void*)B.flash,(void*)B.ram,sizeof(B.ram));
    boot(A); open(A); open(B); run(5000);
    if(!gone) ck(outcome(25,121)==1&&B.flash[12].dex==25,"a creature moved to the box meanwhile is found there");
    else ck(count(B,25)==1,"and if it is gone, what was sent still arrives"); }

  // ---- the same two creatures, a third time, cut off before the host decided.
  // The very same swap DID happen two rounds ago. If its id came round again the
  // host would find it among its commits and answer yes to a trade it never made.
  { fresh(); open(A); open(B); run(1000);
    insist(0,3); A.tr.event=B.tr.event=TE_NONE; insist(0,3); A.tr.event=B.tr.event=TE_NONE;
    ck(outcome(25,121)==0,"(there and back again)");
    A.tr.offer(0); B.tr.offer(3); run(1000); A.tr.accept(); B.tr.accept();
    for(int i=0;i<200&&!B.tr.pending();i++){ T+=50; frame(A); if(B.tr.pending()) cable=false; frame(B); }
    ck(B.tr.pending()&&A.tr.j.state==TJ_IDLE,"(only the guest has written anything)");
    run(15000); cable=true; open(A); open(B); run(5000);
    ck(outcome(25,121)==0&&!B.tr.pending(),"an old yes is never the answer to a new question"); }

  // ---- packets that should change nothing
  { fresh(); open(A); open(B); run(1000);
    B.tr.offer(3); run(1000); TradePkt old=A.tr.them;
    B.tr.withdraw(); run(1000);
    A.tr.onPacket((uint8_t*)&old,sizeof(old),"MISTY");
    ck(!A.tr.theyOffer(),"a late copy of an old packet is ignored");
    TradePkt q=A.tr.them; q.seq+=100; q.ask=1234; q.askDev=A.tr.me.dev^1;
    A.tr.onPacket((uint8_t*)&q,sizeof(q),"MISTY");
    ck(A.tr.me.ans==0,"a question for another device gets no answer, not a no");
    q.seq++; q.askDev=A.tr.me.dev; A.tr.onPacket((uint8_t*)&q,sizeof(q),"MISTY");
    ck(A.tr.me.ans==1234&&A.tr.me.ansOk==2,"one for us, about a trade we never made, gets a no");
    A.tr.onPacket((uint8_t*)&q,sizeof(q)-1,"MISTY");
    A.tr.j.state=TJ_PREPARED; A.tr.j.tid=77; A.tr.j.hostDev=q.dev^1;
    q.seq++; q.ask=0; q.ans=77; q.ansOk=2; A.tr.onPacket((uint8_t*)&q,sizeof(q),"MISTY");
    ck(A.tr.pending(),"and an answer from the wrong device is not believed"); }

  // ---- flash that refuses to write
  for(int who=0;who<2;who++){ fresh(); open(A); open(B); run(1000);
    A.tr.offer(0); B.tr.offer(3); run(1000); (who?B:A).refuse=true;
    A.tr.accept(); B.tr.accept(); run(5000);
    ck(outcome(25,121)==0,who?"a guest whose flash fails cancels":"a host whose flash fails cancels"); }

  // ---- the real storage
  { nvs().clear(); party.begin(); party.replaceAt(2,mon(25,"REAL")); party.box[4]=mon(6,"BOXED"); party.boxSave();
    Trade t; t.load(tradeFlash); t.begin(true);
    ck(t.j.dev!=0,"a device gets an identity");
    uint32_t dev=t.j.dev; Trade u; u.load(tradeFlash);
    ck(u.j.dev==dev,"and keeps it over a reboot");
    ck(t.offer(2)&&t.me.mon.dex==25&&t.offer(PARTY_SLOTS+4)&&t.me.mon.dex==6,"slots run through the party into the box");
    TradeJournal j=t.j; j.state=TJ_COMMITTED; j.where=2; j.mine=party.slots[2]; j.theirs=mon(121,"CAME");
    tradeFlash.save(nullptr,j); Trade v; 
    ck(v.load(tradeFlash)&&v.got.dex==121,"a boot finishes a trade the power interrupted");
    Party p; p.begin();
    ck(p.slots[2].dex==121,"on flash, not just in memory");
    Trade w; ck(!w.load(tradeFlash),"exactly once"); }

  printf(bad?"FAILURES\n":"ALL OK\n"); return bad?1:0;
}
