CC = gcc

CFLAGS = -Wall -Wextra -std=c11 -Iinclude -Ithird_party -IC:/msys64/ucrt64/include

LDFLAGS = -LC:/msys64/ucrt64/lib
LDLIBS = -lsqlite3 -lsodium -lws2_32

TARGET = attendance_server.exe

SRC = src/main.c src/database.c src/server.c src/auth.c src/classes.c src/rooms.c src/sessions.c src/attendance.c third_party/mongoose.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS) $(LDLIBS)

clean:
	rm -f $(TARGET)