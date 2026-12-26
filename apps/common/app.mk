LIB_ROOT ?= /libstm32
REPO_ROOT ?= /project
MCU ?= h7b0

include $(LIB_ROOT)/mk/targets.mk

PREFIX  ?= arm-none-eabi-
CC      := $(PREFIX)gcc
CXX     := $(PREFIX)g++
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

LD_SCRIPT := $(REPO_ROOT)/apps/common/stm32h7b0_app.ld

BUILD_DIR := bin
OBJ_DIR   := bin

APP_NAME ?= firmware

LOCAL_SRCS := $(wildcard *.c *.cpp)
APP_SRCS   := $(REPO_ROOT)/apps/common/app_start.c
ALL_SRCS   := $(LOCAL_SRCS) $(APP_SRCS)

LD := $(if $(filter %.cpp,$(LOCAL_SRCS)),$(CXX),$(CC))

VPATH := $(sort $(dir $(ALL_SRCS)))
OBJS  := $(addprefix $(OBJ_DIR)/, $(addsuffix .o, $(basename $(notdir $(ALL_SRCS)))))

INC_DIRS := -I. -I$(REPO_ROOT)/apps/common -I$(REPO_ROOT)/loader \
            -I$(LIB_ROOT)/inc -I$(LIB_ROOT)/inc/cmsis \
            -I$(LIB_ROOT)/third_party/ff16/source

CFLAGS   := $(CPU_FLAGS) $(DEFINES) $(INC_DIRS) -O2 -g -Wall -ffunction-sections -fdata-sections
CXXFLAGS := $(CFLAGS) -fno-exceptions -fno-rtti -fno-use-cxa-atexit
LDFLAGS  := $(CPU_FLAGS) -T$(LD_SCRIPT) -Wl,--gc-sections -Wl,-Map=$(BUILD_DIR)/$(APP_NAME).map \
            --specs=nano.specs -nostartfiles

all: $(BUILD_DIR)/$(APP_NAME).7b0

$(OBJ_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -s -c $< -o $@

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -s -c $< -o $@

$(BUILD_DIR)/$(APP_NAME).elf: $(OBJS)
	$(LD) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD_DIR)/$(APP_NAME).bin: $(BUILD_DIR)/$(APP_NAME).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR)/$(APP_NAME).7b0: $(BUILD_DIR)/$(APP_NAME).bin
	cp $< $@

clean:
	rm -f bin/*.o bin/*.d bin/*.elf bin/*.bin bin/*.7b0 bin/*.map

.PHONY: all clean

.SILENT:
MAKEFLAGS += --no-print-directory
