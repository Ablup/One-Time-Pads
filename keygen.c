#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main(int argc, char* argv[]) {

    int key_length = atoi(argv[1]);
    if (key_length <= 0) {
        fprintf(stderr, "Key length must be a positive integer\n");
        return 1;  
    }
    
    srand(time(NULL)); // Seed random number generator

    for (int i = 0; i < key_length; i++) {
        int r = rand() % 27; // Initial random number generation
        if (r == 26) {
            putchar(' '); // If 26, output space
        } else {
            putchar(r + 'A'); // Output character A-Z
        }
    }
    putchar('\n'); // Newline at end of key
    return 0;
}