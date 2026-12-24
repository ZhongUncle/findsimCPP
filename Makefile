CXX      := clang++
CXXFLAGS := -std=c++17 -O3
ifndef WEBP_PREFIX
WEBP_PREFIX := $(shell brew --prefix webp 2>/dev/null)
endif
ifneq ($(strip $(WEBP_PREFIX)),)
CPPFLAGS += -I"$(WEBP_PREFIX)/include"
LDFLAGS  += -L"$(WEBP_PREFIX)/lib"
endif
WEBP_LIB ?= -lwebp
LDLIBS   := -framework Accelerate -framework CoreFoundation -framework CoreGraphics -framework ImageIO "$(WEBP_LIB)"
export TMPDIR := $(CURDIR)/tmp

findsim: main.cpp stb_image.h VERSION Makefile
	mkdir -p tmp
	$(CXX) -DFINDSIM_VERSION='"$(shell cat VERSION)"' $(CPPFLAGS) $(CXXFLAGS) main.cpp -o $@ $(LDFLAGS) $(LDLIBS)

clean:
	rm -f findsim

INSTALL_DIR ?= /Applications
ifeq ($(INSTALL_DIR),/Applications)
BINDIR ?= $(HOME)/Desktop/bin
else
BINDIR ?= $(INSTALL_DIR)/bin
endif
PART ?= patch
export BINDIR PART

.PHONY: clean install install-status bump
install install-status bump:
	@python3 -B release.py $@

.PHONY: test
test: findsim
	mkdir -p tmp
	python3 -B tests/test_cli.py -v
