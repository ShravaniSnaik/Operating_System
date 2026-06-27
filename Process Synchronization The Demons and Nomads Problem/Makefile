CC = gcc

all: manager demon nomad

manager: manager.c conda.c
	$(CC) manager.c conda.c -o manager

demon: demon.c conda.c
	$(CC) demon.c conda.c -o demon

nomad: nomad.c conda.c
	$(CC) nomad.c conda.c -o nomad

clean:
	rm -f manager demon nomad *.o