TARGET = scan
CFLAGS = -Wall -Wpedantic -g -O2
CXX = gcc
SRC = scan.c

$(TARGET): $(SRC)
	$(CXX) $(CFLAGS) -o $(TARGET) $(SRC)

.PHONY: clean

clean: $(TARGET)
	rm $(TARGET)

.PHONY: all

all: clean
	$(MAKE) $(TARGET)
