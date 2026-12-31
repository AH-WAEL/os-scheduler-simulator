#include "headers.h"
#include "CircularQueue.h"
#include <stdio.h>

#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdbool.h>
//#include "buddy.h"


struct pcb {
    int id;
    int arrival;
    int running; 
    int priority;
    int memsize;
};

pid_t clkpid;
pid_t schpid;
void clearResources(int signum);
circular_queue *p_queue;

int msgqid;

int main(int argc, char *argv[]) {
    //create queue each element the size of struct process
    if ((p_queue = createQueue(1, sizeof(struct pcb))) == NULL) {
        printf("Error creating process queue\n");
        return 1;
    }

    signal(SIGINT, clearResources);
//corrected arguments checks 
//checks if "-sch" is correct and there is a scheduler algo entered
    if (argc < 3 || strcmp(argv[2], "-sch") != 0) {
    printf("Usage: ./process_generator.o <input_file> -sch <algorithm_number> (optionally) -q quantum\n");
    freeQueue(p_queue);
    return 1;
    }
//checks if the user chose that he entered a quantam and "-q" is written correctly
    if ( atoi(argv[3]) == 3 && (argc < 6 || strcmp(argv[4], "-q") != 0)) {
        printf("You chose round robin! Usage: ./process_generator.o <input_file> -sch <algorithm_number> -q quantum\n");
        freeQueue(p_queue);
        return 1;
    }
    

    char *input_file = argv[1];
    char *quantum = (argc > 3) ? argv[5] : "0"; //if no quantum input quantum=0
    char *algo=argv[3];
    int count=0;
    int endtime=0;
    FILE *f = fopen(input_file, "r");
    if (f == NULL) {
        printf("Error opening %s\n", input_file);
        freeQueue(p_queue);
        return 1;
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') {
            continue;
        }

        struct pcb p;
        sscanf(line, "%d\t%d\t%d\t%d\t%d", &p.id, &p.arrival, &p.running, &p.priority, &p.memsize);
        count++;
        endtime=p.arrival;
        printf("memory size of process = %d is %d\n",p.id, p.memsize);
        fflush(stdout);
        enqueue(p_queue, &p); // Add the process to the queue
    }
    fclose(f);

    key_t msgkey = ftok("keyfile", 65);
    msgqid = msgget(msgkey, IPC_CREAT | 0666);
    if (msgqid == -1) {
        perror("Error creating message queue");
        clearResources(SIGINT);
        exit(1);
    }

    // Create the clock and scheduler processes
    clkpid = fork();
    if (clkpid == 0) {
        if (execl("./clk.out", "./clk.out", NULL) == -1) {
            perror("execl failed for clk.out");
            exit(1);
        }
    } else if (clkpid < 0) {
        perror("Failed to fork clock");
        exit(1);
    }
    schpid = fork();
    if (schpid == 0) {
        char count_char[10];
        sprintf(count_char, "%d", count); // Correct integer to string conversion
        if (execl("./scheduler.out", "./scheduler.out", algo, quantum,count_char, NULL) == -1) {
            perror("execl failed for scheduler.out");
            exit(1);
        }
    } else if (schpid < 0) {
        perror("Failed to fork scheduler");
        exit(1);
    }



    initClk();

    while (!isEmpty(p_queue)) {
        struct pcb p;
        peek(p_queue, &p); 
        while (getClk() < p.arrival) {
            sleep(1); 
        }

        /*  printf("memory size of process = %d is %d\n",p.id, p.memsize);
        fflush(stdout); */

        /*struct process bud;
        bud.pid=-1;
        bud.id=p.id;
        bud.arrival=p.arrival;
        bud.priority=p.priority;
        bud.running=p.running;
        bud.memsize=p.memsize;

        bud.allocated=false;
        bud.arrivalOrder=-1;
        bud.finishTime=-1;
        bud.queue_level=-1;
        bud.state=-1;
        bud.waiting=-1;
        bud.remaining=-1;*/



        int sendval=msgsnd(msgqid, &p, sizeof(p), !IPC_NOWAIT);
        if (sendval == -1) {
            perror("Error sending message to scheduler");
        } else {
            dequeue(p_queue, &p); 
        }
        //kill(schpid, SIGCONT);

    }

    // Cleanup resources
    wait(NULL);
    msgctl(msgqid, IPC_RMID, NULL);   
    freeQueue(p_queue);
    //destroyClk(true);
    //msgctl(msgqid, IPC_RMID, NULL);
    return 0;
}

void clearResources(int signum) {
    destroyClk(true);
    if (p_queue != NULL) {
        freeQueue(p_queue);
    }
    //kill children
    if (clkpid > 0) {
        kill(clkpid, SIGKILL);
    }
    if (schpid > 0) {
        kill(schpid, SIGKILL);
    } 
    msgctl(msgqid, IPC_RMID, NULL);   
    exit(0);
}
