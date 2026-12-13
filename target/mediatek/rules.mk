LOCAL_DIR := $(GET_LOCAL_DIR)

# Project-level target headers from the in-tree custom layer.
INCLUDES += -Icustom/$(FULL_PROJECT)/lk/include

PLATFORM := mediatek

MODULES += \
        dev/keys \
    lib/ptable

# Was "include out/lk/rules_platform.mk" (a symlink into the MediaTek
# custom-out tree).  The file is now part of the standalone tree.
include custom/$(FULL_PROJECT)/lk/rules_platform.mk
