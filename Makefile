# ============================================================
#  Makefile — AUTO ELECTION BOOTH QUEUE MANAGER
#  Works on Windows (MinGW), Linux, and macOS
# ============================================================
#
#  Usage:
#    make          — build the executable (election.exe on Windows)
#    make run      — build and run immediately
#    make clean    — remove compiled files
#    make rebuild  — clean + build from scratch
#
# ============================================================

# Compiler and flags
CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -g

# Output binary name
TARGET  = election

# All source files (no wildcards — explicit is safer for beginners)
SRCS    = main.c \
          queue.c \
          booth.c \
          utils.c \
          simulation.c \
          analytics.c \
          filehandler.c \
          priorityheap.c

# Object files derived from source files (replaces .c with .o)
OBJS    = $(SRCS:.c=.o)

# ── Default target: build the executable ──
all: logs $(TARGET)

# Create the logs directory if it doesn't exist
logs:
	mkdir -p logs

# Link all object files into the final executable
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lm
	@echo ""
	@echo "  Build successful! Run with: ./$(TARGET)"
	@echo ""

# Compile each .c file into a .o object file
# $< = the .c source file; $@ = the .o output file
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# ── run: build then execute ──
run: all
	./$(TARGET)

# ── clean: remove all generated files ──
clean:
	del /Q *.o $(TARGET).exe 2>nul || rm -f *.o $(TARGET)
	@echo "  Cleaned all object files and binary."

# ── rebuild: full clean then build ──
rebuild: clean all

# Dependencies (tells make when to recompile if headers change)
main.o        : main.c voter.h queue.h booth.h utils.h analytics.h filehandler.h priorityheap.h
queue.o       : queue.c queue.h voter.h
booth.o       : booth.c booth.h queue.h voter.h utils.h filehandler.h priorityheap.h
utils.o       : utils.c utils.h voter.h
simulation.o  : simulation.c booth.h utils.h analytics.h filehandler.h
analytics.o   : analytics.c analytics.h booth.h queue.h utils.h
filehandler.o : filehandler.c filehandler.h voter.h booth.h utils.h priorityheap.h
priorityheap.o: priorityheap.c priorityheap.h voter.h

.PHONY: all run clean rebuild logs
