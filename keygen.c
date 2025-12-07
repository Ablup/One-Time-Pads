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
        char random_char = (rand() % 27) + 'A'; // Generate random char A-Z or space
        if (random_char == '[') {
            random_char = ' '; // Replace '[' with space
        }
        putchar(random_char); // Output the random character
    }
    return 0;
}
