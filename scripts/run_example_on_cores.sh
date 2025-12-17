# Script to run my tests for example.c

cd ..

make clean 
make

for COUNTER in {1..6..2} # step size of 3, so loop will run example.c with 1, 3 and 6  cores
do
    ./Scripts/turnonallcores.sh
    ./Scripts/turnoffcores.sh $COUNTER
    echo "Cores off for test = $COUNTER"
    ./example
done