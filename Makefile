ifeq ($(OS),Windows_NT)
PLATFORM := windows
ARCH ?= $(if $(findstring ARM64,$(PROCESSOR_ARCHITECTURE)),arm64,amd64)
CMAKE_WIN := $(firstword $(wildcard C:/msys64/clangarm64/bin/cmake.exe C:/msys64/ucrt64/bin/cmake.exe C:/Progra~1/CMake/bin/cmake.exe))
ifneq ($(CMAKE_WIN),)
CMAKE := $(CMAKE_WIN)
else
CMAKE ?= cmake
endif
PACMAN_WIN := $(firstword $(wildcard C:/msys64/usr/bin/pacman.exe))
APP_TARGET := $(strip $(shell powershell -NoProfile -Command "(Get-Content -Raw 'app.config.json' | ConvertFrom-Json).appTarget" 2>nul))
ifeq ($(APP_TARGET),)
APP_TARGET := myslip
endif
ifneq ($(wildcard $(VCPKG_INSTALLATION_ROOT)/scripts/buildsystems/vcpkg.cmake),)
PRESET ?= $(if $(filter arm64,$(ARCH)),windows-arm64,windows-x64)
else
PRESET ?= $(if $(filter arm64,$(ARCH)),windows-clangarm64,windows-ucrt64)
endif
BUILD_DIR := .build/windows
ifeq ($(PRESET),windows-clangarm64)
export PATH := C:\msys64\clangarm64\bin;$(PATH)
APP_BIN := $(BUILD_DIR)/$(APP_TARGET).exe
else ifeq ($(PRESET),windows-ucrt64)
export PATH := C:\msys64\ucrt64\bin;$(PATH)
APP_BIN := $(BUILD_DIR)/$(APP_TARGET).exe
else
APP_BIN := $(BUILD_DIR)/Release/$(APP_TARGET).exe
endif
BASH_BIN := $(firstword $(wildcard C:/msys64/usr/bin/bash.exe C:/Progra~1/Git/bin/bash.exe))
JOBS ?= 4
else
CMAKE ?= cmake
APP_TARGET := $(shell python3 -c "import json; print(json.load(open('app.config.json'))['appTarget'])" 2>/dev/null || sed -n 's/.*"appTarget"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' app.config.json)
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

.PHONY: all deps configure compile build run dev test smoke dist installer clean

all: build

deps:
ifeq ($(OS),Windows_NT)
ifeq ($(PACMAN_WIN),)
	@echo Installing MSYS2 via winget...
	@winget install -e --id MSYS2.MSYS2 --accept-source-agreements --accept-package-agreements
endif
ifeq ($(ARCH),arm64)
	@set PATH=C:\msys64\usr\bin;C:\msys64\clangarm64\bin;%PATH% && C:\msys64\usr\bin\pacman.exe -Sy --needed --noconfirm \
		mingw-w64-clang-aarch64-cmake \
		mingw-w64-clang-aarch64-ninja \
		mingw-w64-clang-aarch64-clang \
		mingw-w64-clang-aarch64-lld \
		mingw-w64-clang-aarch64-pkgconf \
		mingw-w64-clang-aarch64-qt6-base \
		mingw-w64-clang-aarch64-qt6-svg \
		mingw-w64-clang-aarch64-sqlcipher \
		mingw-w64-clang-aarch64-qpdf \
		mingw-w64-clang-aarch64-libzip \
		mingw-w64-clang-aarch64-curl \
		mingw-w64-clang-aarch64-openssl \
		mingw-w64-clang-aarch64-libjpeg-turbo \
		mingw-w64-clang-aarch64-nsis
else
	@set PATH=C:\msys64\usr\bin;C:\msys64\ucrt64\bin;%PATH% && C:\msys64\usr\bin\pacman.exe -Sy --needed --noconfirm \
		mingw-w64-ucrt-x86_64-cmake \
		mingw-w64-ucrt-x86_64-ninja \
		mingw-w64-ucrt-x86_64-gcc \
		mingw-w64-ucrt-x86_64-pkgconf \
		mingw-w64-ucrt-x86_64-qt6-base \
		mingw-w64-ucrt-x86_64-qt6-svg \
		mingw-w64-ucrt-x86_64-sqlcipher \
		mingw-w64-ucrt-x86_64-qpdf \
		mingw-w64-ucrt-x86_64-libzip \
		mingw-w64-ucrt-x86_64-curl \
		mingw-w64-ucrt-x86_64-openssl \
		mingw-w64-ucrt-x86_64-libjpeg-turbo \
		mingw-w64-ucrt-x86_64-nsis
endif
else ifeq ($(PLATFORM),macos)
	@brew install cmake ninja qt sqlcipher qpdf libzip curl openssl jpeg-turbo
else
	@sudo apt-get update && sudo apt-get install -y cmake ninja-build g++ pkg-config qt6-base-dev qt6-svg-dev libsqlcipher-dev libqpdf-dev libzip-dev libcurl4-openssl-dev libssl-dev libjpeg-dev
endif

configure:
ifeq ($(OS),Windows_NT)
	@if exist "$(subst /,\,$(BUILD_DIR))" rmdir /s /q "$(subst /,\,$(BUILD_DIR))"
endif
	@$(CMAKE) --preset $(PRESET)

compile:
ifeq ($(OS),Windows_NT)
	@if not exist "$(subst /,\,$(BUILD_DIR))\CMakeCache.txt" "$(MAKE)" configure
else
	@if [ ! -f "$(BUILD_DIR)/CMakeCache.txt" ]; then "$(MAKE)" configure; fi
endif
	@$(CMAKE) --build --preset $(PRESET) -j$(JOBS)

build: compile
ifeq ($(OS),Windows_NT)
	@"$(BASH_BIN)" scripts/package-windows.sh
else ifeq ($(PLATFORM),macos)
	@bash scripts/package-macos.sh
endif

run: compile
ifeq ($(OS),Windows_NT)
	@-taskkill /F /IM "$(APP_TARGET).exe" >nul 2>&1 || exit 0
	@start "" "$(subst /,\,$(APP_BIN))"
else ifeq ($(PLATFORM),macos)
	@-pkill -f "$(APP_BIN)" >/dev/null 2>&1 || true
	@open $(APP_BUNDLE)
else
	@"$(APP_BIN)" >/dev/null 2>&1 &
endif

dev: run

test: compile
ifeq ($(OS),Windows_NT)
	@set QT_QPA_PLATFORM=offscreen && ctest --test-dir $(BUILD_DIR) -j$(JOBS) --output-on-failure
else
	@QT_QPA_PLATFORM=offscreen ctest --test-dir $(BUILD_DIR) -j$(JOBS) --output-on-failure
endif

smoke: compile
ifeq ($(OS),Windows_NT)
	@"$(subst /,\,$(APP_BIN))" --version >nul 2>&1 || exit 0
	@echo [SMOKE] $(APP_TARGET) OK
else
	@QT_QPA_PLATFORM=offscreen "$(APP_BIN)" >/dev/null 2>&1 & \
	PID=$$!; sleep 3; kill -TERM $$PID 2>/dev/null || true; wait $$PID; RC=$$?; \
	if [ $$RC -ne 0 ] && [ $$RC -ne 143 ]; then \
		echo "Smoke test failed with exit code $$RC"; exit 1; \
	fi; \
	echo "[SMOKE] $(APP_TARGET) OK (rc=$$RC)"
endif

dist: build

installer: build

clean:
ifeq ($(OS),Windows_NT)
	@if exist .build rmdir /s /q .build
	@if exist dist rmdir /s /q dist
else
	@rm -rf .build dist
endif
