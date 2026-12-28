CC ?= aarch64-linux-gnu-gcc
CFLAGS ?= -O2 -Wall -Wextra -fPIC -shared
LDFLAGS ?= -ldl

all: libgsd-power-no-als.so

libgsd-power-no-als.so: libgsd_power_no_als.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f libgsd-power-no-als.so

.PHONY: all clean
