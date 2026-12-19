# HyperHEN v0.9.6 C++20 Subsystems Makefile (PS5 Payload SDK)
# Supports FW 6.00 - 13.60 (All PS5 Revisions: CFI-10xx to CFI-70xx Pro)

PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
LLAMA_DIR       ?= ../../third_party/llama.cpp

CC  := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
CXX := $(PS5_PAYLOAD_SDK)/bin/prospero-clang++
AR  := $(PS5_PAYLOAD_SDK)/bin/prospero-llvm-ar

CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -fno-exceptions -fno-rtti \
            -I./include -I./include/third_party \
            -I$(LLAMA_DIR)/include -I$(LLAMA_DIR)/ggml/include \
            -DHYPERHEN_VERSION=\"0.9.6\" -DHYPERHEN_KERNEL_HV_ENABLED=1

LDFLAGS  := -L$(LLAMA_DIR)/build/src -L$(LLAMA_DIR)/build/ggml/src \
            -lllama -lggml -lggml-base -lggml-cpu \
            -lSceAudioOut -lScePad -lSceUserService -lpthread

SRCS := src/hyperhen_bridge.cpp \
        src/hyperhen_subsystems.cpp

OBJS   := $(SRCS:.cpp=.o)
TARGET := libhyperhen_cpp.a

all: $(TARGET)

$(TARGET): $(OBJS)
	$(AR) rcs $@ $^
	@echo "[HyperHEN v0.9.6] Build succeeded (FW 6.00-13.60 Kernel+HV) -> $(TARGET)"

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:

	rm -f $(OBJS) $(TARGET)