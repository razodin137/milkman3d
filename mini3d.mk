# Include this from a story project's Makefile to link against mini3d.
# Override MINI3D_DIR if the engine checkout lives somewhere else.
MINI3D_DIR ?= ../2026-12-29-mini3d
MINI3D_CXXFLAGS := -I$(MINI3D_DIR)/include $(shell pkg-config --cflags cairo sdl3)
MINI3D_LIBS := $(MINI3D_DIR)/build/libmini3d.a $(shell pkg-config --libs cairo sdl3) -lpthread

$(MINI3D_DIR)/build/libmini3d.a:
	$(MAKE) -C $(MINI3D_DIR) build/libmini3d.a
