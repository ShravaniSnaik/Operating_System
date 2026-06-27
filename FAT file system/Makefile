CC      = gcc
CFLAGS  = -Wall -Wextra -O2

all: diskmanager foosh

diskmanager: Diskmanager.c
	$(CC) $(CFLAGS) -o diskmanager Diskmanager.c

foosh: Foosh.c Diskutils.c
	$(CC) $(CFLAGS) -o foosh Foosh.c

clean:
	rm -f diskmanager foosh

.PHONY: all clean