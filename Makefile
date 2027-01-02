SDK ?= .
SDK ?= ../../jp/include
HAJIMU ?= $(firstword $(wildcard ../../jp/nihongo ../../../jp/nihongo ./nihongo ./nihongo.exe) ../../jp/nihongo)
PYTHON ?= python3
CXXFLAGS ?= -O2 -Wall -std=c++17
ifeq ($(OS),Windows_NT)
CXXFLAGS += -static-libgcc -static-libstdc++ -D_WIN32_WINNT=0x0A00
postgres_FLAGS = -lpq
else
postgres_FLAGS = -I$(shell pg_config --includedir) -L$(shell pg_config --libdir) -lpq
endif
sqlite_FLAGS = -lsqlite3
serial_FLAGS = -D_DARWIN_C_SOURCE -D_DEFAULT_SOURCE
image_FLAGS = $(shell pkg-config --cflags --libs MagickWand pangocairo)
pdf_FLAGS = $(shell pkg-config --cflags --libs cairo)
ARCHIVE_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/libarchive /usr/local/opt/libarchive))
zip_FLAGS = $(if $(ARCHIVE_PREFIX),-I$(ARCHIVE_PREFIX)/include -L$(ARCHIVE_PREFIX)/lib) -larchive
browser_FLAGS = $(shell pkg-config --cflags --libs json-c libcurl)
python_FLAGS = $(shell python3-config --embed --cflags --ldflags)
PACKAGES := $(patsubst %/plugin.cpp,%,$(wildcard */plugin.cpp))
.PHONY: all test
all: $(addprefix hajimu_,$(addsuffix .hjp,$(PACKAGES)))
test: all
	$(PYTHON) stress.py image "$(HAJIMU)"
	$(PYTHON) tests/regression.py "$(HAJIMU)"
	$(PYTHON) tests/rgba_region.py "$(HAJIMU)"
	$(PYTHON) tests/dpi.py "$(HAJIMU)"
	$(PYTHON) tests/thumbnail_readback.py "$(HAJIMU)"
hajimu_image.hjp: image/rgba_region.hpp image/dpi.hpp image/system_v2.hpp image/thumbnail.hpp image/hajimu_system_buffer.h image/hajimu_system_buffer_v2.h
hajimu_%.hjp: %/plugin.cpp common.hpp $(wildcard db.hpp files.hpp) $(SDK)/hajimu_plugin.h $(SDK)/hajimu_abi.h
	$(CXX) $(CXXFLAGS) -I$(SDK) -I. -fPIC -shared $< $($*_FLAGS) -o $@
