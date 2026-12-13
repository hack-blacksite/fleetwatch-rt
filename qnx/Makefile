# FleetWatch RT - QNX SDP recursive-make entry point.
#
# For developers working in a QNX Momentics workspace or a shell with the
# QNX SDP 8.0 environment sourced (qnxsdp-env.sh), this Makefile builds
# the project with the standard QNX recursive-make structure:
#
#     cd qnx && make            # builds for the default CPU variant
#     cd qnx && make CPU=x86_64 # 64-bit x86 target (QEMU)
#
# It is a thin wrapper: the real rules live in the top-level Makefile's
# `qnx` target so the project also builds from a plain qcc command line.
#
# Requires: QNX Software Development Platform (SDP) 8.0, available free
# for non-commercial use through QNX Everywhere
# (https://qnx.software/en/developers/get-started/qnx-everywhere).

CPU ?= aarch64le

.PHONY: all clean
all:
	$(MAKE) -C .. qnx QNX_ARCH=$(CPU)

clean:
	$(MAKE) -C .. clean
