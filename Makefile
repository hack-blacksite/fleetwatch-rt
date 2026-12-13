# FleetWatch RT - top-level Makefile
#
# Host build (Linux, POSIX backend) - used for development and tests:
#     make            # build fleetwatchd, vehicle, fwstat
#     make test       # unit tests + integration test
#
# QNX 8.0 build (native backend) - requires the QNX SDP 8.0 (qcc) from
# QNX Everywhere on the PATH; see qnx/Makefile for the recursive-make
# variant used inside Momentics / a QNX workspace:
#     make qnx                # aarch64le + x86_64 targets
#     make qnx QNX_ARCH=aarch64le
#
# FleetWatch RT - HACK-BLACKSITE / GlobalTrackExpress

CC      ?= gcc
CFLAGS  ?= -O2 -g -Wall -Wextra -std=c11
CPPFLAGS += -Iinclude
LDLIBS  += -lrt -lpthread

BUILD   := build/host
DAEMON  := $(BUILD)/fleetwatchd
VEHICLE := $(BUILD)/vehicle
FWSTAT  := $(BUILD)/fwstat

COMMON_SRC := src/fw_rules.c
HOST_IPC   := src/fw_ipc_posix.c

.PHONY: all clean test check qnx

all: $(DAEMON) $(VEHICLE) $(FWSTAT)

$(BUILD):
	mkdir -p $(BUILD)

$(DAEMON): src/fleetwatchd.c $(COMMON_SRC) $(HOST_IPC) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ src/fleetwatchd.c $(COMMON_SRC) $(HOST_IPC) $(LDLIBS)

$(VEHICLE): src/vehicle.c $(HOST_IPC) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ src/vehicle.c $(HOST_IPC) $(LDLIBS)

$(FWSTAT): src/fwstat.c $(HOST_IPC) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ src/fwstat.c $(HOST_IPC) $(LDLIBS)

test: all
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $(BUILD)/test_rules tests/test_rules.c $(COMMON_SRC)
	./$(BUILD)/test_rules
	python3 tests/run_integration.py --bindir $(BUILD)

# Professional gate: warnings are errors + ASan/UBSan over the full battery.
check:
	$(MAKE) clean
	$(MAKE) test CC=gcc CFLAGS="-O1 -g -Wall -Wextra -Wpedantic -Werror -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer"
	$(MAKE) clean
	$(MAKE) all

# --- QNX 8.0 (SDP) ------------------------------------------------------
# qcc compiles the SAME application sources, swapping the transport to
# the native message-passing backend and adding the resource manager.
QNX_ARCH ?= aarch64le
QNX_BUILD := build/qnx-$(QNX_ARCH)
QNX_CC    := qcc -Vgcc_nto$(QNX_ARCH)
QNX_SRC   := src/fw_rules.c src/fw_ipc_qnx.c src/fw_resmgr_qnx.c

qnx:
	mkdir -p $(QNX_BUILD)
	$(QNX_CC) $(CPPFLAGS) -O2 -Wall -std=c11 -D_QNX_SOURCE -o $(QNX_BUILD)/fleetwatchd \
	    src/fleetwatchd.c $(QNX_SRC)
	$(QNX_CC) $(CPPFLAGS) -O2 -Wall -std=c11 -D_QNX_SOURCE -o $(QNX_BUILD)/vehicle \
	    src/vehicle.c src/fw_ipc_qnx.c
	$(QNX_CC) $(CPPFLAGS) -O2 -Wall -std=c11 -D_QNX_SOURCE -o $(QNX_BUILD)/fwstat \
	    src/fwstat.c src/fw_ipc_qnx.c

clean:
	rm -rf build
