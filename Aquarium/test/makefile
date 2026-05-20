# Makefile
CC = gcc
CFLAGS = `pkg-config --cflags gtk+-3.0` -Wall -O2 -g
LIBS = `pkg-config --libs gtk+-3.0` -lm

TARGET = aquarium
OBJS = main.o aquarium.o structures.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) -o $(TARGET) $(OBJS) $(LIBS)

main.o: main.c aquarium.h structures.h
	$(CC) $(CFLAGS) -c main.c

aquarium.o: aquarium.c aquarium.h structures.h
	$(CC) $(CFLAGS) -c aquarium.c

structures.o: structures.c structures.h
	$(CC) $(CFLAGS) -c structures.c

clean:
	rm -f $(OBJS) $(TARGET)

run: $(TARGET)
	./$(TARGET)

install-deps:
	sudo apt-get update
	sudo apt-get install -y libgtk-3-dev imagemagick

setup:
	chmod +x setup.sh
	./setup.sh

.PHONY: all clean run install-deps setup