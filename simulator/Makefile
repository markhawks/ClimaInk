# SPDX-License-Identifier: GPL-3.0-or-later
# ClimaInk display simulator for Linux. See README.md.
#
#   make live   window, needs SDL3
#   make test   tests without a window and without SDL, as in the CI

FIRMWARE := ../platformio
LIBDEPS  ?= $(firstword $(wildcard $(FIRMWARE)/.pio/libdeps/*))
CORE     ?= $(HOME)/.platformio/packages/framework-arduinoespressif32/cores/esp32
PYTHON   ?= python3
SCENARIO ?= normal

ifeq ($(wildcard $(CORE)/WString.cpp),)
  $(error Arduino core not found in $(CORE): build the firmware with PlatformIO first)
endif
ifeq ($(wildcard $(LIBDEPS)/GxEPD2),)
  $(error Libraries not found: build the firmware with PlatformIO first)
endif

ASSETS := $(FIRMWARE)/lib/esp32-weather-epd-assets
AQI    := $(FIRMWARE)/lib/pollutant-concentration-to-aqi

# Real sources, compiled without changes. Links avoid spaces in the paths.
FIRMWARE_SRC := renderer display_utils api_response locale _strftime conversions config \
                weather open_meteo
CORE_SRC     := WString Print Stream
CLIMAINK := build/climaink_data.o build/climaink/air_quality.o build/climaink/dashboard.o build/climaink/graphics.o \
            build/climaink/texts_en_GB.o
OBJ := $(FIRMWARE_SRC:%=build/fw_%.o) $(CORE_SRC:%=build/core_%.o) \
       build/stdlib_noniso.o build/aqi.o build/Adafruit_GFX.o \
       build/GxEPD2_EPD.o build/GxEPD2_750_GDEY075T7.o \
       $(CLIMAINK) build/screens.o build/scenario.o build/uc8179.o build/arduino_host.o
VIEWER := build/viewer.o
PROGRAMS := build/main.o build/test_viewer.o build/test_dashboard.o build/test_firmware.o build/test_weather.o build/live.o build/ui_text.o

# build/include comes first: its secrets.h hides the private one.
# char is unsigned on ESP32: fonts and accented letters depend on it.
CPPFLAGS := -Ibuild/include -Iinclude -Isrc -I$(FIRMWARE)/include -I$(FIRMWARE)/headless -I$(ASSETS) \
            -I$(AQI) -I$(CORE) -Ibuild/gfx -Ibuild/libs/GxEPD2/src \
            -Ibuild/libs/ArduinoJson/src \
            -DARDUINO=10812 -DESP32 -DARDUINO_ARCH_ESP32 -DBOARD_CLIMAINK_S3 \
            -include include/Arduino.h -MMD -MP
FLAGS     = -O1 -g -funsigned-char $(EXTRA)
CXXFLAGS  = $(FLAGS) -std=gnu++17
CFLAGS    = $(FLAGS)

# make test SANITIZE=1: memory and undefined behavior checks. Use after make clean.
# It needs the libasan and libubsan libraries.
ifdef SANITIZE
  override EXTRA += -fsanitize=address,undefined -fno-sanitize-recover=all \
           -fno-omit-frame-pointer -D_GLIBCXX_SANITIZE_VECTOR=1 -D_GLIBCXX_ASSERTIONS
endif

.PHONY: all run live test test-live update clean
all: build/climaink-sim build/weather/ready

# One scenario: make run SCENARIO=frost
run: all
	mkdir -p out
	./build/climaink-sim scenarios/$(SCENARIO).json build/weather out
	mkdir -p out/climaink
	./build/climaink-sim --climaink scenarios/$(SCENARIO).json build/weather out/climaink

# The window: make live, or make live SCENARIO=frost
live: build/climaink-live build/weather/ready
	./build/climaink-live --scenario $(SCENARIO)

test: all build/climaink-viewer-test build/climaink-dashboard-test \
      build/climaink-firmware-test build/climaink-weather-test
	$(PYTHON) run_tests.py
	./build/climaink-viewer-test .
	./build/climaink-dashboard-test .
	./build/climaink-firmware-test .
	./build/climaink-weather-test .

# The window with real SDL events, without a screen.
test-live: all build/climaink-live
	$(PYTHON) test_live.py

# Replaces the approved images: look at them before a commit.
update: all
	$(PYTHON) run_tests.py --update

build/weather/ready: scenarios/make_weather.py
	mkdir -p build/weather
	$(PYTHON) $< build/weather
	touch $@

build/climaink-sim: build/main.o $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng -o $@

build/ready: Makefile
	mkdir -p build/include build/climaink
	ln -sfn $(abspath $(LIBDEPS)) build/libs
	ln -sfn "$(abspath $(LIBDEPS))/Adafruit GFX Library/src" build/gfx
	printf '%s\n' '// Generated public values: the private secrets.h is never read.' \
	  '#pragma once' '#define SECRET_CITY "ClimaInk Demo"' \
	  '#define SECRET_LAT "0"' '#define SECRET_LON "0"' > build/include/secrets.h
	touch $@

build/climaink-viewer-test: build/test_viewer.o $(VIEWER) $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng -o $@

build/climaink-dashboard-test: build/test_dashboard.o $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng -o $@

build/climaink-firmware-test: build/test_firmware.o $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng -o $@

build/climaink-weather-test: build/test_weather.o $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng -o $@

build/climaink-live: build/live.o build/ui_text.o $(VIEWER) $(OBJ)
	$(CXX) $(FLAGS) $^ -lpng $$(pkg-config --libs sdl3) -o $@

build/live.o: src/live.cpp
	@pkg-config --exists 'sdl3 >= 3.4' || { \
	  echo "SDL 3.4 or later not found: on Fedora install SDL3-devel"; exit 1; }
	$(CXX) $(CPPFLAGS) $$(pkg-config --cflags sdl3) $(CXXFLAGS) -Wall -c $< -o $@

$(OBJ) $(VIEWER) $(PROGRAMS): build/ready

build/fw_%.o: $(FIRMWARE)/src/%.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
# These functions run on the board together with a TLS connection, with a stack of 8 KB.
# Not with the memory checks, which make the local data much larger.
ifndef SANITIZE
build/fw_weather.o build/fw_open_meteo.o: override EXTRA += -Werror=frame-larger-than=4096
endif
build/core_%.o: $(CORE)/%.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/stdlib_noniso.o: $(CORE)/stdlib_noniso.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/aqi.o: $(AQI)/aqi.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/Adafruit_GFX.o: build/ready
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c build/gfx/Adafruit_GFX.cpp -o $@
build/GxEPD2_EPD.o: build/ready
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c build/libs/GxEPD2/src/GxEPD2_EPD.cpp -o $@
build/GxEPD2_750_GDEY075T7.o: build/ready
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c build/libs/GxEPD2/src/gdey/GxEPD2_750_GDEY075T7.cpp -o $@
build/%.o: src/%.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Wall -c $< -o $@

clean:
	rm -rf build out

-include $(OBJ:.o=.d) $(VIEWER:.o=.d) $(PROGRAMS:.o=.d)
