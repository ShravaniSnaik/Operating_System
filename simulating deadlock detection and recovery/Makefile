CC = gcc
CFLAGS = -Wall -pthread

all: manager

manager:
	$(CC) $(CFLAGS) -o manager my_manager.c

run:
	./manager 5 10 20

clean:
	rm -f manager