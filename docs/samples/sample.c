/* C sample */
#include <stdio.h>
#include <stdlib.h>

#define MAX 100

int main(int argc, char **argv) {
    int i, sum = 0;
    for (i = 0; i < MAX; i++) {
        sum += i * 2;
    }
    if (sum > 1000) {
        printf("sum=%d\\n", sum);
    } else {
        printf("small\\n");
    }
    return 0;
}
