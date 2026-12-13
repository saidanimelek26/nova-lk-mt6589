LOCAL_DIR := $(GET_LOCAL_DIR)

INCLUDES += -I$(LOCAL_DIR)/include

OBJS += \
	$(LOCAL_DIR)/bootimg.o \
	$(LOCAL_DIR)/bootimg_header.o \
	$(LOCAL_DIR)/bootconfig.o \
	$(LOCAL_DIR)/dtb.o \
	$(LOCAL_DIR)/dtbo.o \
	$(LOCAL_DIR)/avb.o \
	$(LOCAL_DIR)/gpt.o
