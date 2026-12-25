#include "pokebox_transfer.h"

namespace pokebox_transfer {

namespace {
bool inTeamOrActive(uint32_t uid, void *ctx) {
  const PetTeam *team = static_cast<const PetTeam *>(ctx);
  return uid == team->activeUid() || team->hasUid(uid);
}
}  // namespace

uint16_t reconcile(const PetTeam &team, Pokebox &box) {
  return box.removeIf(inTeamOrActive, const_cast<PetTeam *>(&team));
}

void noteEastOwned(Pet &pet, const PetTeam &team, const Pokebox &box) {
  bool changed = false;
  auto note = [&](int16_t id, bool caught, bool shiny) {
    if (!eastPet(id)) return;
    for (DexMark mark : { caught ? DEX_CAUGHT : DEX_RAISED, DEX_SHINY }) {
      if ((mark == DEX_SHINY && !shiny) || pet.dexMarked(mark, id)) continue;
      pet.markDex(mark, id);
      changed = true;
    }
  };
  note(pet.speciesId, pet.caughtOrigin, pet.shiny);
  for (uint8_t i = 0; i < TEAM_SIZE; i++)
    if (team.occupied(i)) note(team.slot(i).speciesId, team.slot(i).flags & SLOT_FLAG_CAUGHT, team.slot(i).flags & SLOT_FLAG_SHINY);
  for (uint16_t i = 0; i < PBX_CAPACITY; i++)
    if (box.occupied(i)) note(box.at(i).speciesId, box.at(i).flags & SLOT_FLAG_CAUGHT, box.at(i).flags & SLOT_FLAG_SHINY);
  if (changed) pet.saveEastDex();
}

Result stow(PetTeam &team, Pokebox &box, uint8_t teamIndex, bool busy) {
  if (!team.occupied(teamIndex)) return TR_BAD_INDEX;
  if (busy) return TR_BUSY;
  if (!box.writable()) return TR_UNAVAILABLE;
  if (team.journalPending()) return TR_JOURNAL;
  reconcile(team, box);
  if (box.full()) return TR_BOX_FULL;
  PetSlot s = team.slot(teamIndex);
  if (box.add(s) < 0) return TR_WRITE_FAILED;
  if (team.clearSlot(teamIndex)) return TR_OK;
  // zrodlo zostalo: cofamy wstawienie, zeby nie bylo klona. Gdy cofniecie tez zawiedzie, dedup zrobi to przy starcie.
  return box.removeUid(s.uid) ? TR_WRITE_FAILED : TR_LEFT_COPY;
}

Result take(PetTeam &team, Pokebox &box, uint32_t uid, bool busy) {
  if (box.find(uid) < 0) return TR_BAD_INDEX;
  if (busy) return TR_BUSY;
  if (!box.writable()) return TR_UNAVAILABLE;
  if (team.journalPending()) return TR_JOURNAL;
  reconcile(team, box);
  int16_t at = box.find(uid);
  if (at < 0) return TR_BAD_INDEX;  // byl duplikatem druzyny: juz posprzatane
  int8_t free = team.firstFree();
  if (free < 0) return TR_TEAM_FULL;
  PetSlot s = box.at((uint16_t)at);
  if (!team.put((uint8_t)free, s)) return TR_WRITE_FAILED;
  if (box.removeUid(uid)) return TR_OK;
  return TR_LEFT_COPY;
}

Result release(const PetTeam &team, Pokebox &box, uint32_t uid) {
  if (box.find(uid) < 0) return TR_BAD_INDEX;
  if (!box.writable()) return TR_UNAVAILABLE;
  if (team.journalPending()) return TR_JOURNAL;  // ten stworek moze byc wlasnie wymieniany
  reconcile(team, box);
  int16_t at = box.find(uid);
  if (at < 0) return TR_BAD_INDEX;  // byl duplikatem druzyny: posprzatane
  if (box.at((uint16_t)at).flags & SLOT_FLAG_FAVORITE) return TR_FAVORITE;
  return box.removeUid(uid) ? TR_OK : TR_WRITE_FAILED;
}

Stored storeCaught(PetTeam &team, Pokebox &box, const PetSlot &fresh) {
  const int8_t free = team.firstFree();
  if (free >= 0 && team.put((uint8_t)free, fresh)) return STORED_TEAM;
  return box.add(fresh) >= 0 ? STORED_BOX : STORED_NONE;
}

bool dropCaught(PetTeam &team, Pokebox &box, uint32_t uid) {
  if (!uid) return false;
  for (uint8_t i = 0; i < TEAM_SIZE; i++)
    if (team.occupied(i) && team.slot(i).uid == uid) return team.clearSlot(i);
  return box.find(uid) >= 0 && box.removeUid(uid);
}

uint32_t freshUid(const PetTeam &team, const Pokebox &box) {
  uint32_t uid;
  do uid = Pet::makeUid();
  while (uid == team.activeUid() || team.hasUid(uid) || box.find(uid) >= 0);
  return uid;
}

}  // namespace pokebox_transfer
