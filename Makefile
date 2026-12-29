CXX ?= g++
CXXFLAGS ?= -std=c++20 -O3 -march=native -pthread -Wall -Wextra -Wno-unused-parameter
CAIRO_CFLAGS := $(shell pkg-config --cflags cairo)
CAIRO_LIBS := $(shell pkg-config --libs cairo)
SDL3_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL3_LIBS := $(shell pkg-config --libs sdl3)
INCLUDES := -Iinclude
LIB := build/libmilkman3d.a
LIB_SRCS := src/renderer.cpp src/overlay.cpp src/audio.cpp src/viewer.cpp src/app.cpp
LIB_OBJS := $(patsubst src/%.cpp,build/obj/%.o,$(LIB_SRCS))
HEADERS := $(wildcard include/milkman3d/*.hpp)

.PHONY: all check example template test clean demo

all: $(LIB)

check: test example template

$(LIB): $(LIB_OBJS)
	@mkdir -p build
	ar rcs $@ $^

build/obj/%.o: src/%.cpp $(HEADERS)
	@mkdir -p build/obj
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CAIRO_CFLAGS) $(SDL3_CFLAGS) -c $< -o $@

build/test_engine: tests/test_engine.cpp $(LIB) $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CAIRO_CFLAGS) $(SDL3_CFLAGS) -o $@ tests/test_engine.cpp $(LIB) $(CAIRO_LIBS) $(SDL3_LIBS) -lpthread

test: build/test_engine
	./build/test_engine

example: $(LIB)
	$(MAKE) -C examples/hello_scene

template: $(LIB)
	$(MAKE) -C templates/story

demo: example
	$(MAKE) -C examples/hello_scene video

clean:
	rm -rf build
	$(MAKE) -C examples/hello_scene clean
	$(MAKE) -C templates/story clean
