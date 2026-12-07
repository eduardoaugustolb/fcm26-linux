CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra

GAME_SRC := src/csd.cpp src/data.cpp src/game.cpp src/season.cpp src/training.cpp src/market.cpp \
            src/vault.cpp src/staff.cpp src/match.cpp src/cups.cpp src/discipline.cpp src/youth.cpp \
            src/targets.cpp src/playerroles.cpp src/scouting.cpp src/awards.cpp \
            src/chemistry.cpp src/transferwindow.cpp src/sponsorship.cpp \
            src/localization.cpp \
            src/playerattrs.cpp \
            src/loans.cpp \
            src/media.cpp \
            src/competition.cpp \
            src/injuries.cpp \
            src/contracts.cpp \
            src/lineup.cpp \
            src/tactics.cpp \
            src/clubstaff.cpp \
            src/facilities.cpp \
            src/friendlies.cpp \
            src/inbox.cpp \
            src/matchprep.cpp \
            src/nationalteam.cpp \
            src/agents.cpp \
            src/fansupport.cpp \
            src/calendar.cpp \
            src/retraining.cpp \
            src/nationalcup.cpp \
            src/continentalcups.cpp \
            src/seasonhistory.cpp \
            src/audio.cpp \
            src/epr.cpp
SRC := $(GAME_SRC) src/main.cpp
HDR := src/csd.hpp src/data.hpp src/game.hpp src/season.hpp src/training.hpp src/market.hpp src/vault.hpp \
       src/staff.hpp src/match.hpp src/cups.hpp src/discipline.hpp src/youth.hpp src/targets.hpp \
       src/playerroles.hpp src/scouting.hpp src/awards.hpp \
       src/chemistry.hpp src/transferwindow.hpp src/sponsorship.hpp \
       src/localization.hpp \
       src/playerattrs.hpp \
       src/loans.hpp \
       src/media.hpp \
       src/competition.hpp \
       src/injuries.hpp \
       src/contracts.hpp \
       src/lineup.hpp \
       src/tactics.hpp \
       src/clubstaff.hpp \
       src/facilities.hpp \
       src/friendlies.hpp \
       src/inbox.hpp \
       src/matchprep.hpp \
       src/nationalteam.hpp \
       src/agents.hpp \
       src/fansupport.hpp \
       src/calendar.hpp \
       src/retraining.hpp \
       src/nationalcup.hpp \
       src/continentalcups.hpp \
       src/seasonhistory.hpp \
       src/audio.hpp \
       src/epr.hpp

SDL_CFLAGS := $(shell pkg-config --cflags sdl2 freetype2)
SDL_LIBS := $(shell pkg-config --libs sdl2 freetype2) -lSDL2_image

# Jogo de terminal (padrao)
fcm26: $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) $(SRC) -o $@

UI_SRC := src/ui/ui.cpp src/ui/screen_shell.cpp src/ui/screen_main.cpp src/ui/screen_squad.cpp \
          src/ui/screen_market.cpp src/ui/screen_vault.cpp src/ui/screen_cups.cpp \
          src/ui/screen_tactics.cpp src/ui/screen_training.cpp src/ui/screen_staff.cpp \
          src/ui/screen_calendar.cpp src/ui/screen_league.cpp src/ui/screen_settings.cpp \
          src/ui/screen_finance.cpp src/ui/screen_academy.cpp src/ui/screen_scouting.cpp \
          src/ui/screen_budgets.cpp src/ui/screen_player_detail.cpp src/ui/screen_pre_match.cpp \
          src/ui/screen_match_stats.cpp src/ui/screen_post_match.cpp \
          src/ui/screen_fixtures_results.cpp src/ui/screen_team.cpp src/ui/screen_messages.cpp \
          src/ui/screen_help.cpp src/ui/screen_options.cpp src/ui/screen_save_load.cpp \
          src/ui/screen_end_game.cpp src/ui/screen_transfer_offer.cpp src/ui/screen_transfer_room.cpp \
          src/ui/screen_half_time.cpp src/ui/screen_tutorial.cpp src/ui/screen_select_dataset.cpp \
          src/ui/screen_profile.cpp src/ui/screen_rewards.cpp src/ui/screen_settings_hub.cpp \
          src/ui/screen_start_game.cpp src/ui/screen_processing.cpp \
          src/ui/screen_login.cpp src/ui/screen_login_email.cpp src/ui/screen_create_account.cpp

# Jogo grafico (SDL2 + FreeType)
fcm26-sdl: $(GAME_SRC) src/sdl_main.cpp $(UI_SRC) $(HDR)
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) $(GAME_SRC) src/sdl_main.cpp $(UI_SRC) -o $@ $(SDL_LIBS)

WEB_CFLAGS := $(shell pkg-config --cflags gtk+-3.0 webkit2gtk-4.1)
WEB_LIBS := $(shell pkg-config --libs gtk+-3.0 webkit2gtk-4.1)

# Jogo com interface WebKit2GTK + Web UI (Bun)
fcm26-web: $(GAME_SRC) src/web_bridge.cpp src/web_main.cpp src/web_bridge.hpp $(HDR)
	$(CXX) $(CXXFLAGS) $(WEB_CFLAGS) $(GAME_SRC) src/web_bridge.cpp src/web_main.cpp -o $@ $(WEB_LIBS)

clean:
	rm -f fcm26 fcm26-sdl fcm26-web

# Pacote AppImage autocontido para x86_64.
appimage:
	./packaging/appimage/build-appimage.sh

build-from-xapk:
	python3 tools/build_from_xapk.py --xapk "$(XAPK)"

.PHONY: clean appimage build-from-xapk

check-fast:
	python3 tools/check_changes.py $(CHECK_ARGS)
	python3 tools/test_quality.py

responsive-check: fcm26-sdl
	python3 tools/responsive_ui.py

.quality/test-sdl-audio: tools/test_sdl_audio.cpp src/ui/ui.cpp src/ui/ui.hpp
	mkdir -p .quality
	$(CXX) $(CXXFLAGS) -UNDEBUG $(SDL_CFLAGS) tools/test_sdl_audio.cpp src/ui/ui.cpp -o $@ $(SDL_LIBS) -Wl,--wrap=SDL_QueueAudio,--wrap=SDL_CreateTextureFromSurface

check: fcm26 fcm26-sdl .quality/test-sdl-audio
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy .quality/test-sdl-audio .quality/check-audio.wav
	python3 tools/test_quality.py
	python3 tools/quality_smoke.py

.PHONY: check-fast check
