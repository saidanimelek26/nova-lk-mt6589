LOCAL_DIR := $(GET_LOCAL_DIR)

OBJS += \
	$(LOCAL_DIR)/cfb_console.o

ifeq ($(MTK_NOVA_BOOT_MENU),yes)
OBJS += $(LOCAL_DIR)/mtk_cfb.o
endif
