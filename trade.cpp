#include "trade.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <stddef.h>
#include "dex.h"
#include "link.h"
#include "pet.h"

#define TRADE_MAGIC 0x54524431u      // "TRD1"

// Creatures are compared and hashed as raw bytes, so padding -- which is never
// initialised -- would make two copies of one creature look different.
static_assert(sizeof(PartyMon) == 32, "PartyMon grew padding or fields: check tid() and place()");
static_assert(sizeof(TradePkt) == 76, "TradePkt must have no hidden padding");
static_assert(sizeof(TradePkt) <= LINK_MAX_PAYLOAD, "a trade packet must fit in one frame");

Trade trade;

static bool same(const PartyMon &a, const PartyMon &b) {
  return memcmp(&a, &b, sizeof(PartyMon)) == 0;
}

static uint32_t rnd() {
  uint32_t v = ((uint32_t)random(0x10000) << 16) ^ (uint32_t)random(0x10000);
  return v ? v : 1;
}

static uint32_t mix(uint32_t h, const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  while (n--) { h ^= *b++; h *= 16777619u; }
  return h;
}

bool tradeSane(PartyMon &m) {
  if (m.dex < 1 || m.dex > DEX_COUNT) return false;
  if (m.level < 1) m.level = 1;
  if (m.level > MAX_LEVEL) m.level = MAX_LEVEL;
  uint8_t *iv[4] = { &m.ivAtk, &m.ivDef, &m.ivSpe, &m.ivHp };
  for (auto p : iv) if (*p > 31) *p = 31;
  // Training has a ceiling set by the IV, the same one a live pet obeys.
  uint8_t *tr[3] = { &m.trAtk, &m.trDef, &m.trSpe };
  for (int i = 0; i < 3; i++) {
    uint8_t cap = Pet::trMaxFor(*iv[i]);
    if (*tr[i] > cap) *tr[i] = cap;
  }
  m.shiny = m.shiny ? 1 : 0;
  for (int i = 0; i < MOVE_SLOTS; i++) m.moves[i] = linkSafeMove(m.moves[i]);
  // deterministic on purpose: both sides compare records byte for byte, so an
  // impossible slot becomes "never rolled" rather than a fresh random one
  if (m.abil > 2) m.abil = 0;
  m.spare = 0;
  // The name goes to the font and, one day, back over the wire: terminated,
  // printable, and nothing left behind the terminator.
  bool over = false;
  for (size_t i = 0; i < sizeof(m.nick); i++) {
    if (i == sizeof(m.nick) - 1 || !m.nick[i]) over = true;
    if (over) m.nick[i] = 0;
    else if (m.nick[i] < 32 || m.nick[i] > 126) m.nick[i] = '?';
  }
  return true;
}

// ---------- the trade id ----------
// Names one exact swap: these two devices, these two creatures, this round.
// Both sides work it out for themselves, so agreeing to an id IS agreeing to
// the pair -- swapping the offer at the last second changes it, and the other
// side's yes stops counting.
uint32_t Trade::tid() const {
  if (!known || !me.hasOffer || !them.hasOffer) return 0;
  const TradePkt &h = host ? me : them, &g = host ? them : me;
  uint32_t v = 2166136261u;
  v = mix(v, &h.dev, 4);   v = mix(v, &g.dev, 4);
  v = mix(v, &h.nonce, 4); v = mix(v, &g.nonce, 4);
  v = mix(v, &h.mon, sizeof(PartyMon));
  v = mix(v, &g.mon, sizeof(PartyMon));
  return v ? v : 1;
}

// A new nonce retires every id this side ever offered. That is what makes a NO
// final: the trade it refers to cannot be put together again.
void Trade::newRound() {
  me.nonce = rnd();
  me.accept = me.prep = 0;
  me.hasOffer = 0;
  memset(&me.mon, 0, sizeof(me.mon));
  where = 0xFF;
  dirty = true;
}

bool Trade::saveJournal(const TradeJournal &next) {
  if (!io.save(io.ctx, next)) return false;
  j = next;
  return true;
}

static void remember(TradeJournal &j, uint32_t id) {
  for (int i = TRADE_RECENT - 1; i > 0; i--) j.recent[i] = j.recent[i - 1];
  j.recent[0] = id;
}

// ---------- the swap itself ----------
// Runs from a COMMITTED journal and may run twice: the power can go after the
// slot is written and before the journal is cleared. So it looks before it acts.
bool Trade::place() {
  int at = -1;
  PartyMon *s = io.slot(io.ctx, j.where);
  if (s && (same(*s, j.mine) || same(*s, j.theirs))) at = j.where;
  // Not where we left it. A trade can be finished days later, and by then the
  // creature may have been moved between the party and the box...
  for (int i = 0; at < 0 && i < TRADE_SLOTS; i++)
    if (same(*io.slot(io.ctx, (uint8_t)i), j.mine)) at = i;
  // ...or be gone altogether. The other half of the trade has happened, so what
  // they sent still has to land somewhere.
  for (int i = 0; at < 0 && i < TRADE_SLOTS; i++)
    if (io.slot(io.ctx, (uint8_t)i)->empty()) at = i;
  if (at < 0) return false;                 // full; the journal keeps it safe
  *io.slot(io.ctx, (uint8_t)at) = j.theirs;
  return io.saveSlot(io.ctx, (uint8_t)at);
}

// Finishes a COMMITTED journal.
bool Trade::commit() {
  if (!place()) { event = TE_NO_ROOM; return false; }
  got = j.theirs;
  event = TE_DONE;
  TradeJournal n = j;
  n.state = TJ_IDLE;
  // If this one write fails the next boot repeats place(), which finds
  // `theirs` already in the slot and changes nothing.
  if (!io.save(io.ctx, n)) return true;
  j = n;
  return true;
}

bool Trade::load(const TradeIo &store) {
  io = store;
  if (!io.load(io.ctx, j) || j.magic != TRADE_MAGIC || j.state > TJ_COMMITTED) {
    memset((void *)&j, 0, sizeof(j));
    j.magic = TRADE_MAGIC;
  }
  j.peer[TRADE_NAME_LEN - 1] = 0;
  linked = known = false;
  awaitAck = 0;
  event = TE_NONE;
  if (j.state != TJ_COMMITTED) return false;
  commit();
  bool ok = event == TE_DONE;
  event = TE_NONE;
  return ok;
}

// ---------- a session ----------
void Trade::begin(bool isHost) {
  // Identity is made on first use rather than at boot, so a player who never
  // trades never writes it. Without one on flash a question could not be
  // answered later, so it is written before anything else happens.
  if (!j.dev) { TradeJournal n = j; n.dev = rnd(); saveJournal(n); }
  host = isHost;
  memset((void *)&me, 0, sizeof(me));
  memset((void *)&them, 0, sizeof(them));
  known = false;
  awaitAck = 0;
  event = TE_NONE;
  me.sess = rnd();
  me.dev = j.dev;
  newRound();
  if (j.state == TJ_COMMITTED) commit();    // there may be room by now
  linked = true;
  step();
}

// However the link ended. A host that had not committed simply has not: dropping
// `prep` is the decision, and any later question about it is answered NO. A
// guest that had prepared keeps its question.
void Trade::end() {
  linked = known = false;
  awaitAck = 0;
  me.prep = me.accept = 0;
}

void Trade::keepMine() {
  if (j.state != TJ_PREPARED) return;
  TradeJournal n = j;
  n.state = TJ_IDLE;
  if (saveJournal(n)) { newRound(); step(); }
}

bool Trade::offer(uint8_t slot) {
  if (busy() || slot >= TRADE_SLOTS) return false;
  PartyMon *s = io.slot(io.ctx, slot);
  if (!s || s->empty()) return false;
  where = slot;
  me.mon = *s;
  me.hasOffer = 1;
  me.accept = 0;
  dirty = true;
  return true;
}

void Trade::withdraw() {
  if (busy()) return;
  newRound();
}

bool Trade::accept() {
  if (busy() || !linked || !tid()) return false;
  me.accept = tid();
  dirty = true;
  step();
  return true;
}

void Trade::unaccept() {
  if (busy()) return;
  me.accept = 0;
  dirty = true;
}

// Answers the peer's question, if it has one for us. Deliberately independent of
// whatever else is going on, so an old trade settles the moment the two devices
// meet again.
void Trade::answer() {
  uint32_t id = (them.ask && them.askDev == me.dev) ? them.ask : 0;
  uint8_t ok = 0;
  if (id) {
    for (int i = 0; i < TRADE_RECENT; i++) if (j.recent[i] == id) ok = 1;
    if (!ok && id == me.prep) return;       // being decided right now, in step()
    if (!ok) ok = 2;
  }
  if (me.ans != id || me.ansOk != ok) { me.ans = id; me.ansOk = ok; dirty = true; }
}

void Trade::step() {
  if (!linked) return;
  if (me.last != j.recent[0]) { me.last = j.recent[0]; dirty = true; }

  if (known) {
    // --- an unanswered question comes before everything else
    if (j.state == TJ_PREPARED) {
      if (them.dev == j.hostDev && them.ans == j.tid && them.ansOk) {
        TradeJournal n = j;
        if (them.ansOk == 1) {
          n.state = TJ_COMMITTED;
          remember(n, j.tid);
          if (saveJournal(n)) { commit(); newRound(); }   // else: ask again
        } else {
          n.state = TJ_IDLE;
          if (saveJournal(n)) { event = TE_CANCELLED; newRound(); }
        }
      }
    } else if (j.state == TJ_IDLE) {
      // The creature on the table has to still be ours to give: a farewell can
      // finish behind this screen and take its slot.
      if (me.hasOffer && !same(*io.slot(io.ctx, where), me.mon)) newRound();
      uint32_t id = tid();
      if (me.accept && me.accept != id) { me.accept = 0; dirty = true; }

      if (!host) {
        if (id && me.accept == id && them.prep == id) {
          TradeJournal n = j;
          n.state = TJ_PREPARED;
          n.tid = id;
          n.hostDev = them.dev;
          n.where = where;
          n.mine = me.mon;
          n.theirs = them.mon;
          if (!tradeSane(n.theirs) || !saveJournal(n)) {
            io.save(io.ctx, j);             // flash is refusing: back out of it
            me.accept = 0;
            event = TE_CANCELLED;
            dirty = true;
          }
        }
      } else if (me.prep) {
        // `id` has to agree as well: a guest that rebooted mid-question still
        // asks it, but no longer has the offer on the table to commit to.
        if (id == me.prep && them.ask == me.prep && them.askDev == me.dev) {
          // They wrote it down. From here the trade happens if, and only if,
          // this one write lands.
          TradeJournal n = j;
          n.state = TJ_COMMITTED;
          n.tid = me.prep;
          n.hostDev = me.dev;
          n.where = where;
          n.mine = me.mon;
          n.theirs = them.mon;
          remember(n, n.tid);
          if (tradeSane(n.theirs) && saveJournal(n)) {
            awaitAck = n.tid;
            commit();
          } else {
            io.save(io.ctx, j);             // undo a write that half happened
            event = TE_CANCELLED;
          }
          newRound();
        } else if (id != me.prep || them.accept != me.prep) {
          newRound();                       // they changed their mind in time
          event = TE_CANCELLED;
        }
      } else if (id && me.accept == id && them.accept == id && !them.ask && !awaitAck) {
        me.prep = id;
        dirty = true;
      }
    }
    if (awaitAck && them.last == awaitAck) awaitAck = 0;
    answer();
  }
  uint32_t q = j.state == TJ_PREPARED ? j.tid : 0;
  uint32_t qd = q ? j.hostDev : 0;
  if (me.ask != q || me.askDev != qd) { me.ask = q; me.askDev = qd; dirty = true; }
  if (me.last != j.recent[0]) { me.last = j.recent[0]; dirty = true; }
}

void Trade::onPacket(const uint8_t *b, uint8_t n, const char *peerName) {
  if (!linked || n != sizeof(TradePkt)) return;
  TradePkt p;
  memcpy((void *)&p, b, sizeof(p));
  if (known && p.sess == them.sess && p.seq <= them.seq) return;   // old news
  // Judged on a copy: `mon` itself stays exactly as sent, because the trade id
  // is worked out from its bytes on both sides.
  PartyMon t = p.mon;
  if (!p.dev || (p.hasOffer && !tradeSane(t))) return;
  them = p;
  known = true;
  // Only while nothing is hanging: an unanswered question is about the person
  // it was started with, whoever happens to be here now.
  if (j.state == TJ_IDLE && peerName) {
    memset(j.peer, 0, sizeof(j.peer));
    snprintf(j.peer, sizeof(j.peer), "%s", peerName);
  }
  step();
}

bool Trade::wantsSend(uint32_t now) {
  if (!linked) return false;
  step();
  if (!dirty && now - sentAt < TRADE_SEND_MS + me.sess % 100) return false;
  dirty = false;
  sentAt = now;
  me.seq++;
  return true;
}

// ---------- the real storage ----------
static PartyMon *flashSlot(void *, uint8_t w) {
  if (w >= TRADE_SLOTS) return nullptr;
  return w < PARTY_SLOTS ? &party.slots[w] : &party.box[w - PARTY_SLOTS];
}

// Reads back what it wrote. A full or failing NVS otherwise looks exactly like
// success, and this is the one place that difference costs a creature.
static bool onFlash(const char *key, const void *want, size_t n) {
  Preferences p;
  if (!p.begin("tamapoke", true)) return false;
  uint8_t *tmp = (uint8_t *)malloc(n);
  bool ok = tmp && p.getBytesLength(key) == n && p.getBytes(key, tmp, n) == n &&
            memcmp(tmp, want, n) == 0;
  free(tmp);
  p.end();
  return ok;
}

static bool flashSaveSlot(void *, uint8_t w) {
  if (w < PARTY_SLOTS) {
    party.save();
    return onFlash("party", party.slots, sizeof(party.slots));
  }
  party.boxSave();
  return onFlash("box", party.box, sizeof(party.box));
}

// The journal from before v3.19, when PartyMon was 30 bytes: the same fields in
// the same order, just two shorter records. Dropping it instead would throw away
// a trade that a power cut interrupted half-way, so it is converted.
static const size_t PARTYMON_V1 = 30;
static const size_t JOURNAL_V1 =
    (offsetof(TradeJournal, mine) + 2 * PARTYMON_V1 + TRADE_NAME_LEN + 3) & ~(size_t)3;
static_assert(JOURNAL_V1 != sizeof(TradeJournal), "old and new journals must be told apart by size");

static bool flashLoad(void *, TradeJournal &j) {
  Preferences p;
  if (!p.begin("tamapoke", true)) return false;
  size_t n = p.getBytesLength("trade");
  bool ok = false;
  if (n == sizeof(j)) {
    ok = p.getBytes("trade", (void *)&j, sizeof(j)) == sizeof(j);
  } else if (n == JOURNAL_V1) {
    uint8_t old[JOURNAL_V1];
    if (p.getBytes("trade", old, n) == n) {
      memset((void *)&j, 0, sizeof(j));
      j.mine = PartyMon();
      j.theirs = PartyMon();
      size_t m = offsetof(TradeJournal, mine);
      memcpy((void *)&j, old, m);
      memcpy((void *)&j.mine, old + m, PARTYMON_V1);
      memcpy((void *)&j.theirs, old + m + PARTYMON_V1, PARTYMON_V1);
      memcpy(j.peer, old + m + 2 * PARTYMON_V1, TRADE_NAME_LEN);
      ok = true;
    }
  }
  p.end();
  return ok;
}

static bool flashSave(void *, const TradeJournal &j) {
  Preferences p;
  if (!p.begin("tamapoke", false)) return false;
  p.putBytes("trade", (const void *)&j, sizeof(j));
  p.end();
  return onFlash("trade", &j, sizeof(j));
}

const TradeIo tradeFlash = { flashSlot, flashSaveSlot, flashLoad, flashSave, nullptr };
