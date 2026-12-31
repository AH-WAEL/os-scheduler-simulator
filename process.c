#include "headers.h"
#include <stdbool.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

int remainingtime;

int main(int argc, char *argv[]) {

    remainingtime = atoi(argv[1]);

    initClk();

    printf("\nwe are inside process remaing time:%d\n", remainingtime);
    fflush(stdout);

    
    while (remainingtime > 0) {
        //sleep(1); // Simulate work for 1 time unit
       
    }

    destroyClk(false);
    return 0;
}
