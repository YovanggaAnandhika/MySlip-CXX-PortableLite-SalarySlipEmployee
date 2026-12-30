ifeq ($(OS),Windows_NT)
SHELL := C:/Program Files/Git/bin/bash.exe
endif

CMAKE ?= cmake
APP_TARGET := $(shell python3 -c "import json; print(json.load(open('app.config.json'))['appTarget'])" 2>/dev/null || sed -n 's/.*"appTarget"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' app.config.json)

ifeq ($(OS),Windows_NT)
PLATFORM := windows
ARCH ?= $(if $(findstring ARM64,$(PROCESSOR_ARCHITECTURE)),arm64,amd64)
ifneq ($(strip $(VCPKG_INSTALLATION_ROOT)),)
PRESET ?= $(if $(filter arm64,$(ARCH)),windows-arm64,windows-x64)
else
PRESET ?= windows-ucrt64
endif
BUILD_DIR := .build/windows
ifeq ($(PRESET),windows-ucrt64)
export PATH := C:\msys64\ucrt64\bin;$(PATH)
APP_BIN := $(BUILD_DIR)/$(APP_TARGET).exe
else
APP_BIN := $(BUILD_DIR)/Release/$(APP_TARGET).exe
endif
JOBS ?= 4
else
UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)
PLATFORM := $(if $(filter Darwin,$(UNAME_S)),macos,linux)
ARCH := $(if $(filter arm64 aarch64,$(UNAME_M)),arm64,amd64)
PRESET ?= $(if $(filter macos,$(PLATFORM)),macos-release,linux-release)
BUILD_DIR := .build/$(PLATFORM)
APP_BUNDLE := $(BUILD_DIR)/$(APP_TARGET).app
APP_BIN := $(if $(filter macos,$(PLATFORM)),$(APP_BUNDLE)/Contents/MacOS/$(APP_TARGET),$(BUILD_DIR)/$(APP_TARGET))
JOBS ?= $(shell n=$$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4); j=$$((n / 2)); [ $$j -lt 2 ] && j=2; echo $$j)
endif

.PHONY: all configure build run dev test smoke dist installer clean

all: build

configure:
	@$(CMAKE) --preset $(PRESET)

build:
	@if [ ! -f "$(BUILD_DIR)/CMakeCache.txt" ]; then "$(MAKE)" configure; fi
	@$(CMAKE) --build --preset $(PRESET) -j$(JOBS)

run: build
ifeq ($(OS),Windows_NT)
	@-taskkill //F //IM "$(APP_TARGET).exe" >/dev/null 2>&1 || true
	@"$(APP_BIN)" >/dev/null 2>&1 &
else ifeq ($(PLATFORM),macos)
	@-pkill -f "$(APP_BIN)" >/dev/null 2>&1 || true
	@open $(APP_BUNDLE)
else
	@"$(APP_BIN)" >/dev/null 2>&1 &
endif

dev: run

test: build
	@QT_QPA_PLATFORM=offscreen ctest --test-dir $(BUILD_DIR) -j$(JOBS) --output-on-failure

smoke: build
	@QT_QPA_PLATFORM=offscreen "$(APP_BIN)" >/dev/null 2>&1 & \
	PID=$$!; sleep 3; kill -TERM $$PID 2>/dev/null || true; wait $$PID; RC=$$?; \
	if [ $$RC -ne 0 ] && [ $$RC -ne 143 ]; then \
		echo "Smoke test failed with exit code $$RC"; exit 1; \
	fi; \
	echo "[SMOKE] $(APP_TARGET) OK (rc=$$RC)"

dist: build
ifeq ($(OS),Windows_NT)
	@"$(SHELL)" scripts/package-windows.sh
else ifeq ($(PLATFORM),macos)
	@bash scripts/package-macos.sh
else
	@echo "dist target is not configured for $(PLATFORM)"
endif

installer: dist

clean:
	@rm -rf .build dist
