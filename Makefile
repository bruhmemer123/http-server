CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g
LDFLAGS = -pthread

TARGET = server
SRC = src/main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

asan: $(SRC)
	$(CC) $(CFLAGS) -fsanitize=address,undefined $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)
