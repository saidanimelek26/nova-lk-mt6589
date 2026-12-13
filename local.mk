# Local standalone build configuration.
#
# Everything the original Android/MediaTek environment used to supply is now
# defined inside this tree.  Override any value on the make command line.

PROJECT              := asus
FULL_PROJECT         := asus
MTK_PROJECT          := asus
MTK_PLATFORM         := MT6589
TARGET_BUILD_VARIANT := userdebug

# Android EABI GCC.  Point this at any compatible arm-linux-androideabi-
# or arm-none-eabi- toolchain.
TOOLCHAIN_PREFIX ?= arm-linux-androideabi-

# Keep all build output inside the project.
BOOTLOADER_OUT ?= $(CURDIR)/build

# MT6589 LK in this tree is a single-image, non-TrustZone bootloader.
ENABLE_TRUSTZONE := 0

# Build logo.bin as part of the default target (after replacing the i386
# host tools with portable implementations).
LK_BUILD_LOGO ?= 1

# Build the NOVA boot menu and its GT911 touch driver.
MTK_NOVA_BOOT_MENU := yes
