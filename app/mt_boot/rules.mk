LOCAL_DIR := $(GET_LOCAL_DIR)

MT_BOOT_OBJ_DIR := $(BUILDDIR)/app/mt_boot

ifeq ($(CUSTOM_SEC_AUTH_SUPPORT), yes)
# Full security authentication needs the MediaTek cust_auth object.  Keep the
# path inside the standalone tree and fail clearly if a build enables it.
CUSTOM_AUTH_OBJ := custom/$(FULL_PROJECT)/security/fastboot/cust_auth.o
ifeq ($(wildcard $(CUSTOM_AUTH_OBJ)),)
$(error CUSTOM_SEC_AUTH_SUPPORT=yes requires $(CUSTOM_AUTH_OBJ))
endif
OBJS += $(CUSTOM_AUTH_OBJ)
endif	

OBJS += \
	$(LOCAL_DIR)/mt_boot.o \
	$(LOCAL_DIR)/modern_boot.o \
	$(LOCAL_DIR)/fastboot.o \
	$(LOCAL_DIR)/sys_commands.o\
	$(LOCAL_DIR)/download_commands.o\
	$(LOCAL_DIR)/sparse_state_machine.o\
	$(LOCAL_DIR)/sec_wrapper.o\
	$(LOCAL_DIR)/aee/aee.o \
	$(LOCAL_DIR)/aee/kdump_elf.o \
	$(LOCAL_DIR)/aee/kdump_card_dump.o \
	$(LOCAL_DIR)/aee/kdump_sd.o \
	$(LOCAL_DIR)/aee/kdump_null.o \
	$(LOCAL_DIR)/aee/kdump_zip.o \
	$(LOCAL_DIR)/aee/deflate.o \
	$(LOCAL_DIR)/aee/deftree.o \
	$(LOCAL_DIR)/aee/mrdump_sddev.o \
	$(LOCAL_DIR)/aee/reboot_record.o

ifeq ($(MTK_SECURITY_SW_SUPPORT), yes)
ifeq ($(MTK_SEC_FASTBOOT_UNLOCK_SUPPORT), yes)
	OBJS += $(LOCAL_DIR)/sec_unlock.o
endif	
endif

ifeq ($(MTK_MODERN_BOOT),yes)
DEFINES += MODERN_BOOT_SUPPORT
endif

ifeq ($(MTK_NOVA_BOOT_MENU),yes)
OBJS += $(LOCAL_DIR)/nova_menu.o
OBJS += $(LOCAL_DIR)/nova_touch.o
endif

ifeq ($(BUILD_SEC_LIB),yes)
AUTH_DIR  := $(LOCAL_DIR)/auth
SEC_DIR   := $(LOCAL_DIR)/sec
DEVINFO_DIR   := $(LOCAL_DIR)/devinfo
SEC_PLAT_DIR   := $(LOCAL_DIR)/platform
INCLUDES += -I$(AUTH_DIR)/inc -I$(SEC_DIR)/inc -I$(SEC_PLAT_DIR) -I$(DEVINFO_DIR)
AUTH_LOCAL_OBJS := $(patsubst $(AUTH_DIR)/%.c,$(AUTH_DIR)/%.o,$(wildcard $(AUTH_DIR)/*.c))
SEC_LOCAL_OBJS  := $(patsubst $(SEC_DIR)/%.c,$(SEC_DIR)/%.o,$(wildcard $(SEC_DIR)/*.c))
DEVINFO_LOCAL_OBJS  := $(patsubst $(DEVINFO_DIR)/%.c,$(DEVINFO_DIR)/%.o,$(wildcard $(DEVINFO_DIR)/*.c))
SEC_PLAT_LOCAL_OBJS  := $(patsubst $(SEC_PLAT_DIR)/%.c,$(SEC_PLAT_DIR)/%.o,$(wildcard $(SEC_PLAT_DIR)/*.c))
AUTH_OBJS := $(patsubst $(AUTH_DIR)/%.c,$(MT_BOOT_OBJ_DIR)/auth/%.o,$(wildcard $(AUTH_DIR)/*.c))
SEC_OBJS  := $(patsubst $(SEC_DIR)/%.c,$(MT_BOOT_OBJ_DIR)/sec/%.o,$(wildcard $(SEC_DIR)/*.c))
DEVINFO_OBJS  := $(patsubst $(DEVINFO_DIR)/%.c,$(MT_BOOT_OBJ_DIR)/devinfo/%.o,$(wildcard $(DEVINFO_DIR)/*.c))
SEC_PLAT_OBJS  := $(patsubst $(SEC_PLAT_DIR)/%.c,$(MT_BOOT_OBJ_DIR)/platform/%.o,$(wildcard $(SEC_PLAT_DIR)/*.c))
OBJS += $(AUTH_LOCAL_OBJS) $(SEC_LOCAL_OBJS) $(SEC_PLAT_LOCAL_OBJS) $(DEVINFO_LOCAL_OBJS)
endif

