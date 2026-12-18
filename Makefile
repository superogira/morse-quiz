BUILD ?= build
PYTHON ?= python3
CROSS ?= arm-none-eabi-
HOST_CC ?= cc
VERSION := 1.0.0
CFILES := src/main.c src/morse.c
CFLAGS_ARM := -mcpu=cortex-m0plus -mthumb -Os -std=c11 -ffreestanding \
             -fno-builtin -fno-common -ffunction-sections -fdata-sections \
             -Wall -Wextra -Werror
CFLAGS_HOST := -O2 -std=c11 -Wall -Wextra -Werror

.PHONY: all test
all: $(BUILD)/MorseQuiz.app

$(BUILD):
	mkdir -p $@

$(BUILD)/MorseQuiz.elf: $(CFILES) src/morse.h src/app.ld sdk/app_api.h Makefile | $(BUILD)
	$(CROSS)gcc $(CFLAGS_ARM) -Isdk -fstack-usage -nostdlib -nostartfiles -T src/app.ld \
	    -Wl,--gc-sections,--build-id=none,--no-warn-rwx-segments,-Map=$(BUILD)/MorseQuiz.map \
	    $(CFILES) -lgcc -o $@

$(BUILD)/MorseQuiz.bin: $(BUILD)/MorseQuiz.elf
	$(CROSS)objcopy -O binary $< $@

$(BUILD)/MorseQuiz.app: $(BUILD)/MorseQuiz.bin sdk/pack_app.py sdk/app_api.h sdk/app_overlay.h Makefile
	$(PYTHON) -I sdk/pack_app.py $< $@ --name 'Morse Quiz' --ver $(VERSION) --api-min 3 --vma 0x20000280

$(BUILD)/host/app_api.h: sdk/app_api.h tests/host_sdk.py
	$(PYTHON) -I tests/host_sdk.py $< $@

$(BUILD)/test_morse: tests/test_morse.c src/morse.c src/morse.h $(BUILD)/host/app_api.h
	$(HOST_CC) $(CFLAGS_HOST) -Isrc -I$(BUILD)/host src/morse.c $< -o $@

$(BUILD)/test_ui: tests/test_ui.c $(CFILES) src/morse.h $(BUILD)/host/app_api.h
	$(HOST_CC) $(CFLAGS_HOST) -Isrc -I$(BUILD)/host $(CFILES) $< -o $@

test: $(BUILD)/MorseQuiz.app $(BUILD)/test_morse $(BUILD)/test_ui
	$(BUILD)/test_morse
	$(BUILD)/test_ui
	$(PYTHON) -I tests/check_app.py $(BUILD)/MorseQuiz.app $(BUILD)/MorseQuiz.bin
	$(CROSS)size -A $(BUILD)/MorseQuiz.elf
