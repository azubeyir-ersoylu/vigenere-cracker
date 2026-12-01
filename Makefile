# Vigenère şifreleme ve kırma aracı
#
#   make        -> programı derler (vigenere / vigenere.exe)
#   make test   -> birim testlerini derler ve çalıştırır
#   make clean  -> derleme çıktılarını siler
#
# Linux/macOS'ta "make", Windows'ta (MinGW) "mingw32-make" ile çalışır.
# Windows'ta make, PATH'te sh.exe varsa onu, yoksa cmd.exe'yi kabuk olarak
# kullanır; aşağıda ikisini de destekliyoruz.

# make'in yerleşik CC değeri "cc"dir ve MinGW'de bulunmaz; kullanıcı
# (komut satırı ya da ortam değişkeniyle) başka bir derleyici vermediyse gcc kullan.
ifeq ($(origin CC),default)
  CC := gcc
endif
CFLAGS ?= -std=c99 -Wall -Wextra -pedantic -O2
LDFLAGS ?=

SRC_DIR   := src
TEST_DIR  := tests
BUILD_DIR := build

ifeq ($(OS),Windows_NT)
  EXE := .exe
  # cmd.exe %OS% değişkenini açar, sh açmaz: böylece kabuğu tespit ederiz.
  ifeq ($(shell echo %OS%),Windows_NT)
    CMD_SHELL := 1
  endif
endif

TARGET      := vigenere$(EXE)
TEST_TARGET := $(BUILD_DIR)/test_runner$(EXE)

LIB_SRCS := $(SRC_DIR)/vigenere.c $(SRC_DIR)/cracker.c $(SRC_DIR)/io.c
LIB_OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(LIB_SRCS))
MAIN_OBJ := $(BUILD_DIR)/main.o
TEST_OBJ := $(BUILD_DIR)/test.o
HEADERS  := $(wildcard $(SRC_DIR)/*.h)

ifdef CMD_SHELL
  native   = $(subst /,\,$1)
  MKDIR_P  = if not exist $(call native,$1) mkdir $(call native,$1)
  RM_DIR   = if exist $(call native,$1) rmdir /S /Q $(call native,$1)
  RM_FILE  = if exist $(call native,$1) del /Q $(call native,$1)
else
  native   = $1
  MKDIR_P  = mkdir -p $1
  RM_DIR   = rm -rf $1
  RM_FILE  = rm -f $1
endif

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(MAIN_OBJ) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(TEST_OBJ): $(TEST_DIR)/test.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(SRC_DIR) -c -o $@ $<

$(TEST_TARGET): $(TEST_OBJ) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR):
	$(call MKDIR_P,$(BUILD_DIR))

test: $(TEST_TARGET)
	$(call native,./$(TEST_TARGET))

clean:
	$(call RM_DIR,$(BUILD_DIR))
	$(call RM_FILE,$(TARGET))
