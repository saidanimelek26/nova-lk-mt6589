#
# LK project: ASUS MT6589 device (Fonepad 7 generation).
#
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := mediatek

# The custom LK layer was "out/lk" through a symlink in the MediaTek build.
# It is now a normal in-tree directory.
MODULES += app/mt_boot \
           custom/$(FULL_PROJECT)/lk \
           boot \
           lib/libfdt

DEBUG := 0

DEFINES += WITH_DEBUG_UART=1
