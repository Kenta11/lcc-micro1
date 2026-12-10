BUILD  := $(CURDIR)/build
TOP    := ..
LCCDIR := lib/lcc/micro1

PREFIX ?= $(HOME)/.local
ROOT   := $(abspath $(PREFIX))

LIBS    := div mod lmul ldiv lmod ludiv lumod udivmod negate
RUNTIME := $(addprefix $(BUILD)/$(LCCDIR)/lib/,$(addsuffix .s,$(LIBS)))

.PHONY: all install check clean compiler

all: compiler $(BUILD)/bin/m1cc $(BUILD)/bin/m1ld $(RUNTIME)

compiler: | $(BUILD)/obj $(BUILD)/$(LCCDIR)/include
	$(MAKE) -C $(TOP) BUILDDIR=$(BUILD)/obj rcc cpp
	cp $(BUILD)/obj/rcc $(BUILD)/obj/cpp $(BUILD)/$(LCCDIR)/
	cp include/*.h $(BUILD)/$(LCCDIR)/include/

$(BUILD)/obj $(BUILD)/bin $(BUILD)/$(LCCDIR)/include $(BUILD)/$(LCCDIR)/lib:
	mkdir -p $@

$(BUILD)/bin/m1cc: $(TOP)/etc/lcc.c driver.c | $(BUILD)/bin
	$(CC) -w -o $@ $^

$(BUILD)/bin/m1ld: m1ld.c | $(BUILD)/bin
	$(CC) -g -O2 -Wall -o $@ $<

$(BUILD)/$(LCCDIR)/lib/%.s: lib/%.c lib/long.h compiler $(BUILD)/bin/m1cc $(wildcard include/*.h) | $(BUILD)/$(LCCDIR)/lib
	$(BUILD)/bin/m1cc -S -o $@ $<

install: all
	install -d $(ROOT)/bin $(ROOT)/$(LCCDIR)/include $(ROOT)/$(LCCDIR)/lib
	install -m755 $(BUILD)/bin/m1cc $(BUILD)/bin/m1ld $(ROOT)/bin/
	install -m755 $(BUILD)/$(LCCDIR)/rcc $(BUILD)/$(LCCDIR)/cpp $(ROOT)/$(LCCDIR)/
	install -m644 include/*.h $(ROOT)/$(LCCDIR)/include/
	install -m644 $(RUNTIME) $(ROOT)/$(LCCDIR)/lib/

check: all
	python3 test/asm.py
	python3 test/run.py

clean:
	rm -rf $(BUILD)
