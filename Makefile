CC=clang
CC-flags=-Wall -Wextra -g -O0
LIBFLAGS = -pthread

PROGRAMS	=tests example convolution

all:	$(PROGRAMS)

.SUFFIXES:	.c .o

.c.o:;	$(CC) $(CC-flags) -c $<

C-files		=tests.c Queue.c ListNode.c para-pat.c example.c convolution.c

O-files		=$(C-files:%.c=%.o)

ListNode.c : ListNode.h

example.c  : para-pat.h

para-pat.c : para-pat.h Queue.h

Queue.c : Queue.h ListNode.h

tests.c: para-pat.h Queue.h myassert.h

convolution.c: para-pat.h Queue.h

example: example.o para-pat.o Queue.o ListNode.o
	$(CC) -o $@ $+ $(LIBFLAGS)

convolution: convolution.o para-pat.o Queue.o ListNode.o
	$(CC) -o $@ $+ $(LIBFLAGS) -lpng

tests: tests.o para-pat.o Queue.o ListNode.o
	$(CC) -o $@ $+ $(LIBFLAGS)

.PHONY:	clean

clean:;	rm -rf *.o $(PROGRAMS) *~