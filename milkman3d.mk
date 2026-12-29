# Include this from a story project's Makefile to link against milkman3d.
# Override MILKMAN3D_DIR if the engine checkout lives somewhere else.
MILKMAN3D_DIR ?= ../2026-12-29-milkman3d
MILKMAN3D_CXXFLAGS := -I$(MILKMAN3D_DIR)/include $(shell pkg-config --cflags cairo sdl3)
MILKMAN3D_LIBS := $(MILKMAN3D_DIR)/build/libmilkman3d.a $(shell pkg-config --libs cairo sdl3) -lpthread

$(MILKMAN3D_DIR)/build/libmilkman3d.a:
	$(MAKE) -C $(MILKMAN3D_DIR) build/libmilkman3d.a
