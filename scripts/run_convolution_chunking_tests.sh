cd ..

make clean 
make

# This test investigates how varying the chunk size can impact speed up  

echo "Chunk size 10 test" >> ./chunking_test_results.txt

./convolution 100 1 10 >> ./chunking_test_results.txt

echo "Chunk size 15 test" >> ./chunking_test_results.txt

./convolution 100 1 15 >> ./chunking_test_results.txt

echo "Chunk size 20 test" >> ./chunking_test_results.txt

./convolution 100 1 20 >> ./chunking_test_results.txt

echo "Chunk size 25 test" >> ./chunking_test_results.txt

./convolution 100 1 25 >> ./chunking_test_results.txt

echo "Chunk size 30 test" >> ./chunking_test_results.txt

./convolution 100 1 30 >> ./chunking_test_results.txt
