#pragma once
#include "pet_team.h"
#include "pokebox.h"

// Przenoszenie osobnikow miedzy druzyna (NVS) a Pokeboksem (flash). Zawsze najpierw zapis w miejscu
// docelowym, potem kasowanie zrodla: zanik zasilania w srodku zostawia duplikat, nigdy strate.
// Duplikat usuwa reconcile() przy starcie (druzyna i aktywny sa zrodlem prawdy).
namespace pokebox_transfer {

enum Result : uint8_t {
  TR_OK,
  TR_BAD_INDEX,      // pusta kulka / brak rekordu o tym uid
  TR_UNAVAILABLE,    // Pokebox zablokowany (CORRUPT/FOREIGN/NEWER/NOPART)
  TR_BOX_FULL,
  TR_TEAM_FULL,
  TR_JOURNAL,        // niedokonczona wymiana w druzynie
  TR_BUSY,           // trwa wymiana z innym graczem (trade) albo zajety UI: slot druzyny nie moze sie zmienic
  TR_WRITE_FAILED,   // zapis nie wyszedl, nic sie nie zmienilo
  TR_FAVORITE,       // ulubiony: najpierw trzeba zdjac serce
  TR_LEFT_COPY,      // stworek jest w miejscu docelowym, ale zrodlo nie dalo sie skasowac (duplikat do startu)
};

// busy: wywolujacy zglasza trwajacy trade (exchangeGame.active()/pending()) i inne blokady slotow druzyny.
// Wszystkie trzy najpierw usuwaja z Pokeboksu duplikaty druzyny/aktywnego (jednym zapisem, tylko gdy sa).
Result stow(PetTeam &team, Pokebox &box, uint8_t teamIndex, bool busy);  // druzyna -> Pokebox
Result take(PetTeam &team, Pokebox &box, uint32_t uid, bool busy);       // Pokebox -> pierwsza wolna kulka
Result release(const PetTeam &team, Pokebox &box, uint32_t uid);         // zwolnienie z Pokeboksu, bez nagrody

enum Stored : uint8_t { STORED_NONE, STORED_TEAM, STORED_BOX };
// Swiezo zlapany stworek: wolna kulka, a gdy jej brak albo zapis zawiedzie, Pokebox.
// STORED_NONE = nic nie zapisano, mozna ponowic.
Stored storeCaught(PetTeam &team, Pokebox &box, const PetSlot &fresh);
// Gracz wybral sam wpis: usuwa osobnika zapisanego przy zlapaniu. false = zostal tam, gdzie byl.
bool dropCaught(PetTeam &team, Pokebox &box, uint32_t uid);
uint32_t freshUid(const PetTeam &team, const Pokebox &box);  // uid nieuzywany przez zadnego osobnika

// Po petTeam.begin(): usuwa z Pokeboksu osobniki, ktore sa tez aktywne lub w druzynie. Zwraca liczbe.
uint16_t reconcile(const PetTeam &team, Pokebox &box);

// East Blue trafilo do Pokedexu pozniej niz do gry: wpisuje postacie, ktore gracz juz ma. Zapisuje tylko przy zmianie.
void noteEastOwned(Pet &pet, const PetTeam &team, const Pokebox &box);

}  // namespace pokebox_transfer
