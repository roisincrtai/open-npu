# Device-only Linux client. No HDL compiler or simulator dependencies.
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
INCLUDES := -Idriver/linux/include -Idriver/linux/src/core
TORCH_DIR := pytorch/backend
INCLUDES += -Ioncc/src/core
RTL_SEARCH := -Wl,-rpath,'$$ORIGIN'
all: guest
include driver/linux/Makefile.inc
include pytorch/backend/Makefile.inc
