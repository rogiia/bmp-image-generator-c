CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -O2

TARGET := main
IMAGE := image.bmp
OPEN := open

.PHONY: all build run open clean

all: open

build: $(TARGET)

$(TARGET): main.c sprites.h
	$(CC) $(CFLAGS) -o $@ main.c

$(IMAGE): $(TARGET)
	./$(TARGET)

run: $(TARGET)
	./$(TARGET)

open: $(IMAGE)
	$(OPEN) $(IMAGE)

clean:
	rm -f $(TARGET) $(IMAGE)
