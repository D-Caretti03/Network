TARGET = mytraceroute
CFLAGS = -Wall -Wpedantic -g -O2
CXX = gcc
SRC = traceroute.c

$(TARGET): $(SRC)
	$(CXX) $(CFLAGS) -o $(TARGET) $(SRC)

.PHONY: clean
	
clean: $(TARGET)
	rm $(TARGET)

.PHONY: all

all: clean
	$(MAKE) $(TARGET)
