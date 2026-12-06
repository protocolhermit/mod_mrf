# SPDX-License-Identifier: GPL-3.0-or-later
#
# mod_mrf - IMS Media Resource Function (MRFC/MRFP) module for FreeSWITCH
# Copyright (C) 2026 Protocol Hermit <protocolhermit@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

MODNAME = mod_mrf
OBJS = src/mod_mrf.lo src/mrf_sip.lo src/mrf_ivr.lo src/mrf_conference.lo src/mrf_charging.lo

PKG_CONFIG_PATH := /usr/local/freeswitch/lib/pkgconfig
PKGCONF := PKG_CONFIG_PATH=$(PKG_CONFIG_PATH) pkg-config
MODDIR := $(shell $(PKGCONF) --variable=modulesdir freeswitch)
FREESWITCH_INCLUDES ?= -I/usr/local/freeswitch/include/freeswitch
# map the build dir out of debug info so binaries do not embed absolute paths
CFLAGS += -fdebug-prefix-map=$(CURDIR)=. -fPIC -Wall -Werror -g $(FREESWITCH_INCLUDES) -I./src
LIBTOOL := libtool --quiet --tag=CC

all: $(MODNAME).la test_mrf

$(MODNAME).la: $(OBJS)
	$(LIBTOOL) --mode=link $(CC) $(CFLAGS) -o $@ $(OBJS) -rpath $(MODDIR) -module -avoid-version -shared

# any header change (e.g. mrf_session_t layout) must rebuild every object
HEADERS := $(wildcard src/*.h)

src/%.lo: src/%.c $(HEADERS)
	$(LIBTOOL) --mode=compile $(CC) $(CFLAGS) -c $< -o $@

install: $(MODNAME).la
	$(LIBTOOL) --mode=install install -c $(MODNAME).la $(MODDIR)/

test_mrf: tests/test_mrf.c src/mrf_sip.c src/mrf_ivr.c src/mrf_conference.c src/mrf_charging.c $(HEADERS)
	$(CC) -fdebug-prefix-map=$(CURDIR)=. -Wall -Werror -g -I./src -DMRF_TEST_SUITE tests/test_mrf.c src/mrf_sip.c src/mrf_ivr.c src/mrf_conference.c src/mrf_charging.c -o test_mrf

clean:
	$(LIBTOOL) --mode=clean rm -f $(MODNAME).la $(OBJS)
	rm -f test_mrf

.PHONY: all install clean

test: test_mrf
	./test_mrf

test-integration: all
	tests/run_integration.sh

.PHONY: test test-integration
