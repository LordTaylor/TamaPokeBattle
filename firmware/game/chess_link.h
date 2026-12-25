#pragma once
#include "chess_match.h"
#include "pvp_link.h"
#include "trainer.h"

// Chess between two boards. Both keep the whole game and check every move themselves. Each frame repeats the
// sender's last move, so a lost, doubled or late packet needs no confirmation of its own.
class ChessLink {
 public:
  enum State : uint8_t {
    Idle, Search, Offer, Ready,  // looking, found a partner, agreed
    Play,                        // also after the last move, until the partner has had time to hear it
    Leaving,                     // says goodbye in the background, the screen is already gone
    Cancel, Lost, Update,        // called off, the partner vanished, the partner has another version
  };
  enum Event : uint8_t { Nothing, Changed, Started, Moved };  // after Started the caller starts the match
  static constexpr uint8_t VERSION = 1;
  static constexpr uint32_t SEND_MS = 150, SEARCH_MS = 60000, TABLE_MS = 120000;
  static constexpr uint32_t SILENT_MS = 4000, LOST_MS = 120000;  // a board may be carried out of range for a while
  static constexpr uint32_t IDLE_MS = 30 * 60000UL;              // nobody has moved: do not keep the radio on
  static constexpr uint32_t LINGER_MS = 25000, GOODBYE_MS = 500;

  explicit ChessLink(PvpLink &radio) : radio(radio) {}
  bool begin(int16_t species, const char *trainer, uint32_t nonce, uint32_t now);
  void confirm();
  Event tick(uint32_t now, chess::Match &match);
  void leave(uint32_t now);  // closes at once for the player, tickGoodbye() then tells the partner
  void tickGoodbye(uint32_t now);
  void stop();

  bool active() const { return opened && radio.running(); }  // the radio is shared with trades and raids
  State state() const { return phase; }
  bool paired() const { return remote != 0; }
  chess::Color color() const;
  bool partnerSilent(uint32_t now) const { return phase == Play && active() && now - heard > SILENT_MS; }
  unsigned code() const { return (local ^ remote) % 10000; }
  const char *trainer() const { return name; }
  const char *partner() const { return theirName; }
  int16_t species() const { return pet; }
  int16_t partnerSpecies() const { return theirPet; }

 private:
#pragma pack(push, 1)
  struct Frame {
    uint16_t magic;
    uint8_t protocol, version;
    State state;
    uint32_t from, to;
    uint16_t seq;
    int16_t species;
    uint16_t plies;           // moves made so far by both sides
    uint8_t moveFrom, moveTo, promotion;  // the latest of them
    uint32_t board;           // position after it
    char trainer[PVP_NICK_MAX + 1];
    uint32_t crc;
  };
#pragma pack(pop)
  static_assert(sizeof(Frame) <= PVP_MAX_PACKET, "chess frame");

  PvpLink &radio;
  State phase = Idle;
  bool opened = false;
  uint32_t local = 0, remote = 0;
  uint8_t mac[6] = {};
  char name[PVP_NICK_MAX + 1] = "", theirName[PVP_NICK_MAX + 1] = "";
  int16_t pet = 0, theirPet = 0;
  uint32_t started = 0, sent = 0, heard = 0, moved = 0;  // moved: when the last move was made or heard
  uint16_t plies = 0, seq = 0, seen = 0;
  chess::Move last;
  uint32_t board = 0;

  void note(const chess::Match &match, uint32_t now);
  void transmit(uint32_t now);
  Event receive(const PvpInPacket &p, uint32_t now, chess::Match &match);
  Event finish(State s);
};
