# Builds and installs the filter and PPDs into the local CUPS.
# Needs a C compiler and the CUPS development files (cups-config).

CUPS_SERVERBIN ?= $(shell cups-config --serverbin)
CUPS_DATADIR ?= $(shell cups-config --datadir)
CFLAGS ?= -O2 -Wall -Wextra

PPDS = munbyn-itpp941.ppd munbyn-itpp941-300dpi.ppd

# The PPD API is deprecated in CUPS 2.x but is still how a classic driver reads its options.
rastertomunbyn: rastertomunbyn.c
	$(CC) $(CFLAGS) -Wno-deprecated-declarations $$(cups-config --cflags) -o $@ $< $$(cups-config --libs)

install: rastertomunbyn
	install -d $(DESTDIR)$(CUPS_SERVERBIN)/filter $(DESTDIR)$(CUPS_DATADIR)/model
	install -m 755 rastertomunbyn $(DESTDIR)$(CUPS_SERVERBIN)/filter/rastertomunbyn
	install -m 644 $(PPDS) $(DESTDIR)$(CUPS_DATADIR)/model/

uninstall:
	rm -f $(DESTDIR)$(CUPS_SERVERBIN)/filter/rastertomunbyn
	cd $(DESTDIR)$(CUPS_DATADIR)/model && rm -f $(PPDS)

clean:
	rm -f rastertomunbyn

.PHONY: install uninstall clean
