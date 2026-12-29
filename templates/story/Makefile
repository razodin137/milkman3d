.DEFAULT_GOAL := all
CXX ?= g++
CXXFLAGS ?= -std=c++20 -O3 -march=native -pthread -Wall -Wextra -Wno-unused-parameter
MILKMAN3D_DIR ?= ../..
include $(MILKMAN3D_DIR)/milkman3d.mk
CXXFLAGS += $(MILKMAN3D_CXXFLAGS)
BIN := build/story
AUDIO_BIN := build/soundtrack
AUDIO_WAV := build/soundtrack.wav

.PHONY: all video still play audio clean

all: $(BIN) $(AUDIO_WAV)

$(BIN): src/main.cpp src/scene.cpp src/overlay.cpp src/scene.hpp src/overlay.hpp $(MILKMAN3D_DIR)/build/libmilkman3d.a
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp src/scene.cpp src/overlay.cpp $(MILKMAN3D_LIBS)

$(AUDIO_BIN): src/audio.cpp $(MILKMAN3D_DIR)/build/libmilkman3d.a
	@mkdir -p build
	$(CXX) -std=c++20 -O2 -Wall -Wextra $(MILKMAN3D_CXXFLAGS) -o $@ src/audio.cpp $(MILKMAN3D_LIBS)

$(AUDIO_WAV): $(AUDIO_BIN)
	$(AUDIO_BIN) $@

audio: $(AUDIO_WAV)

video: $(BIN) $(AUDIO_WAV)
	$(BIN) --video story.mp4 --audio $(AUDIO_WAV) --fps 30 --width 1280 --height 720 --ss 1

play: $(BIN) $(AUDIO_WAV)
	$(BIN) --play --audio $(AUDIO_WAV)

still: $(BIN)
	@test -n "$(T)" -a -n "$(OUT)" || (echo "usage: make still T=2.0 OUT=build/still.png" && exit 2)
	$(BIN) --still $(T) $(OUT)

clean:
	rm -rf build
