#!/bin/bash

cd ..

make clean
make

valgrind --leak-check=yes ./tests >& ./Scripts/MemoryLeakageResultsForTests.txt
