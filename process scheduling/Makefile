CC = gcc
CFLAGS = -Wall

all: manager timer launcher process

manager: manager.c
	$(CC) $(CFLAGS) manager.c -o manager

timer: timer.c
	$(CC) $(CFLAGS) timer.c -o timer

launcher: launcher.c
	$(CC) $(CFLAGS) launcher.c -o launcher

process: process.c
	$(CC) $(CFLAGS) process.c -o process

clean:
	rm -f manager timer launcher process



#THEN MAKE 3 TERMINALS AND RUN ./manager then ./timer then ./launcher