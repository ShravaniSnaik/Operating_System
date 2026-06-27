CC = gcc
CFLAGS = -Wall -g
TARGETS = ludo board players
LIBS = -lm

all: $(TARGETS)

ludo: ludo.c
	$(CC) $(CFLAGS) -o ludo ludo.c

board: board.c
	$(CC) $(CFLAGS) -o board board.c

players: players.c
	$(CC) $(CFLAGS) -o players players.c

run: all
	./ludo

clean:
	rm -f $(TARGETS) *.o

.PHONY: all clean run