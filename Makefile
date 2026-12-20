SDK      ?= 6.8
PLATFORM ?= B300
SDKDIR   := ../pb-libinkview/sdk/$(SDK)/$(PLATFORM)
SHIMDIR  := ../pb-libinkview/examples/shim
ZIG      ?= python3 -m ziglang
TARGET   ?= arm-linux-gnueabi.2.23
CC       := $(ZIG) cc -target $(TARGET)

CFLAGS   ?= -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations
CFLAGS   += -fsigned-char -std=gnu11 -D_GNU_SOURCE -DPB_SDK_VERSION=608
CPPFLAGS += -I$(SHIMDIR) -I$(SDKDIR)/include
LDLIBS   += $(SDKDIR)/lib/libinkview.so

OUT := PBToolkit.app
SRCS := $(sort $(wildcard src/*.c))

all: $(OUT)

$(OUT): $(SRCS) src/app.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

clean:
	rm -f $(OUT)

.PHONY: all clean
