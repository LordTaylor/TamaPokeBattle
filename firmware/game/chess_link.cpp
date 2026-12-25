#include "chess_link.h"
#include "dex.h"
#include "pet_slot.h"
#include <stddef.h>
#include <string.h>

namespace {
constexpr uint8_t PROTOCOL = 0xF4;  // next to PvP, trades (0xF1, 0xF2) and raids (0xF3)
}

bool ChessLink::begin(int16_t species, const char *trainer, uint32_t nonce, uint32_t now) {
  if (!nonce || species < 1 || species > PET_COUNT) return false;
  if (radio.running() && !opened) return false;  // in use by someone else
  phase = Search;
  local = nonce;
  remote = 0;
  memset(mac, 0, sizeof mac);
  memset(name, 0, sizeof name);
  memset(theirName, 0, sizeof theirName);
  strncpy(name, trainer, sizeof name - 1);
  pet = species;
  theirPet = 0;
  plies = seq = seen = 0;
  last = chess::Move{};
  board = 0;
  started = heard = moved = now;
  sent = now - SEND_MS;
  if (active()) return true;  // the next game right after the last one
  uint8_t own[6];
  opened = radio.start(own);
  if (!opened) phase = Idle;
  return opened;
}

chess::Color ChessLink::color() const {
  const bool higher = local > remote;
  return higher == bool((local ^ remote) & 1) ? chess::White : chess::Black;
}

void ChessLink::confirm() {
  if (phase == Offer) phase = Ready;
}

void ChessLink::stop() {
  if (active()) radio.stop();
  opened = false;
}

void ChessLink::leave(uint32_t now) {
  if (!active() || !paired() || phase < Offer || phase > Play) {
    stop();
    phase = Idle;
    return;
  }
  phase = Leaving;
  started = now;
  sent = now - SEND_MS;
}

ChessLink::Event ChessLink::finish(State s) {
  phase = s;
  stop();
  return Changed;
}

void ChessLink::note(const chess::Match &match, uint32_t now) {
  if (plies == match.plies()) return;
  plies = match.plies();
  last = match.lastMove();
  board = uint32_t(match.position().hash());
  moved = now;
  sent = now - SEND_MS;  // a new move goes out at once
}

void ChessLink::transmit(uint32_t now) {
  Frame f;
  memset(&f, 0, sizeof f);
  f.magic = PVP_MAGIC;
  f.protocol = PROTOCOL;
  f.version = VERSION;
  f.state = phase;
  f.from = local;
  f.to = remote;
  f.seq = ++seq;
  if (paired()) {
    f.species = pet;
    memcpy(f.trainer, name, sizeof f.trainer);
    f.plies = plies;
    f.moveFrom = last.from;
    f.moveTo = last.to;
    f.promotion = last.promotion;
    f.board = board;
  }
  f.crc = petSlotCrc(&f, offsetof(Frame, crc));
  PvpOutPacket p;
  p.broadcast = !paired();
  memcpy(p.mac, mac, sizeof mac);
  p.len = sizeof f;
  memcpy(p.data, &f, sizeof f);
  radio.send(p);
  sent = now;
}

ChessLink::Event ChessLink::receive(const PvpInPacket &p, uint32_t now, chess::Match &match) {
  if (p.len < offsetof(Frame, state)) return Nothing;
  Frame f;
  memset(&f, 0, sizeof f);
  memcpy(&f, p.data, p.len < sizeof f ? p.len : sizeof f);
  if (f.magic != PVP_MAGIC || f.protocol != PROTOCOL) return Nothing;
  if (f.version != VERSION) return phase == Search ? finish(Update) : Nothing;  // its other fields may mean anything
  if (p.len != sizeof f || f.crc != petSlotCrc(&f, offsetof(Frame, crc))) return Nothing;
  if (!f.from || f.from == local || f.state < Search || f.state > Leaving) return Nothing;
  Event event = Nothing;
  if (phase == Search && ((f.state == Search && !f.to) || ((f.state == Offer || f.state == Ready) && f.to == local))) {
    memcpy(mac, p.mac, sizeof mac);
    remote = f.from;
    phase = Offer;
    started = heard = now;
    event = Changed;
  }
  if (f.to != local || f.from != remote || memcmp(mac, p.mac, sizeof mac)) return event;  // another board
  if (seen && int16_t(f.seq - seen) <= 0) return event;  // doubled or late
  if (f.species < 1 || f.species > PET_COUNT) return event;
  seen = f.seq;
  heard = now;
  if (!theirPet) {
    theirPet = f.species;
    memcpy(theirName, f.trainer, sizeof theirName);
    theirName[sizeof theirName - 1] = 0;
    event = Changed;
  }
  const bool nextMove = phase == Play && match.phase() == chess::Phase::Thinking && f.plies == match.plies() + 1;
  if (nextMove && !match.opponentMove({f.moveFrom, f.moveTo, chess::PieceType(f.promotion)}, f.board))
    return finish(Lost);  // the boards no longer agree
  if (f.state == Leaving) {
    if (phase != Play) return finish(Cancel);
    if (match.phase() == chess::Phase::Finished) {
      stop();  // it has seen the end
      return nextMove ? Moved : event;
    }
    if (match.plies() < chess::Match::RESIGN_PLIES) return finish(Cancel);
    match.opponentResigned();
    stop();
    return Moved;
  }
  if (phase == Ready && (f.state == Ready || f.state == Play)) {
    phase = Play;
    moved = now;
    return Started;  // a move in this frame comes again in the next one
  }
  return nextMove ? Moved : event;
}

void ChessLink::tickGoodbye(uint32_t now) {
  if (!active() || phase != Leaving) return;
  if (now - started > GOODBYE_MS) {
    stop();
    phase = Idle;
  } else if (now - sent >= SEND_MS / 3) transmit(now);
}

ChessLink::Event ChessLink::tick(uint32_t now, chess::Match &match) {
  if (!active() || phase == Leaving) return Nothing;
  Event event = Nothing;
  if (phase == Play) note(match, now);
  PvpInPacket p;
  for (int n = 0; n < 12 && active() && radio.receive(p); ++n) {
    const Event next = receive(p, now, match);
    if (next == Started || next == Moved) return next;  // the caller acts on it first
    if (next != Nothing) event = next;
  }
  if (!active()) return event;
  switch (phase) {
    case Search:
      if (now - started > SEARCH_MS) return finish(Cancel);
      break;
    case Offer: case Ready:
      if (now - heard > LINGER_MS) return finish(Lost);
      if (now - started > TABLE_MS) return finish(Cancel);
      break;
    case Play:
      if (match.phase() == chess::Phase::Finished) {
        if (now - moved > LINGER_MS) {
          stop();
          return event;
        }
      } else if (now - heard > LOST_MS) return finish(Lost);
      else if (now - moved > IDLE_MS) return finish(Cancel);
      break;
    default: return event;
  }
  if (now - sent >= SEND_MS) transmit(now);
  return event;
}
