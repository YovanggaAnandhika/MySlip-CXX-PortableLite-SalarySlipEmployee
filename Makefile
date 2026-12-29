# ==============================================================================
# SALARYREPORT Desktop Makefile
# Mengelola seluruh proses build, testing, run, dan clean untuk aplikasi desktop
# C++20 / Qt 6 dengan deteksi OS & arsitektur otomatis (mengikuti pola Akuntaris).
# ==============================================================================

ifeq ($(OS),Windows_NT)
ifneq ($(MSYSTEM),)
SHELL := /bin/bash
PLATFORM := windows
ARCH := $(if $(findstring ARM64,$(MSYSTEM_CARCH)$(PROCESSOR_ARCHITECTURE)),arm64,amd64)
WIN_GENERATOR := -G Ninja
else
PLATFORM := windows
ARCH := $(if $(findstring ARM64,$(PROCESSOR_ARCHITECTURE)),arm64,amd64)
WIN_GENERATOR :=
endif
JOBS ?= 2
BUILD_DIR := .build/windows
APP_TARGET := salaryreport
APP_BIN := $(BUILD_DIR)/$(APP_TARGET).exe
else
UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)
ARCH := $(if $(filter arm64 aarch64,$(UNAME_M)),arm64,amd64)
JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
ifeq ($(UNAME_S),Darwin)
PLATFORM := macos
BUILD_DIR := .build/macos
APP_TARGET := salaryreport
APP_BIN := $(BUILD_DIR)/$(APP_TARGET).app/Contents/MacOS/$(APP_TARGET)
else
PLATFORM := linux
BUILD_DIR := .build/linux
APP_TARGET := salaryreport
APP_BIN := $(BUILD_DIR)/$(APP_TARGET)
endif
endif

CMAKE ?= cmake
WIN_GENERATOR ?= -G Ninja
QT_PREFIX_PATH ?=

.PHONY: deps configure configure-debug build build-debug test run clean help

# ------------------------------------------------------------------------------
# deps
# Menampilkan atau menginstall dependensi build untuk platform saat ini.
# ------------------------------------------------------------------------------
deps:
ifeq ($(PLATFORM),macos)
	@echo "Pastikan terpasang via Homebrew: brew install cmake ninja qt sqlcipher qpdf openssl@3 curl"
else ifeq ($(PLATFORM),linux)
	@echo "Pastikan terpasang via apt: sudo apt-get install -y build-essential cmake ninja-build qt6-base-dev libsqlcipher-dev libqpdf-dev libssl-dev libcurl4-openssl-dev"
else
	@echo "Pastikan Qt6, CMake, Ninja, SQLCipher, qpdf, OpenSSL, dan libcurl tersedia di toolchain."
endif

# ------------------------------------------------------------------------------
# configure
# Menjalankan konfigurasi CMake Release (db default di folder ./database/ project root).
# ------------------------------------------------------------------------------
configure:
	@$(CMAKE) -S . -B $(BUILD_DIR) -G Ninja -DCMAKE_BUILD_TYPE=Release \
		$(if $(QT_PREFIX_PATH),-DCMAKE_PREFIX_PATH="$(QT_PREFIX_PATH)",)

# ------------------------------------------------------------------------------
# configure-debug
# Menjalankan konfigurasi CMake Debug (db default di AppDataLocation).
# ------------------------------------------------------------------------------
configure-debug:
	@$(CMAKE) -S . -B $(BUILD_DIR)-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
		$(if $(QT_PREFIX_PATH),-DCMAKE_PREFIX_PATH="$(QT_PREFIX_PATH)",)

# ------------------------------------------------------------------------------
# build
# Mengkonfigurasi (jika belum ada cache) dan mengkompilasi aplikasi Release.
# ------------------------------------------------------------------------------
build:
	@if [ ! -f "$(BUILD_DIR)/CMakeCache.txt" ]; then $(MAKE) configure; fi
	@$(CMAKE) --build $(BUILD_DIR) -j $(JOBS)

# ------------------------------------------------------------------------------
# build-debug
# Mengkompilasi aplikasi mode Debug.
# ------------------------------------------------------------------------------
build-debug:
	@if [ ! -f "$(BUILD_DIR)-debug/CMakeCache.txt" ]; then $(MAKE) configure-debug; fi
	@$(CMAKE) --build $(BUILD_DIR)-debug -j $(JOBS)

# ------------------------------------------------------------------------------
# test
# Menjalankan unit & integration test CTest pada build Release.
# ------------------------------------------------------------------------------
test: build
	@ctest --test-dir $(BUILD_DIR) --output-on-failure

# ------------------------------------------------------------------------------
# run
# Mengkompilasi (jika perlu) dan menjalankan aplikasi SALARYREPORT.
# ------------------------------------------------------------------------------
run: build
ifeq ($(PLATFORM),macos)
	@open "$(BUILD_DIR)/$(APP_TARGET).app"
else
	@"$(APP_BIN)"
endif

# ------------------------------------------------------------------------------
# clean
# Menghapus direktori hasil build (.build dan build).
# ------------------------------------------------------------------------------
clean:
	@rm -rf .build build

# ------------------------------------------------------------------------------
# help
# Menampilkan daftar perintah yang tersedia.
# ------------------------------------------------------------------------------
help:
	@echo "SALARYREPORT Makefile Targets:"
	@echo "  make deps            - Cek dependensi build (Qt6, SQLCipher, qpdf, OpenSSL, curl)"
	@echo "  make configure       - Konfigurasi CMake Release (DB di ./database/)"
	@echo "  make configure-debug - Konfigurasi CMake Debug (DB di AppDataLocation)"
	@echo "  make build           - Build Release"
	@echo "  make build-debug     - Build Debug"
	@echo "  make test            - Jalankan CTest"
	@echo "  make run             - Build dan jalankan aplikasi"
	@echo "  make clean           - Hapus folder build"
