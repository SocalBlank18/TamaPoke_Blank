#pragma once
#include <stdint.h>
#include "party.h"

// Trading a banked creature with another device.
//
// Moving the bytes is the easy half. The hard half is that BOTH sides have to
// swap or NEITHER does, over a radio that drops frames, on boards that can lose
// power at any instant. The rule everything here bends to, in order:
//
//   1. A creature is never lost.
//   2. A creature is never duplicated, short of the player asking for it.
//
// It is a two-phase commit, and the HOST's flash decides:
//
//   both ACCEPT the same pair  ->  host says PREP
//   guest writes "prepared" to flash, then ASKS the host what happened
//   host writes "committed" to flash, swaps, and answers YES
//   guest swaps
//
// A guest that prepared and then heard nothing does not guess. The question is
// in its flash, so it can be asked again after a power cut, next week, as long
// as it is asked of the same host. The host remembers its last few commits and
// answers NO to anything it does not recognise -- which is safe only because a
// trade id can never come round again (see nonce).
//
// THERE IS ONE PACKET, and it is this side's whole state, sent on a timer. So a
// lost frame is a delay, a duplicate is harmless, and nothing is ever "missed".

#define TRADE_SLOTS (PARTY_SLOTS + BOX_SLOTS)   // 0..5 the party, then the box
#define TRADE_RECENT 8
#define TRADE_SEND_MS 350
#define TRADE_NAME_LEN 12

// On the wire, whole. Four-byte fields first so there is no hidden padding.
struct TradePkt {
  uint32_t sess;      // this visit to the screen; a new one restarts `seq`
  uint32_t seq;       // only ever climbs, so a late duplicate is dropped
  uint32_t dev;       // who I am, for good
  uint32_t nonce;     // fresh every round: makes every trade id unique
  uint32_t accept;    // the trade id I have agreed to, 0 = none
  uint32_t prep;      // host: both agreed, write it down and ask me
  uint32_t ask;       // guest: I wrote this one down -- did it happen?
  uint32_t askDev;    // ...and the host I am asking
  uint32_t ans;       // the id I am answering about
  uint32_t last;      // the last trade I completed: how the host knows you did
  uint8_t ansOk;      // 1 = it happened, 2 = it never will
  uint8_t hasOffer;
  PartyMon mon;
  uint8_t spare[2] = { 0, 0 };   // no hidden padding: the packet is hashed and compared
};

enum : uint8_t { TJ_IDLE = 0, TJ_PREPARED, TJ_COMMITTED };

// What flash remembers.
struct TradeJournal {
  uint32_t magic;
  uint32_t dev;
  uint32_t tid;
  uint32_t hostDev;
  uint32_t recent[TRADE_RECENT];   // newest first
  uint8_t state;
  uint8_t where;                   // the slot `mine` left from
  PartyMon mine, theirs;
  char peer[TRADE_NAME_LEN];
};

// Storage, behind pointers so a test can pull the plug between any two writes.
// Both savers report whether the data is really there.
struct TradeIo {
  PartyMon *(*slot)(void *ctx, uint8_t where);
  bool (*saveSlot)(void *ctx, uint8_t where);
  bool (*load)(void *ctx, TradeJournal &j);
  bool (*save)(void *ctx, const TradeJournal &j);
  void *ctx;
};
extern const TradeIo tradeFlash;   // the real one: `party` and NVS

enum TradeEvent : uint8_t { TE_NONE = 0, TE_DONE, TE_CANCELLED, TE_NO_ROOM };

struct Trade {
  TradeIo io = {};
  TradeJournal j = {};
  bool host = false;
  bool linked = false;          // begin() ran and the link is still up

  TradePkt me = {};             // what I send
  TradePkt them = {};           // the last thing they said
  bool known = false;           // ...if they have said anything
  uint8_t where = 0xFF;         // the slot I am offering
  uint32_t awaitAck = 0;        // host: committed, but they may not know yet
  TradeEvent event = TE_NONE;   // for the screen; it clears it
  PartyMon got;                 // what arrived, for the screen
  bool dirty = false;
  uint32_t sentAt = 0;

  // Boot: finish anything a power cut interrupted. Returns the species that
  // arrived if it completed a trade, else 0.
  bool load(const TradeIo &store);
  void begin(bool isHost);                  // the link is up
  void end();                               // the link is gone, however it went
  void onPacket(const uint8_t *b, uint8_t n, const char *peerName);
  bool wantsSend(uint32_t now);             // true when `me` should go out

  bool offer(uint8_t slot);
  void withdraw();
  bool accept();
  void unaccept();

  uint32_t tid() const;                     // 0 until both have offered
  bool theyOffer() const { return known && them.hasOffer; }
  bool accepted() const { return me.accept && me.accept == tid(); }
  bool theyAccepted() const { return known && them.accept && them.accept == tid(); }
  bool busy() const { return me.prep || awaitAck || j.state != TJ_IDLE; }
  bool pending() const { return j.state == TJ_PREPARED; }   // unanswered
  // Mid-commit with the one device that can settle it. Leaving now is safe but
  // leaves a question hanging, so the screen holds on for the moment it lasts.
  bool settling() const {
    return linked && (me.prep || awaitAck ||
                      (pending() && known && them.dev == j.hostDev));
  }
  void keepMine();                          // the peer is never coming back

private:
  void step();
  void newRound();
  bool commit();
  bool place();
  void answer();
  bool saveJournal(const TradeJournal &next);
};

extern Trade trade;

// Clamps everything that arrived to something safe to index a table with.
// False if it is not a creature at all.
bool tradeSane(PartyMon &m);
