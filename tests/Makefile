FIRMWARE_DIRS := $(sort $(dir $(wildcard ../firmware/*/*.h)))
vpath %.cpp $(FIRMWARE_DIRS)
vpath %.h $(FIRMWARE_DIRS)
vpath %.def $(FIRMWARE_DIRS)
CXX ?= c++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -Istubs $(addprefix -I,$(FIRMWARE_DIRS))

PET_TEST_OBJS = build/pet_tests.o build/pet.o build/species_chirp.o build/thumb_format.o build/audio_stub.o build/trainer.o
BATTLE_TEST_OBJS = build/battle_tests.o build/battle.o build/battle_moves.o

.PHONY: test web-test clean

test: build/pet_tests build/battle_tests build/i18n_tests build/trainer_tests build/power_status_tests build/accessory_tests web-test
	./build/pet_tests
	./build/battle_tests
	./build/i18n_tests
	./build/trainer_tests
	./build/power_status_tests
	./build/accessory_tests

web-test:
	node web_serial_tests.mjs
	node --test update_page_test.mjs

build:
	mkdir -p build

build/pet_tests: $(PET_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PET_TEST_OBJS) -o $@

build/pet_tests.o: pet_tests.cpp pet.h trainer.h dex.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pet.o: pet.cpp pet.h trainer.h dex.h audio.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/species_chirp.o: species_chirp.cpp species_chirp.h dex.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/thumb_format.o: thumb_format.cpp thumb_format.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/audio_stub.o: audio_stub.cpp audio.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/battle_tests: $(BATTLE_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(BATTLE_TEST_OBJS) -o $@

build/battle_tests.o: battle_tests.cpp battle.h regions.h dex.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/battle.o: battle.cpp battle.h battle_moves.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/battle_moves.o: battle_moves.cpp battle_moves.h battle.h dex.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

I18N_TEST_OBJS = build/i18n_tests.o build/i18n.o build/pvp_strings.o

build/i18n_tests: $(I18N_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(I18N_TEST_OBJS) -o $@

build/i18n_tests.o: i18n_tests.cpp i18n.h pet.h pvp_strings.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/i18n.o: i18n.cpp i18n.h dex.h pet.h trainer.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf build

build/accessory_tests: accessory_tests.cpp accessory.h | build
	$(CXX) $(CXXFLAGS) accessory_tests.cpp -o $@

TRAINER_TEST_OBJS = build/trainer_tests.o build/trainer.o

build/trainer_tests: $(TRAINER_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(TRAINER_TEST_OBJS) -o $@

build/trainer_tests.o: trainer_tests.cpp trainer.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/trainer.o: trainer.cpp trainer.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

# --- PvP protocol tests ---
PVP_TEST_OBJS = build/pvp_tests.o build/pvp_packet.o build/pvp_peers.o build/pvp_reliable.o build/pvp_session.o build/pvp_session_handshake.o build/pvp_session_battle.o
PVP_HEADERS = pvp_config.h pvp_packet.h pvp_session.h pvp_event.h pvp_peers.h pvp_reliable.h pvp_ring.h pvp_seq_window.h pvp_state.h pvp_out_packet.h pvp_peer_info.h pvp_time.h battle.h

pvp-test: build/pvp_tests
	./build/pvp_tests

build/pvp_tests: $(PVP_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_TEST_OBJS) -o $@

build/pvp_tests.o: pvp_tests.cpp pvp_test_harness.h $(PVP_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_%.o: pvp_%.cpp $(PVP_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: pvp-test
test: pvp-test

# PvP battle engine tests: own object dir (no clash with generic build/pvp_%.o rules),
# built with UBSan so out-of-range reads and signed overflow fail the run.
PVP_BATTLE_SANITIZE ?= -fsanitize=undefined -fno-sanitize-recover=undefined
PVP_BATTLE_TEST_OBJS = build/pvpbat/pvp_battle_tests.o build/pvpbat/pvp_battle.o build/pvpbat/battle.o build/pvpbat/battle_moves.o

.PHONY: pvp-battle-test

pvp-battle-test: build/pvp_battle_engine_tests
	./build/pvp_battle_engine_tests

build/pvpbat:
	mkdir -p build/pvpbat

build/pvp_battle_engine_tests: $(PVP_BATTLE_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) $(PVP_BATTLE_TEST_OBJS) -o $@

build/pvpbat/pvp_battle_tests.o: pvp_battle_tests.cpp pvp_battle.h pvp_config.h trainer.h battle_core.h battle.h | build/pvpbat
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) -c $< -o $@

build/pvpbat/pvp_battle.o: pvp_battle.cpp pvp_battle.h pvp_config.h battle_core.h battle.h | build/pvpbat
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) -c $< -o $@

build/pvpbat/battle.o: battle.cpp battle_core.h battle.h battle_moves.h | build/pvpbat
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) -c $< -o $@

build/pvpbat/battle_moves.o: battle_moves.cpp battle_moves.h battle.h dex.h | build/pvpbat
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) -c $< -o $@

test: pvp-battle-test
build/battle.o: battle_core.h

# PvP radio-callback boundary filter (pure header + serializer for real packets)
PVP_IN_PACKET_OBJS = build/pvpin/pvp_in_packet_tests.o build/pvpin/pvp_packet.o

.PHONY: pvp-in-packet-test

pvp-in-packet-test: build/pvp_in_packet_tests
	./build/pvp_in_packet_tests

build/pvpin:
	mkdir -p build/pvpin

build/pvp_in_packet_tests: $(PVP_IN_PACKET_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_IN_PACKET_OBJS) -o $@

build/pvpin/pvp_in_packet_tests.o: pvp_in_packet_tests.cpp pvp_test_harness.h pvp_in_packet.h $(PVP_HEADERS) | build/pvpin
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvpin/pvp_packet.o: pvp_packet.cpp $(PVP_HEADERS) | build/pvpin
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: pvp-in-packet-test

# --- PvP T4.1 core: validator, match, badges, pump, app (host tests, no radio, no UI) ---
PVP_CORE_HEADERS = pvp_in_packet.h pvp_link.h pvp_profile.h pvp_ledger.h pvp_validator.h pvp_match.h pvp_pump.h pvp_app.h pvp_ui_model.h pvp_badges.h pvp_versions.h pvp_battle.h battle_core.h $(PVP_HEADERS) trainer.h dex.h

# extra prerequisites only; the recipe still comes from the build/pvp_%.o pattern rule
build/pvp_validator.o build/pvp_match.o build/pvp_pump.o build/pvp_app.o build/pvp_app_events.o build/pvp_badges.o build/pvp_battle.o: $(PVP_CORE_HEADERS)

# pet.cpp now uses the badge ring; its tests also cover the validator <-> Pet::calcStat contract
PET_TEST_OBJS += build/pvp_badges.o build/pvp_validator.o build/pvp_battle.o build/pvp_packet.o build/battle.o build/battle_moves.o
build/pet_tests: build/pvp_badges.o build/pvp_validator.o build/pvp_battle.o build/pvp_packet.o build/battle.o build/battle_moves.o
build/pet_tests.o build/pet.o: pvp_badges.h pvp_validator.h

PVP_VALIDATOR_TEST_OBJS = build/pvp_validator_tests.o build/pvp_validator.o build/pvp_battle.o build/pvp_packet.o build/battle.o build/battle_moves.o
PVP_MATCH_TEST_OBJS = build/pvp_match_tests.o build/pvp_match.o build/pvp_battle.o build/pvp_packet.o build/battle.o build/battle_moves.o
PVP_BADGES_TEST_OBJS = build/pvp_badges_tests.o build/pvp_badges.o
PVP_APP_TEST_OBJS = build/pvp_app_tests.o build/pvp_app.o build/pvp_app_events.o build/pvp_pump.o build/pvp_match.o build/pvp_validator.o build/pvp_badges.o build/pvp_battle.o build/pvp_packet.o build/pvp_peers.o build/pvp_reliable.o build/pvp_session.o build/pvp_session_handshake.o build/pvp_session_battle.o build/battle.o build/battle_moves.o

.PHONY: pvp-core-test pvp-validator-test pvp-match-test pvp-badges-test pvp-app-test

pvp-core-test: pvp-validator-test pvp-match-test pvp-badges-test pvp-app-test

pvp-validator-test: build/pvp_validator_tests
	./build/pvp_validator_tests

pvp-match-test: build/pvp_match_tests
	./build/pvp_match_tests

pvp-badges-test: build/pvp_badges_tests
	./build/pvp_badges_tests

pvp-app-test: build/pvp_app_tests
	./build/pvp_app_tests

build/pvp_validator_tests: $(PVP_VALIDATOR_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_VALIDATOR_TEST_OBJS) -o $@

build/pvp_match_tests: $(PVP_MATCH_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_MATCH_TEST_OBJS) -o $@

build/pvp_badges_tests: $(PVP_BADGES_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_BADGES_TEST_OBJS) -o $@

build/pvp_app_tests: $(PVP_APP_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_APP_TEST_OBJS) -o $@

build/pvp_validator_tests.o: pvp_validator_tests.cpp pvp_test_harness.h $(PVP_CORE_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_match_tests.o: pvp_match_tests.cpp pvp_test_harness.h $(PVP_CORE_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_badges_tests.o: pvp_badges_tests.cpp pvp_test_harness.h $(PVP_CORE_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_app_tests.o: pvp_app_tests.cpp pvp_app_fakes.h pvp_test_harness.h $(PVP_CORE_HEADERS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: pvp-core-test

# T4.1 review fixes: headers split out of pvp_pump.h / pvp_validator.h / pvp_profile.h
build/pvp_validator.o build/pvp_match.o build/pvp_pump.o build/pvp_app.o build/pvp_app_events.o build/pvp_badges.o build/pvp_validator_tests.o build/pvp_match_tests.o build/pvp_badges_tests.o build/pvp_app_tests.o: pvp_event_sink.h pvp_stat_range.h pvp_deny_reason.h

# --- PvP strings (X-macro) and round-screen text helpers (T4.2 UI) ---
build/pvp_strings.o: pvp_strings.cpp pvp_strings.h pvp_strings.def i18n.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

PVP_UI_TEXT_TEST_OBJS = build/pvp_ui_text_tests.o build/pvp_ui_text.o

.PHONY: pvp-ui-text-test

pvp-ui-text-test: build/pvp_ui_text_tests
	./build/pvp_ui_text_tests

build/pvp_ui_text_tests: $(PVP_UI_TEXT_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_UI_TEXT_TEST_OBJS) -o $@

build/pvp_ui_text_tests.o: pvp_ui_text_tests.cpp pvp_ui_text.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_ui_text.o: pvp_ui_text.cpp pvp_ui_text.h pvp_ui_theme.h species.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: pvp-ui-text-test

build/power_status_tests: power_status_tests.cpp power_status.h display_idle.h stubs/Arduino.h | build
	$(CXX) $(CXXFLAGS) power_status_tests.cpp -o $@

# --- Indeks widocznych gatunkow Pokedexu (filtry, krainy, strony) ---
.PHONY: dex-index-test
test: dex-index-test

dex-index-test: build/dex_index_tests
	./build/dex_index_tests

build/dex_index_tests: dex_index_tests.cpp dex_index.h regions.h dex.h | build
	$(CXX) $(CXXFLAGS) dex_index_tests.cpp -o $@

# --- PvP battle screen rules (T4.3 UI): round log text, clock, thresholds ---
PVP_UI_BATTLE_TEST_OBJS = build/pvp_ui_battle_logic_tests.o build/pvp_ui_battle_logic.o build/i18n.o build/pvp_strings.o build/battle.o build/battle_moves.o

.PHONY: pvp-ui-battle-test

pvp-ui-battle-test: build/pvp_ui_battle_logic_tests
	./build/pvp_ui_battle_logic_tests

build/pvp_ui_battle_logic_tests: $(PVP_UI_BATTLE_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PVP_UI_BATTLE_TEST_OBJS) -o $@

build/pvp_ui_battle_logic_tests.o: pvp_ui_battle_logic_tests.cpp pvp_ui_battle_logic.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pvp_ui_battle_logic.o: pvp_ui_battle_logic.cpp pvp_ui_battle_logic.h pvp_battle.h battle_core.h pvp_strings.h i18n.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: pvp-ui-battle-test

# --- Druzyna pokeboli (PetTeam): snapshot/restore, wymiana z dziennikiem, zanik zasilania ---
PET_TEAM_TEST_OBJS = build/pokebox.o build/trade.o build/pet_team_tests.o build/pet_team.o $(filter-out build/pet_tests.o,$(PET_TEST_OBJS))

.PHONY: pet-team-test

pet-team-test: build/pet_team_tests
	./build/pet_team_tests

build/pet_team_tests: $(PET_TEAM_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PET_TEAM_TEST_OBJS) -o $@

build/pet_team_tests.o: pet_team_tests.cpp pet.h pet_slot.h pet_team.h stubs/Preferences.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pet_team.o: pet_team.cpp pet_team.h pet_slot.h pet.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pet.o: pet_slot.h

test: pet-team-test

.PHONY: pocket-test
test: pocket-test
pocket-test: build/pocket_tests
	./build/pocket_tests

build/pocket_tests: pocket_tests.cpp pocket_ui.h pocket_font.h pocket_layout.h accessory.h build/battle.o build/battle_moves.o build/i18n.o | build
	$(CXX) $(CXXFLAGS) pocket_tests.cpp build/battle.o build/battle_moves.o build/i18n.o -o $@

build/pet.o build/pet_tests.o: catch_ring.h hat_id.h
build/pet_team.o build/pet_team_tests.o build/accessory_tests: hat_id.h
build/pocket_tests: hat_id.h wardrobe.h catch_screen.h catch_ring.h
build/pocket_tests: ball_picker.h
build/pocket_tests: pocket_pages.h species.h

build/trade.o: trade.cpp trade.h pet_team.h pvp_config.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@
build/pet_team_tests.o: trade.h pvp_config.h

# --- Pokebox (400 osobnikow w surowym flash A/B), transfer z druzyna, awarie zasilania ---
POKEBOX_TEST_OBJS = build/pokebox_tests.o build/pokebox.o build/pokebox_transfer.o build/pokebox_view.o build/pet_team.o build/trade.o $(filter-out build/pet_tests.o,$(PET_TEST_OBJS))

.PHONY: pokebox-test
test: pokebox-test

pokebox-test: build/pokebox_tests
	./build/pokebox_tests

build/pokebox_tests: $(POKEBOX_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(POKEBOX_TEST_OBJS) -o $@

build/pokebox_view.o: pokebox_view.cpp pokebox_view.h pokebox.h pet_slot.h regions.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pokebox_tests.o: pokebox_view.h hold_confirm.h pet.h
build/pokebox_tests.o: pokebox_tests.cpp pokebox.h pokebox_flash.h pokebox_transfer.h pet_team.h pet_slot.h stubs/FakeFlash.h stubs/Preferences.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pokebox.o: pokebox.cpp pokebox.h pokebox_flash.h pet_slot.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/pokebox_transfer.o: pokebox_transfer.cpp pokebox_transfer.h pokebox.h pet_team.h pet.h pet_slot.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

# --- Pelna kopia zapisu TBK5: tabela kluczy, budowa i walidacja obrazu ---
BACKUP_TEST_OBJS = build/backup_tests.o build/backup_image.o build/backup_codec.o $(filter-out build/pokebox_tests.o,$(POKEBOX_TEST_OBJS))

.PHONY: backup-test
test: backup-test

backup-test: build/backup_tests
	./build/backup_tests

build/backup_tests: $(BACKUP_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(BACKUP_TEST_OBJS) -o $@

build/backup_tests.o: backup_tests.cpp backup_image.h backup_keys.h pokebox.h pet_team.h pet.h pet_slot.h stubs/FakeFlash.h stubs/Preferences.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/backup_image.o: backup_image.cpp backup_codec.h backup_image.h backup_keys.h pokebox.h pet_team.h pet.h pet_slot.h stubs/Preferences.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/backup_codec.o: backup_codec.cpp backup_codec.h backup_image.h backup_keys.h pokebox.h pet_team.h pet.h pet_slot.h stubs/Preferences.h | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

# --- Przywracanie kopii: poczekalnia flash, dziennik i protokol USB ---
BACKUP_RESTORE_OBJS = build/backup_restore_tests.o build/backup_restore.o build/backup_store.o build/backup_usb.o $(filter-out build/backup_tests.o,$(BACKUP_TEST_OBJS))
BACKUP_RESTORE_DEPS = backup_restore.h backup_store.h backup_usb.h backup_codec.h backup_image.h backup_keys.h pokebox.h pokebox_flash.h pet_team.h pet.h pet_slot.h stubs/FakeFlash.h stubs/Preferences.h

.PHONY: backup-restore-test
test: backup-restore-test

backup-restore-test: build/backup_restore_tests
	./build/backup_restore_tests

build/backup_restore_tests: $(BACKUP_RESTORE_OBJS)
	$(CXX) $(CXXFLAGS) $(BACKUP_RESTORE_OBJS) -o $@

build/backup_restore_tests.o: backup_restore_tests.cpp $(BACKUP_RESTORE_DEPS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/backup_restore.o build/backup_store.o build/backup_usb.o: build/%.o: %.cpp $(BACKUP_RESTORE_DEPS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

# --- Automatyczne kopie na microSD ---
BACKUP_CARD_OBJS = build/backup_card_tests.o build/backup_card.o $(filter-out build/backup_restore_tests.o,$(BACKUP_RESTORE_OBJS))

.PHONY: backup-card-test
test: backup-card-test

backup-card-test: build/backup_card_tests
	./build/backup_card_tests

build/backup_card_tests: $(BACKUP_CARD_OBJS)
	$(CXX) $(CXXFLAGS) $(BACKUP_CARD_OBJS) -o $@

build/backup_card_tests.o: backup_card_tests.cpp backup_card.h $(BACKUP_RESTORE_DEPS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/backup_card.o: backup_card.cpp backup_card.h $(BACKUP_RESTORE_DEPS) | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

# --- Przygoda (krainy, inkubator, liga, cele) oraz wspolna gra przez radio ---
WORLD_BASE_OBJS = build/adventure.o build/encounter.o $(filter-out build/pokebox_tests.o,$(POKEBOX_TEST_OBJS))
WORLD_TEST_OBJS = build/world_tests.o build/i18n.o $(WORLD_BASE_OBJS)
PARTY_TEST_OBJS = build/party_tests.o build/party.o build/raid.o $(WORLD_BASE_OBJS)
WORLD_HEADERS = adventure.h encounter.h league.h companion_id.h party.h raid.h trade.h pokebox.h pokebox_transfer.h pet_team.h pet.h pet_slot.h battle.h pvp_link.h stubs/FakeFlash.h stubs/Preferences.h

.PHONY: world-test party-test
test: world-test party-test

world-test: build/world_tests
	./build/world_tests

party-test: build/party_tests
	./build/party_tests

build/world_tests: $(WORLD_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(WORLD_TEST_OBJS) -o $@

build/party_tests: $(PARTY_TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(PARTY_TEST_OBJS) -o $@

build/world_tests.o: adventure_ui.h pocket_ui.h wardrobe.h world_text.h ball_picker.h pocket_pages.h
build/pet.o: companion_id.h
build/pocket_tests: world_text.h companion_id.h
build/world_tests.o build/party_tests.o: build/%.o: %.cpp $(WORLD_HEADERS) | build
	$(CXX) $(CXXFLAGS) -O1 -c $< -o $@

build/adventure.o build/encounter.o build/party.o build/raid.o: build/%.o: %.cpp $(WORLD_HEADERS) | build
	$(CXX) $(CXXFLAGS) -O1 -c $< -o $@

.PHONY: east-blue-test
test: east-blue-test
east-blue-test: build/east_blue_tests
	./build/east_blue_tests
	python3 east_companions_test.py
build/east_blue_tests: east_blue_tests.cpp east_blue_start.h ball_picker.h regions.h east_blue.h east_blue_ui.h east_blue_assets.h build/battle.o build/battle_moves.o build/i18n.o | build
	$(CXX) $(CXXFLAGS) $< build/battle.o build/battle_moves.o build/i18n.o -o $@

.PHONY: training-test
test: training-test
training-test: build/training_tests
	./build/training_tests

build/training_tests: training_tests.cpp training_round.h training_ui.h pocket_ui.h ball_picker.h world_text.h clean_spots.h type_quiz.h build/battle.o build/battle_moves.o build/i18n.o | build
	$(CXX) $(CXXFLAGS) training_tests.cpp build/battle.o build/battle_moves.o build/i18n.o -o $@

build/training_tests build/chess_ui_tests: obstacle_course.h training_props.h boat_ui.h pocket_pages.h pocket_layout.h clean_spots.h type_quiz.h
build/pet.o build/pet_tests.o: snacks.h
build/pocket_tests: snacks.h snack_menu.h touch_input.h pocket_pages.h

# --- Chess: rules, engine and game flow. Optimised, because it plays whole games ---
CHESS_OBJS = $(addprefix build/chess_,position.o moves.o eval.o search.o match.o)
CHESS_HEADERS = chess_position.h chess_steps.h chess_moves.h chess_eval.h chess_search.h chess_match.h

.PHONY: chess-test
test: chess-test
chess-test: build/chess_tests
	./build/chess_tests

build/chess_tests: build/chess_tests.o $(CHESS_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

.PHONY: chess-ui-test
test: chess-ui-test
chess-ui-test: build/chess_ui_tests
	./build/chess_ui_tests

build/chess_ui_tests: chess_ui_tests.cpp chess_game.h chess_ui.h chess_pieces.h training_ui.h training_round.h pocket_ui.h pocket_pages.h world_text.h $(CHESS_HEADERS) $(CHESS_OBJS) build/i18n.o | build
	$(CXX) $(CXXFLAGS) -O2 chess_ui_tests.cpp $(CHESS_OBJS) build/i18n.o -o $@

build/chess_tests.o $(CHESS_OBJS): build/%.o: %.cpp $(CHESS_HEADERS) | build
	$(CXX) $(CXXFLAGS) -O2 -c $< -o $@

# Every object that sees Pet must follow its layout, or a changed class crashes at random.
build/trade.o build/pokebox.o build/pokebox_transfer.o build/pokebox_view.o build/pokebox_tests.o build/adventure.o build/encounter.o build/party.o build/raid.o: pet.h pet_slot.h

# --- Chess between two boards ---
.PHONY: chess-link-test
test: chess-link-test
chess-link-test: build/chess_link_tests
	./build/chess_link_tests

build/chess_link_tests: chess_link_tests.cpp chess_link.cpp chess_link.h chess_table.h chess_game.h chess_ui.h chess_pieces.h training_ui.h pocket_ui.h pocket_pages.h world_text.h pet_slot.h pvp_link.h $(CHESS_HEADERS) $(CHESS_OBJS) build/i18n.o | build
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) -O2 chess_link_tests.cpp $(filter %/chess_link.cpp,$^) $(CHESS_OBJS) build/i18n.o -o $@

# --- Blows shown in every battle: timeline and clip drawing ---
.PHONY: battle-anim-test
test: battle-anim-test
battle-anim-test: build/battle_anim_tests
	./build/battle_anim_tests

build/battle_anim_tests: battle_anim_tests.cpp battle_anim.h pet_motion.h pocket_ui.h accessory.h build/battle.o build/battle_moves.o build/i18n.o | build
	$(CXX) $(CXXFLAGS) $(PVP_BATTLE_SANITIZE) battle_anim_tests.cpp build/battle.o build/battle_moves.o build/i18n.o -o $@
