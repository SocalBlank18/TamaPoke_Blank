#include "battle.h"
#include "dex.h"
#include "types.h"
#include <string.h>

// ---------- building a combatant ----------

static void fill(Combatant &c, int16_t dex, uint8_t lvl, uint16_t hp,
                 uint16_t a, uint16_t d, uint16_t sa, uint16_t sd, uint16_t sp) {
  c = Combatant();
  c.dex = dex;
  c.level = lvl;
  c.maxHp = hp ? hp : 1;
  c.hp = c.maxHp;
  c.base[SI_ATK] = a; c.base[SI_DEF] = d;
  c.base[SI_SPA] = sa; c.base[SI_SPD] = sd; c.base[SI_SPE] = sp;
}

void combatantFromPet(Combatant &c, const Pet &p) {
  fill(c, p.speciesId, p.level(), p.vitStat(), p.atkStat(), p.defStat(),
       p.spaStat(), p.spdStat(), p.speStat());
  for (int i = 0; i < MOVE_SLOTS; i++) c.moves[i] = p.moves[i];
  c.shiny = p.shiny;
  c.ability = p.ability();
  const char *nm = p.nick[0] ? p.nick : DEX_TBL[p.speciesId].name;
  snprintf(c.name, sizeof(c.name), "%s", nm);
}

void combatantFromParty(Combatant &c, const PartyMon &m) {
  fill(c, m.dex, (uint8_t)m.level, party.vitOf(m), party.atkOf(m), party.defOf(m),
       party.spaOf(m), party.spdOf(m), party.speOf(m));
  for (int i = 0; i < MOVE_SLOTS; i++) c.moves[i] = m.moves[i];
  c.shiny = m.shiny != 0;
  c.ability = party.abilityOf(m);
  const char *nm = m.nick[0] ? m.nick : DEX_TBL[m.dex].name;
  snprintf(c.name, sizeof(c.name), "%s", nm);
}

// ---------- stat stages ----------

// The series' own table, as a fraction so it stays integer: +1 is 3/2, -1 is
// 2/3, and so on out to +6 = 4x and -6 = 1/4.
uint16_t stagedStat(uint16_t base, int8_t stage) {
  if (stage > 6) stage = 6;
  if (stage < -6) stage = -6;
  uint16_t num = 2 + (stage > 0 ? stage : 0);
  uint16_t den = 2 + (stage < 0 ? -stage : 0);
  uint32_t v = (uint32_t)base * num / den;
  return v < 1 ? 1 : (v > 65535 ? 65535 : (uint16_t)v);
}

static uint16_t clampStat(uint32_t v) { return v < 1 ? 1 : (v > 65535 ? 65535 : (uint16_t)v); }

// A stat as it stands in the fight: stages, then the ailment penalties, then
// the abilities that bend those penalties (Guts shrugs off the burn, Quick
// Feet the paralysis). `useStages` false is a critical hit or Unaware.
static uint16_t statNow(const Combatant &c, uint8_t idx, bool useStages = true) {
  uint32_t v = useStages ? stagedStat(c.base[idx], c.stage[idx]) : c.base[idx];
  if (idx == SI_ATK && c.ailment == AIL_BURN && c.ability != AB_GUTS) v /= 2;
  if (idx == SI_SPE && c.ailment != AIL_NONE && c.ability == AB_QUICK_FEET) v = v * 3 / 2;
  else if (idx == SI_SPE && c.ailment == AIL_PARA) v /= 2;
  return clampStat(v);
}

// ---------- weather ----------

BattleField battleField;

void battleFieldReset() { battleField = BattleField(); }

uint8_t battleWeather(const Combatant &a, const Combatant &b) {
  if (battleField.weather == WX_NONE) return WX_NONE;
  // Cloud Nine and Air Lock leave the weather up but take away its effects.
  if (a.ability == AB_CLOUD_NINE || a.ability == AB_AIR_LOCK ||
      b.ability == AB_CLOUD_NINE || b.ability == AB_AIR_LOCK)
    return WX_NONE;
  return battleField.weather;
}

static bool startWeather(uint8_t wx, TurnLog &log) {
  if (wx == WX_NONE || battleField.weather == wx) return false;
  battleField.weather = wx;
  battleField.turns = WEATHER_TURNS;
  log.weatherSet = wx;
  return true;
}

void battleWeatherTick(TurnLog &log) {
  log = TurnLog();
  if (battleField.weather == WX_NONE) return;
  if (battleField.turns > 0) battleField.turns--;
  if (battleField.turns == 0) {
    log.weatherEnded = battleField.weather;
    battleField.weather = WX_NONE;
  }
}

static bool isPowder(const MoveEntry &m) {
  return strstr(m.name, "POWDER") || strstr(m.name, "SPORE");
}

static uint16_t effAgainst(const Combatant &atk, uint8_t type, const Combatant &def);
static uint8_t defAb(const Combatant &atk, const Combatant &def);

// Status moves ignore the type chart, with two exceptions from the games:
// THUNDER WAVE cannot paralyse a GROUND type, and powders and spores do nothing
// to GRASS types (or through Overcoat).
static bool statusMoveImmune(const Combatant &atk, const Combatant &def, const MoveEntry &m) {
  return (m.type == T_ELECTRIC && effAgainst(atk, T_ELECTRIC, def) == 0) ||
         (isPowder(m) && (hasStab(def.dex, T_GRASS) || defAb(atk, def) == AB_OVERCOAT));
}

// ---------- ability helpers ----------

// Mold Breaker: the attacker ignores whatever the defender's ability would do
// to its move. Static and Rough Skin still bite -- they are the DEFENDER's
// response to being hit, not something that stops the hit.
static uint8_t defAb(const Combatant &atk, const Combatant &def) {
  return atk.ability == AB_MOLD_BREAKER ? (uint8_t)AB_NONE : def.ability;
}

static uint8_t moveTypeOf(const Combatant &atk, const MoveEntry &m) {
  return atk.ability == AB_NORMALIZE ? (uint8_t)T_NORMAL : m.type;
}

static bool isPunch(const MoveEntry &m) { return strstr(m.name, "PUNCH") != nullptr; }
static bool isBite(const MoveEntry &m) {
  return !strcmp(m.name, "BITE") || !strcmp(m.name, "CRUNCH") || strstr(m.name, "FANG");
}

// Type effectiveness, with Scrappy letting NORMAL and FIGHTING touch a GHOST.
static uint16_t effAgainst(const Combatant &atk, uint8_t type, const Combatant &def) {
  if (def.dex < 1 || def.dex > DEX_COUNT) return 100;
  uint8_t t1 = DEX_TBL[def.dex].type1, t2 = DEX_TBL[def.dex].type2;
  if (atk.ability == AB_SCRAPPY && (type == T_NORMAL || type == T_FIGHTING)) {
    if (t2 == T_GHOST) t2 = T_NONE;
    if (t1 == T_GHOST) { t1 = t2; t2 = T_NONE; }
    if (t1 == T_NONE) return 100;
  }
  return typeEffPct(type, t1, t2);
}

uint8_t battleAbilityImmunity(const Combatant &atk, const Combatant &def, uint8_t mv) {
  if (!mv || mv >= MOVE_COUNT) return AB_NONE;
  const MoveEntry &m = MOVE_TBL[mv];
  if (m.cat == MC_STATUS) return AB_NONE;
  uint8_t ab = defAb(atk, def), t = moveTypeOf(atk, m);
  switch (ab) {
    case AB_LEVITATE:      return t == T_GROUND ? ab : AB_NONE;
    case AB_FLASH_FIRE:    return t == T_FIRE ? ab : AB_NONE;
    case AB_WATER_ABSORB: case AB_DRY_SKIN: case AB_STORM_DRAIN:
                           return t == T_WATER ? ab : AB_NONE;
    case AB_VOLT_ABSORB: case AB_LIGHTNING_ROD: case AB_MOTOR_DRIVE:
                           return t == T_ELECTRIC ? ab : AB_NONE;
    case AB_SAP_SIPPER:    return t == T_GRASS ? ab : AB_NONE;
    case AB_WONDER_GUARD:  return effAgainst(atk, t, def) <= 100 ? ab : AB_NONE;
  }
  return AB_NONE;
}

// Abilities that refuse an ailment outright. `wx` is the weather as it acts
// (battleWeather), for Leaf Guard and for the sun, which nothing freezes in.
static bool abilityBlocksAilment(uint8_t ab, uint8_t ail, uint8_t wx = WX_NONE) {
  if (wx == WX_SUN && ail == AIL_FREEZE) return true;
  if (wx == WX_SUN && ab == AB_LEAF_GUARD && ail != AIL_CONFUSE) return true;
  switch (ab) {
    case AB_LIMBER:       return ail == AIL_PARA;
    case AB_INSOMNIA: case AB_VITAL_SPIRIT: case AB_SWEET_VEIL: return ail == AIL_SLEEP;
    case AB_IMMUNITY:     return ail == AIL_POISON;
    case AB_WATER_VEIL:   return ail == AIL_BURN;
    case AB_MAGMA_ARMOR:  return ail == AIL_FREEZE;
    case AB_OWN_TEMPO:    return ail == AIL_CONFUSE;
  }
  return false;
}

// Would `ail` take hold on `c`? The ONE answer: inflict() asks it before acting
// and the AI asks it before spending a turn on a status move.
static bool wouldInflict(const Combatant &c, uint8_t ail, uint8_t blockAb, uint8_t wx) {
  if (c.fainted() || ail == AIL_NONE) return false;
  if (abilityBlocksAilment(blockAb, ail, wx)) return false;
  if (ail == AIL_CONFUSE) return c.confuseTurns == 0;
  if (c.ailment != AIL_NONE) return false;
  // a type cannot be given the status it is made of
  if ((ail == AIL_BURN && hasStab(c.dex, T_FIRE)) ||
      (ail == AIL_FREEZE && hasStab(c.dex, T_ICE)) ||
      (ail == AIL_POISON && (hasStab(c.dex, T_POISON) || hasStab(c.dex, T_STEEL))) ||
      (ail == AIL_PARA && hasStab(c.dex, T_ELECTRIC)))
    return false;
  return true;
}

// Gives `c` an ailment if nothing stops it: an existing status, its own type,
// or `blockAb` (the ability that counts -- AB_NONE when Mold Breaker is at work).
static bool inflict(Combatant &c, uint8_t ail, uint8_t blockAb, uint8_t wx = WX_NONE) {
  if (!wouldInflict(c, ail, blockAb, wx)) return false;
  if (ail == AIL_CONFUSE) {
    c.confuseTurns = 2 + random(3);
    return true;
  }
  c.ailment = ail;
  c.toxicN = 0;
  if (ail == AIL_SLEEP) c.ailTurns = 2 + random(3);
  return true;
}

static const uint8_t STAGE_BIT[SI_COUNT] = { ST_ATK, ST_DEF, ST_SPA, ST_SPD, ST_SPE };

static int8_t bump(Combatant &c, uint8_t idx, int delta) {
  int v = c.stage[idx] + delta;
  v = v > 6 ? 6 : (v < -6 ? -6 : v);
  int8_t moved = (int8_t)(v - c.stage[idx]);
  c.stage[idx] = (int8_t)v;
  return moved;
}

// Every stat-stage change goes through here, so Contrary, Clear Body and
// friends, and Defiant / Competitive answer the same way whatever caused it.
// `byFoe` is true when the opponent is doing it (a move or Intimidate); `ab` is
// the target's ability as the source sees it (AB_NONE under Mold Breaker).
// `who` is the target's side in the log. Returns how many stages moved.
static int changeStages(Combatant &c, uint8_t mask, int8_t delta, bool byFoe,
                        uint8_t ab, TurnLog &log, uint8_t who) {
  if (!mask || !delta) return 0;
  if (c.ability == AB_CONTRARY) { delta = -delta; log.noteAbility(AB_CONTRARY, who); }
  if (byFoe && delta < 0) {
    if (ab == AB_CLEAR_BODY || ab == AB_WHITE_SMOKE || ab == AB_FULL_METAL_BODY) {
      log.noteAbility(ab, who);
      return 0;
    }
    if (ab == AB_HYPER_CUTTER && (mask & ST_ATK)) { mask &= ~ST_ATK; log.noteAbility(ab, who); }
    if (ab == AB_BIG_PECKS && (mask & ST_DEF))    { mask &= ~ST_DEF; log.noteAbility(ab, who); }
  }
  int moved = 0;
  bool dropped = false;
  for (int i = 0; i < SI_COUNT; i++) {
    if (!(mask & STAGE_BIT[i])) continue;
    int8_t m = bump(c, i, delta);
    moved += m < 0 ? -m : m;
    if (m < 0) dropped = true;
  }
  if (byFoe && dropped) {
    if (c.ability == AB_DEFIANT)     { bump(c, SI_ATK, 2); log.noteAbility(AB_DEFIANT, who); }
    if (c.ability == AB_COMPETITIVE) { bump(c, SI_SPA, 2); log.noteAbility(AB_COMPETITIVE, who); }
  }
  return moved;
}

static void hurt(Combatant &c, uint16_t amount) {
  c.hp = (amount >= c.hp) ? 0 : c.hp - amount;
}

static void heal(Combatant &c, uint16_t amount) {
  uint32_t v = (uint32_t)c.hp + amount;
  c.hp = v > c.maxHp ? c.maxHp : (uint16_t)v;
}

static uint16_t fraction(const Combatant &c, uint8_t den) {
  uint16_t v = c.maxHp / den;
  return v ? v : 1;
}

// ---------- damage ----------

// roll is 217..255, the series' damage spread, passed in so tests can pin it.
uint16_t battleDamage(const Combatant &atk, const Combatant &def, uint8_t mv,
                      bool crit, uint8_t roll) {
  if (!mv || mv >= MOVE_COUNT) return 0;
  const MoveEntry &m = MOVE_TBL[mv];
  if (m.cat == MC_STATUS) return 0;
  if (battleAbilityImmunity(atk, def, mv)) return 0;
  uint8_t dAb = defAb(atk, def);
  uint8_t type = moveTypeOf(atk, m);
  uint16_t eff = effAgainst(atk, type, def);
  if (eff == 0) return 0;               // immune: no chip, no minimum

  if (m.effect == EF_FIXED_LVL) return atk.level ? atk.level : 1;
  if (m.effect == EF_FIXED) return m.param > 0 ? (uint16_t)m.param : 1;

  bool phys = (m.cat == MC_PHYS);
  uint8_t ai = phys ? SI_ATK : SI_SPA, di = phys ? SI_DEF : SI_SPD;
  // A critical hit ignores the defender's positive stages and the attacker's
  // negative ones, so a Barrier cannot make you immune to a lucky roll.
  // Unaware does the same for the stages of whoever is NOT Unaware.
  bool atkStages = !(dAb == AB_UNAWARE) && !(crit && atk.stage[ai] < 0);
  bool defStages = !(atk.ability == AB_UNAWARE) && !(crit && def.stage[di] > 0);
  uint32_t A = statNow(atk, ai, atkStages);
  uint32_t D = statNow(def, di, defStages);

  // attacker's stat
  if (phys && (atk.ability == AB_HUGE_POWER || atk.ability == AB_PURE_POWER)) A *= 2;
  if (phys && atk.ability == AB_HUSTLE) A = A * 3 / 2;
  if (phys && atk.ability == AB_GUTS && atk.ailment != AIL_NONE) A = A * 3 / 2;
  if (dAb == AB_THICK_FAT && (type == T_FIRE || type == T_ICE)) A /= 2;
  uint8_t wx = battleWeather(atk, def);
  if (!phys && atk.ability == AB_SOLAR_POWER && wx == WX_SUN) A = A * 3 / 2;
  // defender's stat
  if (!phys && wx == WX_SAND && hasStab(def.dex, T_ROCK)) D = D * 3 / 2;   // Gen 4+
  if (phys && dAb == AB_FUR_COAT) D *= 2;
  if (phys && dAb == AB_MARVEL_SCALE && def.ailment != AIL_NONE) D = D * 3 / 2;
  if (!D) D = 1;
  if (!A) A = 1;

  // power
  uint32_t power = m.power;
  if (atk.ability == AB_TECHNICIAN && power <= 60) power = power * 3 / 2;
  if (atk.hp * 3 <= atk.maxHp &&
      ((atk.ability == AB_OVERGROW && type == T_GRASS) ||
       (atk.ability == AB_BLAZE && type == T_FIRE) ||
       (atk.ability == AB_TORRENT && type == T_WATER) ||
       (atk.ability == AB_SWARM && type == T_BUG)))
    power = power * 3 / 2;
  if (atk.ability == AB_IRON_FIST && isPunch(m)) power = power * 6 / 5;
  if (atk.ability == AB_STRONG_JAW && isBite(m)) power = power * 3 / 2;
  if (atk.ability == AB_RECKLESS && m.effect == EF_RECOIL) power = power * 6 / 5;
  if (atk.ability == AB_SHEER_FORCE && m.ailment != AIL_NONE && m.ailChance)
    power = power * 13 / 10;
  if (atk.ability == AB_NORMALIZE) power = power * 6 / 5;
  if (atk.ability == AB_SAND_FORCE && wx == WX_SAND &&
      (type == T_ROCK || type == T_GROUND || type == T_STEEL))
    power = power * 13 / 10;
  // SOLAR BEAM is half power in any weather but sun
  if (m.effect == EF_CHARGE && type == T_GRASS && wx != WX_NONE && wx != WX_SUN) power /= 2;
  if (!power) power = 1;

  uint32_t dmg = (2UL * atk.level / 5 + 2) * power * A / D / 50 + 2;
  if (crit) dmg = (atk.ability == AB_SNIPER) ? dmg * 3 : dmg * 2;
  if (hasStab(atk.dex, type)) dmg = (atk.ability == AB_ADAPTABILITY) ? dmg * 2 : dmg * 3 / 2;
  // rain powers water and douses fire; sun the other way round
  if ((wx == WX_RAIN && type == T_WATER) || (wx == WX_SUN && type == T_FIRE)) dmg = dmg * 3 / 2;
  if ((wx == WX_RAIN && type == T_FIRE) || (wx == WX_SUN && type == T_WATER)) dmg /= 2;
  dmg = dmg * eff / 100;
  if (eff < 100 && atk.ability == AB_TINTED_LENS) dmg *= 2;
  if (eff > 100 && (dAb == AB_FILTER || dAb == AB_SOLID_ROCK || dAb == AB_PRISM_ARMOR))
    dmg = dmg * 3 / 4;
  if (type == T_FIRE && dAb == AB_HEATPROOF) dmg /= 2;
  if (dAb == AB_MULTISCALE && def.hp == def.maxHp) dmg /= 2;
  dmg = dmg * roll / 255;
  return dmg < 1 ? 1 : (dmg > 65535 ? 65535 : (uint16_t)dmg);
}

// ---------- turn order ----------

static int priorityOf(const Combatant &c, uint8_t mv) {
  if (!mv || mv >= MOVE_COUNT) return 0;
  const MoveEntry &m = MOVE_TBL[mv];
  int p = (m.effect == EF_PRIORITY) ? m.param : 0;
  if (c.ability == AB_PRANKSTER && m.cat == MC_STATUS) p += 1;
  return p;
}

bool battleMovesFirst(const Combatant &a, uint8_t ma,
                      const Combatant &b, uint8_t mb) {
  int pa = priorityOf(a, ma), pb = priorityOf(b, mb);
  if (pa != pb) return pa > pb;
  // Stall moves last within its priority, whatever its speed
  bool sa_ = a.ability == AB_STALL, sb_ = b.ability == AB_STALL;
  if (sa_ != sb_) return sb_;
  uint32_t sa = statNow(a, SI_SPE), sb = statNow(b, SI_SPE);
  uint8_t wx = battleWeather(a, b);
  auto rush = [wx](const Combatant &c) {
    return (wx == WX_RAIN && c.ability == AB_SWIFT_SWIM) || (wx == WX_SUN && c.ability == AB_CHLOROPHYLL) ||
           (wx == WX_SAND && c.ability == AB_SAND_RUSH)  || (wx == WX_HAIL && c.ability == AB_SLUSH_RUSH);
  };
  if (rush(a)) sa *= 2;
  if (rush(b)) sb *= 2;
  if (sa != sb) return sa > sb;
  return random(2) == 0;               // a genuine speed tie is a coin flip
}

// ---------- semi-invulnerable ----------

bool battleHidden(const Combatant &c) {
  return !c.fainted() && c.charging && c.charging < MOVE_COUNT &&
         MOVE_TBL[c.charging].effect == EF_CHARGE && MOVE_TBL[c.charging].param == 1;
}

// ---------- switching in ----------

// Leaving the field. TOXIC stays a bad poison but its counter starts over at
// 1/16, as in Gen 3-4 -- switching out is the counterplay to TOXIC.
void battleSwitchOut(Combatant &c) {
  if (c.toxicN) c.toxicN = 1;
}

void battleSwitchIn(Combatant &in, Combatant &foe, TurnLog &log) {
  log = TurnLog();
  if (in.entered || in.fainted()) return;
  in.entered = true;
  if (in.ability == AB_INTIMIDATE && !foe.fainted()) {
    log.noteAbility(AB_INTIMIDATE, 0);
    uint8_t fa = foe.ability;
    // the modern games let these four shrug Intimidate off as well
    if (fa == AB_INNER_FOCUS || fa == AB_OBLIVIOUS || fa == AB_OWN_TEMPO || fa == AB_SCRAPPY)
      log.noteAbility(fa, 1);
    else
      changeStages(foe, ST_ATK, -1, true, fa, log, 1);
  }
  // Drizzle, Drought, Sand Stream, Snow Warning: five turns, as from Gen 6 on
  {
    uint8_t wx = in.ability == AB_DRIZZLE ? WX_RAIN : in.ability == AB_DROUGHT ? WX_SUN :
                 in.ability == AB_SAND_STREAM ? WX_SAND : in.ability == AB_SNOW_WARNING ? WX_HAIL : WX_NONE;
    if (wx != WX_NONE && startWeather(wx, log)) log.noteAbility(in.ability, 0);
  }
  if (in.ability == AB_DOWNLOAD && !foe.fainted()) {
    log.noteAbility(AB_DOWNLOAD, 0);
    // raises whichever attack the foe's weaker defence is weaker against
    if (foe.base[SI_DEF] < foe.base[SI_SPD]) bump(in, SI_ATK, 1);
    else bump(in, SI_SPA, 1);
  }
}

// ---------- one action ----------

void battleAct(Combatant &atk, Combatant &def, uint8_t mv, TurnLog &log) {
  log = TurnLog();
  log.move = mv;
  if (atk.fainted() || def.fainted()) { log.skipped = true; return; }

  // Truant: every other turn is spent loafing, whatever else is going on
  if (atk.ability == AB_TRUANT) {
    if (atk.loafing) {
      atk.loafing = false;
      log.skipped = true;
      log.noteAbility(AB_TRUANT, 0);
      return;
    }
    atk.loafing = true;
  }

  // --- things that can cost the turn before a move is even chosen
  if (atk.recharge) { atk.recharge = false; log.skipped = true; return; }
  if (atk.ailment == AIL_FREEZE) {
    if (random(100) < 20) atk.ailment = AIL_NONE;   // thaws
    else { log.skipped = true; return; }
  }
  if (atk.ailment == AIL_SLEEP) {
    // Early Bird wakes twice as fast
    uint8_t step = atk.ability == AB_EARLY_BIRD ? 2 : 1;
    atk.ailTurns = atk.ailTurns > step ? atk.ailTurns - step : 0;
    if (atk.ailTurns == 0) atk.ailment = AIL_NONE;
    else { log.skipped = true; return; }
  }
  if (atk.ailment == AIL_PARA && random(100) < 25) { log.skipped = true; return; }
  if (atk.confuseTurns) {
    atk.confuseTurns--;
    if (random(100) < 33) {               // hits itself instead
      uint16_t self = (2UL * atk.level / 5 + 2) * 40 *
                          atk.base[SI_ATK] / (atk.base[SI_DEF] ? atk.base[SI_DEF] : 1) / 50 + 2;
      hurt(atk, self);
      log.hurtSelf = true;
      log.damage = self;
      return;
    }
  }

  // a wound-up EF_CHARGE move fires this turn instead of whatever was picked
  if (atk.charging) { mv = atk.charging; atk.charging = 0; }
  else if (mv && mv < MOVE_COUNT && MOVE_TBL[mv].effect == EF_CHARGE &&
           !(MOVE_TBL[mv].type == T_GRASS && battleWeather(atk, def) == WX_SUN)) {
    // (SOLAR BEAM fires at once in the sun)
    atk.charging = mv;
    log.charged = true;
    return;
  }

  if (!mv || mv >= MOVE_COUNT) { log.skipped = true; return; }
  const MoveEntry &m = MOVE_TBL[mv];
  log.move = mv;
  uint8_t dAb = defAb(atk, def);
  bool phys = (m.cat == MC_PHYS);

  // --- accuracy. acc 0 means it cannot miss (SWIFT, and every status move);
  // No Guard on EITHER side means nothing misses.
  bool noGuard = atk.ability == AB_NO_GUARD || def.ability == AB_NO_GUARD;
  // Underground or in the air: nothing aimed at it lands, never-miss moves
  // included. No Guard is the one exception, as in the games.
  if (m.target != TG_SELF && battleHidden(def) && !noGuard) {
    log.missed = true;
    log.dodged = true;
    return;
  }
  uint8_t wx = battleWeather(atk, def);
  // THUNDER cannot miss in rain and is 50% in sun; BLIZZARD cannot miss in hail
  bool sureInWeather = (wx == WX_RAIN && !strcmp(m.name, "THUNDER")) ||
                       (wx == WX_HAIL && !strcmp(m.name, "BLIZZARD"));
  if (m.acc && m.effect != EF_NEVER_MISS && !noGuard && !sureInWeather) {
    uint32_t acc = m.acc;
    if (wx == WX_SUN && !strcmp(m.name, "THUNDER")) acc = 50;
    if ((wx == WX_SAND && dAb == AB_SAND_VEIL) || (wx == WX_HAIL && dAb == AB_SNOW_CLOAK))
      acc = acc * 4 / 5;
    if (atk.ability == AB_COMPOUND_EYES) acc = acc * 13 / 10;
    if (phys && atk.ability == AB_HUSTLE) acc = acc * 4 / 5;
    if (dAb == AB_TANGLED_FEET && def.confuseTurns) acc = acc * 3 / 4;
    if (random(100) >= acc) { log.missed = true; return; }
  }

  if (m.cat == MC_STATUS) {
    if (m.effect == EF_HEAL) {
      heal(atk, (uint32_t)atk.maxHp * (m.param > 0 ? m.param : 50) / 100);
      log.healed = true;
    } else if (m.effect == EF_AILMENT) {
      if (statusMoveImmune(atk, def, m)) { log.immune = true; return; }
      if (!inflict(def, m.ailment, dAb, wx)) { log.failed = true; return; }
      log.inflicted = m.ailment;
      if (m.ailment == AIL_POISON && m.param == 1) def.toxicN = 1;   // badly poisoned
      if (def.ability == AB_SYNCHRONIZE &&
          (m.ailment == AIL_BURN || m.ailment == AIL_PARA || m.ailment == AIL_POISON) &&
          inflict(atk, m.ailment, atk.ability, wx))
        log.noteAbility(AB_SYNCHRONIZE, 1);
    } else if (m.effect == EF_WEATHER) {
      if (!startWeather((uint8_t)m.param, log)) log.failed = true;   // already that weather
    } else if (m.effect == EF_STAGE) {
      bool self = (m.target == TG_SELF);
      Combatant &t = self ? atk : def;
      int8_t d = m.stages;
      if (t.ability == AB_CONTRARY) d = -d;   // so the narration says which way
      changeStages(t, m.statMask, m.stages, !self, self ? t.ability : dAb, log, self ? 0 : 1);
      log.stageMask = m.statMask;
      log.stageDelta = d;
    }
    return;
  }

  // --- abilities that swallow the move whole (Levitate, Volt Absorb...)
  uint8_t imm = battleAbilityImmunity(atk, def, mv);
  if (imm) {
    log.immune = true;
    log.noteAbility(imm, 1);
    switch (imm) {
      case AB_WATER_ABSORB: case AB_VOLT_ABSORB: case AB_DRY_SKIN:
        heal(def, fraction(def, 4)); log.healed = true; break;
      case AB_LIGHTNING_ROD: case AB_STORM_DRAIN: bump(def, SI_SPA, 1); break;
      case AB_MOTOR_DRIVE: bump(def, SI_SPE, 1); break;
      case AB_SAP_SIPPER:  bump(def, SI_ATK, 1); break;
    }
    return;
  }

  // --- damage, including multi-hit
  uint8_t hits = (m.effect == EF_MULTI)
                     ? (atk.ability == AB_SKILL_LINK ? 5 : (uint8_t)(2 + random(4))) : 1;
  uint16_t total = 0;
  log.effPct = effAgainst(atk, moveTypeOf(atk, m), def);
  if (log.effPct == 0) { log.immune = true; return; }
  bool noCrit = (dAb == AB_BATTLE_ARMOR || dAb == AB_SHELL_ARMOR);
  uint8_t critDen = atk.ability == AB_SUPER_LUCK ? 8 : 16;
  bool critTaken = false;
  for (uint8_t h = 0; h < hits; h++) {
    bool crit = !noCrit && random(critDen) == 0;   // ~6%, the series' base rate
    bool full = def.hp == def.maxHp;
    uint16_t d = battleDamage(atk, def, mv, crit, (uint8_t)(217 + random(39)));
    // Sturdy: from full health, one hit can never be the last
    if (dAb == AB_STURDY && full && d >= def.hp && def.hp > 1) {
      d = def.hp - 1;
      log.noteAbility(AB_STURDY, 1);
    }
    total += d;
    if (crit) { log.crit = true; critTaken = true; }
    hurt(def, d);
    if (def.fainted()) { hits = h + 1; break; }
  }
  log.hits = hits;
  log.damage = total;

  bool noIndirect = atk.ability == AB_MAGIC_GUARD;
  if (m.effect == EF_RECOIL && m.param > 0 && atk.ability != AB_ROCK_HEAD && !noIndirect)
    hurt(atk, total / m.param ? total / m.param : 1);
  if (m.effect == EF_DRAIN && m.param > 0) heal(atk, total * m.param / 100);
  if (m.effect == EF_RECHARGE) atk.recharge = true;

  // --- secondary ailment. Never overwrites an existing one, and confusion is
  // tracked separately so it can stack with a real status, as in the games.
  // Sheer Force trades it for power; Shield Dust refuses it; Serene Grace
  // doubles the odds.
  uint16_t chance = m.ailChance;
  if (atk.ability == AB_SERENE_GRACE) chance *= 2;
  if (atk.ability == AB_SHEER_FORCE || dAb == AB_SHIELD_DUST) chance = 0;
  if (m.ailment != AIL_NONE && chance && !def.fainted() && random(100) < chance) {
    if (inflict(def, m.ailment, dAb, wx)) {
      log.inflicted = m.ailment;
      // Synchronize hands a burn, paralysis or poison straight back
      if (def.ability == AB_SYNCHRONIZE &&
          (m.ailment == AIL_BURN || m.ailment == AIL_PARA || m.ailment == AIL_POISON) &&
          inflict(atk, m.ailment, atk.ability, wx))
        log.noteAbility(AB_SYNCHRONIZE, 1);
    }
  }

  // --- contact. TamaPoke's moves carry no contact flag, so a PHYSICAL hit is
  // taken as contact -- true of almost every physical move in the games.
  if (phys && total) {
    uint8_t da = def.ability;   // the defender's reaction, not stopped by Mold Breaker
    if (!atk.fainted() && random(100) < 30) {
      uint8_t give = AIL_NONE;
      if (da == AB_STATIC) give = AIL_PARA;
      else if (da == AB_FLAME_BODY) give = AIL_BURN;
      else if (da == AB_POISON_POINT) give = AIL_POISON;
      else if (da == AB_EFFECT_SPORE) {
        static const uint8_t SPORE[3] = { AIL_POISON, AIL_PARA, AIL_SLEEP };
        if (!hasStab(atk.dex, T_GRASS)) give = SPORE[random(3)];   // grass is immune to spores
      }
      if (give != AIL_NONE && inflict(atk, give, atk.ability, wx)) log.noteAbility(da, 1);
    }
    if (!atk.fainted() && !noIndirect && (da == AB_ROUGH_SKIN || da == AB_IRON_BARBS)) {
      hurt(atk, fraction(atk, 8));
      log.noteAbility(da, 1);
    }
    if (!atk.fainted() && !noIndirect && da == AB_AFTERMATH && def.fainted()) {
      hurt(atk, fraction(atk, 4));
      log.noteAbility(da, 1);
    }
    if (atk.ability == AB_POISON_TOUCH && !def.fainted() && random(100) < 30 &&
        inflict(def, AIL_POISON, dAb, wx))
      log.noteAbility(AB_POISON_TOUCH, 0);
  }

  // --- the defender reacts to having been hit
  if (!def.fainted() && total) {
    uint8_t t = moveTypeOf(atk, m);
    if (def.ability == AB_JUSTIFIED && t == T_DARK) {
      bump(def, SI_ATK, 1); log.noteAbility(AB_JUSTIFIED, 1);
    }
    if (def.ability == AB_RATTLED && (t == T_BUG || t == T_GHOST || t == T_DARK)) {
      bump(def, SI_SPE, 1); log.noteAbility(AB_RATTLED, 1);
    }
    if (def.ability == AB_WEAK_ARMOR && phys) {
      bump(def, SI_DEF, -1); bump(def, SI_SPE, 2); log.noteAbility(AB_WEAK_ARMOR, 1);
    }
    if (def.ability == AB_ANGER_POINT && critTaken) {
      def.stage[SI_ATK] = 6; log.noteAbility(AB_ANGER_POINT, 1);
    }
  }
  // --- and the attacker on a knockout
  if (def.fainted() && !atk.fainted()) {
    if (atk.ability == AB_MOXIE) { bump(atk, SI_ATK, 1); log.noteAbility(AB_MOXIE, 0); }
    if (atk.ability == AB_BEAST_BOOST) {
      uint8_t best = 0;
      for (uint8_t i = 1; i < SI_COUNT; i++) if (atk.base[i] > atk.base[best]) best = i;
      bump(atk, best, 1);
      log.noteAbility(AB_BEAST_BOOST, 0);
    }
  }
  log.targetFainted = def.fainted();
}

// ---------- end of turn ----------

void battleEndTurn(Combatant &c, TurnLog &log, const Combatant *foe) {
  log = TurnLog();
  if (c.fainted()) return;
  uint8_t wx = battleWeather(c, foe ? *foe : c);
  bool guard = c.ability == AB_MAGIC_GUARD;

  // --- the weather, first, as in the games
  if (wx == WX_SAND || wx == WX_HAIL) {
    bool sandProof = hasStab(c.dex, T_ROCK) || hasStab(c.dex, T_GROUND) || hasStab(c.dex, T_STEEL) ||
                     c.ability == AB_SAND_VEIL || c.ability == AB_SAND_RUSH || c.ability == AB_SAND_FORCE;
    bool hailProof = hasStab(c.dex, T_ICE) || c.ability == AB_ICE_BODY ||
                     c.ability == AB_SNOW_CLOAK || c.ability == AB_SLUSH_RUSH;
    if (wx == WX_HAIL && c.ability == AB_ICE_BODY && c.hp < c.maxHp) {
      heal(c, fraction(c, 16)); log.healed = true; log.noteAbility(AB_ICE_BODY, 0);
    } else if (!guard && c.ability != AB_OVERCOAT && !(wx == WX_SAND ? sandProof : hailProof)) {
      uint16_t chip = fraction(c, 16);
      hurt(c, chip);
      log.damage = chip;
      log.weatherHurt = wx;
      log.targetFainted = c.fainted();
      if (c.fainted()) return;
    }
  }
  if (wx == WX_RAIN && c.hp < c.maxHp) {
    if (c.ability == AB_RAIN_DISH) { heal(c, fraction(c, 16)); log.healed = true; log.noteAbility(AB_RAIN_DISH, 0); }
    if (c.ability == AB_DRY_SKIN)  { heal(c, fraction(c, 8));  log.healed = true; log.noteAbility(AB_DRY_SKIN, 0); }
  }
  if (wx == WX_SUN && !guard && (c.ability == AB_DRY_SKIN || c.ability == AB_SOLAR_POWER)) {
    hurt(c, fraction(c, 8));
    log.noteAbility(c.ability, 0);
    log.targetFainted = c.fainted();
    if (c.fainted()) return;
  }
  // Hydration washes a status off in the rain; Shed Skin is a 30% shake
  if (c.ailment != AIL_NONE && c.ability == AB_HYDRATION && wx == WX_RAIN) {
    c.ailment = AIL_NONE; c.ailTurns = 0; c.toxicN = 0;
    log.noteAbility(AB_HYDRATION, 0);
  }
  if (c.ailment != AIL_NONE && c.ability == AB_SHED_SKIN && random(100) < 30) {
    c.ailment = AIL_NONE;
    c.ailTurns = 0;
    c.toxicN = 0;
    log.noteAbility(AB_SHED_SKIN, 0);
  }
  if (c.ailment == AIL_POISON && c.ability == AB_POISON_HEAL) {
    if (c.hp < c.maxHp) {
      heal(c, fraction(c, 8));
      log.healed = true;
      log.noteAbility(AB_POISON_HEAL, 0);
    }
  } else if ((c.ailment == AIL_BURN || c.ailment == AIL_POISON) && !guard) {
    // TOXIC: 1/16 the first turn, 2/16 the next, and so on (capped at 15/16)
    uint16_t chip = fraction(c, 16);
    if (c.ailment == AIL_POISON && c.toxicN) {
      chip = (uint32_t)c.maxHp * c.toxicN / 16;
      if (!chip) chip = 1;
      if (c.toxicN < 15) c.toxicN++;
    }
    hurt(c, chip);
    log.damage += chip;
    log.inflicted = c.ailment;
    log.targetFainted = c.fainted();
  }
  if (!c.fainted() && c.ability == AB_SPEED_BOOST && c.stage[SI_SPE] < 6) {
    bump(c, SI_SPE, 1);
    log.noteAbility(AB_SPEED_BOOST, 0);
  }
}

// ---------- move choice ----------

// A status or weather move that cannot do anything right now: the status would
// not take hold, or that weather is already up. Both AIs ask this one question.
static bool aiPointless(const Combatant &self, const Combatant &foe, uint8_t mv) {
  const MoveEntry &m = MOVE_TBL[mv];
  if (m.effect == EF_WEATHER) return battleField.weather == (uint8_t)m.param;
  if (m.effect == EF_AILMENT) {
    uint8_t ab = self.ability == AB_MOLD_BREAKER ? (uint8_t)AB_NONE : foe.ability;
    return statusMoveImmune(self, foe, m) || !wouldInflict(foe, m.ailment, ab, battleWeather(self, foe));
  }
  return false;
}

uint8_t aiChooseMove(const Combatant &self, const Combatant &foe, bool smart) {
  uint8_t legal[MOVE_SLOTS], n = 0;
  for (int i = 0; i < MOVE_SLOTS; i++)
    if (self.moves[i] && self.moves[i] < MOVE_COUNT) legal[n++] = self.moves[i];
  if (!n) return 0;
  if (!smart) {
    // Easy stays random, but not silly: a SANDSTORM into its own sandstorm, or
    // a second THUNDER WAVE, read as a bug rather than as an easy opponent.
    uint8_t useful[MOVE_SLOTS], u = 0;
    for (uint8_t i = 0; i < n; i++) if (!aiPointless(self, foe, legal[i])) useful[u++] = legal[i];
    return u ? useful[random(u)] : legal[random(n)];
  }

  int16_t bestScore = -32768;
  uint8_t best = legal[0];
  for (uint8_t i = 0; i < n; i++) {
    uint8_t mv = legal[i];
    const MoveEntry &m = MOVE_TBL[mv];
    int32_t sc;
    if (m.cat == MC_STATUS) {
      // A status move costs a whole turn, so it has to buy more than chip
      // damage would. Healing is worth it only when actually hurt; a boost is
      // worth it early and worthless once the stage is already stacked.
      if (m.effect == EF_HEAL) {
        int missing = (int)self.maxHp - self.hp;
        sc = (missing * 100 / (self.maxHp ? self.maxHp : 1)) - 30;
      } else if (m.effect == EF_STAGE) {
        int stacked = 0, hit = 0;
        const Combatant &t = (m.target == TG_SELF) ? self : foe;
        for (int k = 0; k < SI_COUNT; k++)
          if (m.statMask & STAGE_BIT[k]) { stacked += t.stage[k] * (m.stages > 0 ? 1 : -1); hit++; }
        if (!hit) hit = 1;
        // diminishing: +2 ATK is strong at stage 0, pointless at +6
        sc = 26 - (stacked * 12 / hit);
        // and never set up when one more hit would finish you
        if (self.hp * 3 < self.maxHp) sc -= 40;
      } else if (m.effect == EF_AILMENT) {
        if (aiPointless(self, foe, mv)) {
          sc = -1000;                       // it would fail: never waste the turn
        } else {
          // worth a share of what the foe has left; sleep most, confusion least
          int k = m.ailment == AIL_SLEEP ? 45 : m.ailment == AIL_CONFUSE ? 20 :
                  (m.ailment == AIL_POISON && m.param == 1) ? 35 : 28;
          if (m.ailment == AIL_PARA && statNow(foe, SI_SPE) > statNow(self, SI_SPE)) k += 15;
          if (m.ailment == AIL_BURN && foe.base[SI_ATK] > foe.base[SI_SPA]) k += 15;
          sc = (int32_t)foe.hp * k / 100;
          sc = sc * (m.acc ? m.acc : 100) / 100;
          if (self.hp * 3 < self.maxHp) sc /= 3;   // no time for it when nearly out
        }
      } else if (m.effect == EF_WEATHER) {
        if (aiPointless(self, foe, mv)) {
          sc = -1000;                       // already that weather
        } else {
          int k = 8;
          uint8_t w = (uint8_t)m.param;
          if ((w == WX_RAIN && hasStab(self.dex, T_WATER)) || (w == WX_SUN && hasStab(self.dex, T_FIRE))) k += 15;
          if ((w == WX_RAIN && hasStab(foe.dex, T_FIRE)) || (w == WX_SUN && hasStab(foe.dex, T_WATER))) k += 10;
          if ((w == WX_RAIN && self.ability == AB_SWIFT_SWIM) || (w == WX_SUN && self.ability == AB_CHLOROPHYLL) ||
              (w == WX_SAND && self.ability == AB_SAND_RUSH) || (w == WX_HAIL && self.ability == AB_SLUSH_RUSH))
            k += 20;
          sc = (int32_t)foe.hp * k / 100;
        }
      } else {
        sc = 5;
      }
    } else {
      uint16_t dmg = battleDamage(self, foe, mv, false, 236);  // average roll
      sc = dmg;
      if (dmg >= foe.hp) sc += 1000;              // a kill this turn beats all
      uint8_t acc = m.acc ? m.acc : 100;
      sc = sc * acc / 100;                        // discount what tends to miss
      if (m.effect == EF_RECHARGE) sc -= dmg / 4; // a free turn for the foe
      if (m.effect == EF_RECOIL) sc -= dmg / 6;
      if (m.effect == EF_CHARGE) sc -= dmg / 3;   // a turn spent winding up
      if (m.ailment != AIL_NONE && foe.ailment == AIL_NONE &&
          self.ability != AB_SHEER_FORCE &&
          !abilityBlocksAilment(foe.ability, m.ailment, battleWeather(self, foe)))
        sc += m.ailChance / 4;
    }
    // A foe underground or in the air cannot be reached this turn: anything
    // aimed at it is wasted, so a move on itself is worth more.
    if (m.target != TG_SELF && battleHidden(foe) &&
        self.ability != AB_NO_GUARD && foe.ability != AB_NO_GUARD)
      sc = -1000;
    if (sc > bestScore) { bestScore = (int16_t)sc; best = mv; }
  }
  return best;
}
