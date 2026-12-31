# Use build.sh, which fetches DPF and builds for Linux and Windows.
NAME = UniversalTuner
FILES_DSP = Plugin.cpp
SRC = $(CURDIR)/src
VPATH = $(SRC)
DPF_BUILD_DIR ?= build
DPF_TARGET_DIR ?= bin
include $(DPF_PATH)/Makefile.plugins.mk
BUILD_CXX_FLAGS += -O3 -I$(SRC)
ifneq ($(WINDOWS),true)
LINK_FLAGS += -static-libstdc++ -static-libgcc
endif
all: vst3 clap
