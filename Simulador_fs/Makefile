CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c99 -Isrc
LDFLAGS = -lm

SRCS = src/disco.c src/fat.c src/ext.c src/ntfs.c src/main.c
TARGET = simulador

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS) $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

graficos: run
	python gerador_graficos.py

clean:
	rm -f $(TARGET) $(TARGET).exe resultados/*.csv graficos/*.png

.PHONY: all run graficos clean
