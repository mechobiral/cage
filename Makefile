CC       ?= cc
CFLAGS   ?= -O2 -Wall -Wextra -Werror -std=c11
CPPFLAGS ?=
LDFLAGS  ?=
LDLIBS   ?=
PREFIX   ?= /usr/local
BINDIR   ?= $(PREFIX)/bin

TARGET := cage
SOURCE := cage.c

.PHONY: all install uninstall test clean

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $(SOURCE) -o $@ $(LDLIBS)

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

test: $(TARGET)
	@echo "[1] Basic execution & exit code forwarding"
	@./$(TARGET) sh -c 'exit 42'; rc=$$?; [ $$rc -eq 42 ]
	@echo "All tests passed."

clean:
	rm -f $(TARGET)
