MODNAME = mod_mrf
OBJS = src/mod_mrf.o src/mrf_sip.o src/mrf_ivr.o src/mrf_conference.o src/mrf_charging.o

FREESWITCH_INCLUDES ?= -I/usr/include/freeswitch -I/usr/local/freeswitch/include
CFLAGS += -fPIC -Wall -Werror -g $(FREESWITCH_INCLUDES) -I./src
LDFLAGS += -shared

all: $(MODNAME).so test_mrf

$(MODNAME).so: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

test_mrf: tests/test_mrf.c src/mrf_sip.c src/mrf_ivr.c src/mrf_conference.c src/mrf_charging.c
	$(CC) -Wall -Werror -g -I./src -DMRF_TEST_SUITE tests/test_mrf.c src/mrf_sip.c src/mrf_ivr.c src/mrf_conference.c src/mrf_charging.c -o test_mrf

clean:
	rm -f src/*.o *.so test_mrf

.PHONY: all clean
