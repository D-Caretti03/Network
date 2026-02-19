TARGET = myping
CFLAGS = -Wall -Wextra -Wpedantic -g -O2
CXX = gcc
SRC = ping.c

$(TARGET): $(SRC)
	$(CXX) $(CFLAGS) -o $(TARGET) $(SRC)

.PHONY: all

all: clean
	$(MAKE) $(TARGET)

.PHONY: clean

clean: $(TARGET)
	rm $(TARGET)

.PHONY: run

run: $(TARGET)
	$(TARGET)
