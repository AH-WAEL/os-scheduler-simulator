#include "headers.h"
#include "CircularQueue.h"
#include "compPriorityQueue.h"
#include "PriorityQueue.h"
#include "buddy.h"
#include <stdbool.h>
#include <unistd.h>
#include <sys/wait.h>
#include <math.h>

#define NUM_LEVELS 3  // Number of priority levels in MLFQ
/*
struct process {
    int id;
    int arrival;
    int running;
    int priority;
    int waiting;
    int memsize;
    int remaining;
    int state; // 0 = Ready, 1 = Running, 2 = Finished, 4 = paused
    pid_t pid; // To store the process ID after forking
    int arrivalOrder;
    int queue_level; // for MLFQ
    bool allocated;
    int finishTime;
};*/

struct message {
    long mtype;      // Message type
    int remainingtime; // Remaining time to send
};

int current_time;
circular_queue *p_queue;
circular_queue *backupQueue;
circular_queue *waitQueue;
CompPriorityQueue *cpq;
PriorityQueue *pq;
circular_queue *mlfq[NUM_LEVELS]; // Array of queues for MLFQ
int quantumMILFQ[NUM_LEVELS] = {2, 4, 8}; // Time quantum for each level

buddy* bud; 

int count = 0;
int msgqid;
int scheduling_algorithm;
int quantum;
int waitingtime=0;
int process_count;
int finished_count=0;
float TA;
float WTA;
int total_running=0;
int total_waiting=0;
float total_WTA=0;

FILE *logFile;
FILE *memoryFile;
FILE *perfFile;

void aging();
void receive_process();
void scheduling();
void forkAndExecuteProcess(struct process *p);
void updateWaitingTimes();
void logProcessEvent(struct process *p, const char *state, int time);
void generatePerfFile();

int compareProcesses(void *a, void *b) {
    struct process *p1 = (struct process *)a;
    struct process *p2 = (struct process *)b;

    if (p1->priority != p2->priority) {
        return p1->priority - p2->priority; 
    }
    return p1->arrivalOrder - p2->arrivalOrder; 
}


int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("Usage: ./scheduler.out <scheduling_algorithm> <quantum> <process count>\n");
        return 1;
    }



    scheduling_algorithm = atoi(argv[1]);
    quantum = atoi(argv[2]);
    process_count = atoi(argv[3]);

    printf("Scheduling Algorithm = %d, Quantum = %d, process count=%d\n", scheduling_algorithm, quantum,process_count);

    p_queue = createQueue(10, sizeof(struct process));
    backupQueue = createQueue(10, sizeof(struct process));
    waitQueue = createQueue(10, sizeof(struct process));
    pq = newPriorityQueue(sizeof(struct process));                        
    cpq = newCompPriorityQueue(sizeof(struct process), compareProcesses); 

    for (int i = 0; i < NUM_LEVELS; i++) {
        mlfq[i] = createQueue(10, sizeof(struct process));
    }

    bud = createBuddy(1024);



    if (!p_queue || !pq || !cpq) {
        perror("Error creating queues");
        return 1;
    }

    logFile = fopen("scheduler.log", "w"); // Open log file for writing
    if (!logFile) {
        perror("Failed to open log file");
        return 1;
    }
    fprintf(logFile, "#At time x process y state arr w total z remain y wait k\n");
    fflush(logFile); 

     memoryFile = fopen("memory.log", "w");
    if (!memoryFile) {
        perror("Failed to open memory file");
        return 1;
    }
    fprintf(memoryFile, "#At time x allocated y bytes for process z from i to j\n");
    fflush(memoryFile); 
    initClk();

   



    key_t msgkey = ftok("keyfile", 65);
    msgqid = msgget(msgkey, IPC_CREAT | 0666);
    if (msgqid == -1) {
        perror("Error creating message queue");
        return 1;
    }
    while (true) {
        /* printf("\nWhile time:%d\n", getClk());
        fflush(stdout); */
        current_time=getClk();
        while(current_time>=getClk());
        receive_process();
        scheduling();
        if(scheduling_algorithm==4){
            aging();
        }
        generatePerfFile();
    }

    // Clean up and release resources
    fclose(logFile);
    destroyClk(false);
    return 0;
}

void receive_process(){
    static int arrivalCounter = 0; 
    struct process p;
    int rec_val;

    // Continuously receive processes from the message queue until no more are available
    while ((rec_val = msgrcv(msgqid, &p, sizeof(p), 0, IPC_NOWAIT)) != -1) {
        if (p.arrival <= getClk()) {  // Only add processes that have arrived at the current time
            p.remaining = p.running;  // Initialize remaining time
            p.state = 0;              // Set state to Ready
            p.pid = -1;               // Initialize PID
            p.waiting=0;
            p.allocated=false;
            p.arrivalOrder = arrivalCounter++;
            count++;
            total_running=total_running+p.running;
            fflush(stdout);
            

            // Print out the received process information
            logProcessEvent(&p, "arrived", current_time);
            // Add process to the appropriate queue based on scheduling algorithm
            switch (scheduling_algorithm) {
                case 1: // Shortest Job First (SJF)
                    enqueuePQ(pq, &p, p.remaining, false); // Use remaining time as priority
                    break;
                case 2: // Preemptive Highest Priority First (HPF)
                    enqueueCompPQ(cpq, &p,p.priority * 1000 + p.arrivalOrder, false);
                    break;
                case 3: // Round Robin (RR)
                    enqueue(p_queue, &p);
                    break;
                case 4:
                        {p.queue_level = 0;
                        enqueue(mlfq[0], &p);
                        break;
                        }
                default:
                    printf("Unsupported scheduling algorithm %d\n", scheduling_algorithm);
                    break;
            }
        } 
    }

}


void forkAndExecuteProcess(struct process *p) {
    struct process *temp = malloc(sizeof(struct process));
    printf("Forking process PID: %d\n", p->pid);
    fflush(stdout);
    printBuddy(bud->root,0,"Root:");
    if (!p->allocated) { 
        if (!insertBuddy(bud, p, current_time)) 
        {
            printf("Failed to allocate memory for process %d\n", p->id);
            fprintf(memoryFile, "At time %d failed to allocate memory for process %d\n", current_time, p->id);
            switch (scheduling_algorithm) {
                case 1: // Shortest Job First (SJF)
                {
                    peekPQ(pq, (void**)temp);
                    if (temp->id==p->id)
                    {
                    dequeuePQ(pq, (void** )temp); // Use remaining time as priority
                    }
                    break;
                }
                case 2: // Preemptive Highest Priority First (HPF)
                {
                    peekCompPQ(cpq,(void**)temp );
                    if (temp->id==p->id)
                        dequeueCompPQ(cpq, (void**)temp);

                    break;
                }
                case 3: // Round Robin (RR)
                    dequeue(p_queue, &p);
                    break;
                case 4:
                        {p->queue_level = 0;
                        enqueue(mlfq[0], &p);
                        break;
                        } 
                default:
                    printf("Unsupported scheduling algorithm %d\n", scheduling_algorithm);
                    break;
            }
            fflush(stdout);
            enqueue(waitQueue, p);
        }else{
            printf("\ninsert=okay\n");
            fflush(stdout);
            printBuddy(bud->root,0,"Root:");
        }
    }

    if (p->pid == -1) { 
        // First-time initialization
        printf("Forking process ID: %d\n", p->id);
        fflush(stdout);


        p->pid = fork();
        printf("\np.pid=%d\n",p->pid);
        fflush(stdout);
        if (p->pid == 0) { 
            // Child process
            char remainingTimeStr[10];
            sprintf(remainingTimeStr, "%d", p->remaining);

            printf("Child process starting with remaining time: %s (PID = %d)\n", remainingTimeStr, getpid());
            fflush(stdout);

            execl("./process.out", "./process.out", remainingTimeStr, NULL);


            // If execl fails
            perror("Failed to exec process.out");
            exit(EXIT_FAILURE);
        }  else if (p->pid > 0) {
            // Parent process
            printf("Parent process: Forked child PID = %d\n", p->pid);
            fflush(stdout);

            //sleep(1);
            kill(p->pid, SIGSTOP);
            p->state=4;
            //logProcessEvent(p, "Stopped");
            printf("STOPPED %d", p->pid);
            fflush(stdout);


        } else {
            // Fork failed
            perror("Failed to fork process");
            exit(EXIT_FAILURE);
        }
    } 
    else {
        // Resuming an already forked process
        printf("Resuming process ID: %d (PID = %d)\n", p->id, p->pid);
        fflush(stdout);

        if (kill(p->pid, SIGCONT) < 0) {
            perror("Failed to resume process");
            exit(EXIT_FAILURE);
        } 
        //sleep(1);
        kill(p->pid, SIGSTOP);
        p->state=4;
        
        printf("STOPPED %d", p->pid);
        fflush(stdout);


    } 
}


void scheduling() {
    if (count == 0){
        return;
        fclose(logFile);
    }

        struct process *selected = NULL;

        switch (scheduling_algorithm) {
            case 1: 
            { // Shortest Job First (SJF)

                static struct process *current = NULL;

                 if (current!= NULL && current->remaining>0)
                 {
                    forkAndExecuteProcess(current); 
                    printf("current process: %d\n", current->id);
                    fflush(stdout);
                    current->remaining=current->remaining-1;
                    updateWaitingTimes(current->id);

                    if(current->remaining<=0)
                        {
                            printf("remaining time = 0 \n");
                            fflush(stdout);
                            current->state=2;
                            current->finishTime=current_time+1;
                            kill(current->pid, SIGKILL);
                            printf("foo2 al log\n");
                            fflush(stdout);

                            if (removeProcess(bud, current)) {
                                printf("Memory deallocated for process %d\n", current->id);
                                fflush(stdout);
                            } else {
                                printf("Error deallocating memory for process %d\n", current->id);
                                fflush(stdout);
                            }
                            logProcessEvent(current, "finished",current_time+1);
                            current=NULL;
                            count--;
                        } 
                        return;
                 }

                if (!dequeuePQ(pq, (void **)&selected)) break;
                if(selected != NULL){
                    printf("selected process: %d\n", selected->id);
                    fflush(stdout);
                    if (selected->state == 0){
                        logProcessEvent(selected, "started", current_time);}
                    printf("foo2 al forked\n");
                    fflush(stdout);
                    current=selected;
                    forkAndExecuteProcess(current); 
                    selected->remaining=selected->remaining-1;
                    updateWaitingTimes(current->id);
                    if (current->remaining <= 0)
                    {
                        printf("remaining time = 0 \n");
                        fflush(stdout);
                        current->state=2;
                        current->finishTime=current_time+1;
                        kill(current->pid, SIGKILL);
                        printf("foo2 al log\n");
                        fflush(stdout);
                        if (removeProcess(bud, current)) {
                            printf("Memory deallocated for process %d\n", current->id);
                            fflush(stdout);
                        } else {
                            printf("Error deallocating memory for process %d\n", current->id);
                            fflush(stdout);
                        }
                        logProcessEvent(current, "finished",current_time+1);
                        count--;
                    } 
                    return;
                    
                }
                break;
            }

            case 2: { // Preemptive Highest Priority First (HPF)
                    
                    struct process *selected = NULL;
                    struct process *test = NULL;
                    if (!dequeueCompPQ(cpq, (void **)&selected)) break;
                    if(selected != NULL){
                        printf("foo2 al forked selected id: %d\n", selected->id);
                        fflush(stdout);
                        if (selected->state == 0){
                           /* CompPriorityNode *node = cpq->head;
                            while (node != NULL) {
                                struct process *test = (struct process *)node->data;
                                test->state = 0; // Set the state to 0
                                node = node->next; // Move to the next node
                            }  */
                            logProcessEvent(selected, "started",current_time);
                        }
                        if (selected->state == 4){
                            
                            logProcessEvent(selected, "resumed",current_time);
                        }
                        forkAndExecuteProcess(selected);
                        printf("ta7t al forked process PID:%d\n", selected->pid);
                        fflush(stdout);
                        selected->remaining=selected->remaining-1;
                        updateWaitingTimes(selected->id);
                        printf("selected->remaining %d\n",selected->remaining);
                        fflush(stdout);
                        if(selected->remaining<=0)
                        {
                            printf("selected->remaining = 0 %d\n",selected->remaining);
                            fflush(stdout);
                            selected->state=2;
                            kill(selected->pid, SIGKILL);

                            logProcessEvent(selected, "finished",current_time+1);
                            selected->finishTime = current_time + 1; 
                            printBuddy(bud->root,0,"Root:");
                            if (removeProcess(bud, selected)) {
                            printf("Memory deallocated for process %d\n", selected->id);
                            fflush(stdout);
                            } else {
                            printf("Error deallocating memory for process %d\n", selected->id);
                            fflush(stdout);
                            }
                            selected=NULL;
                            if(!isEmpty(waitQueue))
                            {
                                dequeue(waitQueue,selected);
                                enqueueCompPQ(cpq, selected,selected->priority * 1000 + selected->arrivalOrder, false);
                                count++;
                            }

                            count--;
                        }
                        else{
                            logProcessEvent(selected, "stopped",current_time);
                            selected->state = 4; 
                            selected->finishTime=current_time;
                            enqueueCompPQ(cpq, selected,selected->priority * 1000 + selected->arrivalOrder, false);
                            peekCompPQ(cpq, (void **)&test);
                            
                            printf("3amlna enqueue tany ll process %d" , test->id);
                            fflush(stdout);
                        }

                    }         
                break;
            }


    

             case 3: { // Round Robin (RR)
                    struct process temp;
                    if (!isEmpty(p_queue)) {
                        dequeue(p_queue, &temp);
                        //updateWaitingTimes(temp.id);
                        // Start or resume the process
                        if (temp.state == 0) {
                            logProcessEvent(&temp, "started",current_time);
                        } else if (temp.state == 4) { // Resuming a paused process
                            logProcessEvent(&temp, "resumed",current_time);
                        }
                        forkAndExecuteProcess(&temp);
                        int execute_time = (temp.remaining < quantum) ? temp.remaining : quantum;
                        
                        // Simulate execution for up to the quantum time
                        while(getClk()<current_time+execute_time);
                        current_time=getClk();
                        temp.remaining -= execute_time;

                        // Update waiting times for all ready processes
                        while(execute_time!=0)
                        {
                            updateWaitingTimes(temp.id);
                            execute_time--;
                        } 

                        // If the process is finished
                        if (temp.remaining <= 0) {
                            temp.finishTime=current_time;
                            temp.state = 2; // Mark as finished
                            kill(temp.pid, SIGKILL); // Kill the process
                            if (removeProcess(bud, &temp)) {
                                printf("Memory deallocated for process %d\n", temp.id);
                                fflush(stdout);
                            } else {
                                printf("Error deallocating memory for process %d\n", temp.arrival);
                                fflush(stdout);
                            }
                            logProcessEvent(&temp, "finished",current_time);
                            selected=NULL;
                            if(!isEmpty(waitQueue))
                            {
                                dequeue(waitQueue,selected);
                                enqueueCompPQ(cpq, selected,selected->priority * 1000 + selected->arrivalOrder, false);
                                count++;
                            }

                            count--;
                        } else { // Process still has remaining time
                            temp.state = 4; // Set to paused
                            temp.finishTime=current_time;
                            logProcessEvent(&temp, "stopped",current_time);
                            enqueue(backupQueue, &temp); // Reinsert the process into the backup queue
                        }
                    }
                    // If the main queue is empty, swap with the backup queue
                    else if (!isEmpty(backupQueue)) {
                        circular_queue *tempQueue = p_queue;
                        p_queue = backupQueue;
                        backupQueue = tempQueue; // Reset backupQueue
                    }
                    break;
            }
            case 4: {
                for (int i = 0; i < NUM_LEVELS; i++) {
                    fflush(stdout);
                    if (!isEmpty(mlfq[i])) {
                        struct process p;
                        dequeue(mlfq[i], &p);
                        printf("dequed process id: %d\n",p.id);
                        fflush(stdout);

                        if (p.state == 0) {
                            logProcessEvent(&p, "started", current_time);
                        } else if (p.state == 4) {
                            logProcessEvent(&p, "resumed",current_time );
                        }
                        printf("foo2 al fork");
                        fflush(stdout);
                        forkAndExecuteProcess(&p);
                         printf("ta7t al fork");
                        fflush(stdout);
                        int exec_time = (p.remaining < quantumMILFQ[i]) ? p.remaining : quantumMILFQ[i];

                        // Simulate execution
                        while(getClk()<current_time+exec_time);
                        current_time=getClk();
                        
                        p.remaining -= exec_time;
                        while(exec_time!=0)
                        {
                            updateWaitingTimes(p.id);
                            exec_time--;
                        }
                        if (p.remaining <= 0) {
                            p.finishTime = current_time;
                            if (removeProcess(bud, &p)) {
                                printf("Memory deallocated for process %d\n", p.id);
                                fflush(stdout);
                            } else {
                                printf("Error deallocating memory for process %d\n", p.id);
                                fflush(stdout);
                            }
                            logProcessEvent(&p, "finished", current_time);
                            kill(p.pid, SIGKILL);
                        } else {
                            printf("process %d lesa m5lstsh\n",p.id);
                            fflush(stdout);
                            p.state = 4;
                            logProcessEvent(&p, "stopped",current_time);
                           if (i == 0) { // Level 1: Priority 0-2
                                if (p.priority >= 0 && p.priority <= 2) {
                                    enqueue(mlfq[i], &p); // Stay in current level
                                } else {
                                    p.queue_level++;
                                    enqueue(mlfq[i + 1], &p); // Move to next level
                                }
                            } else if (i == 1) { // Level 2: Priority 3-6
                                if (p.priority >= 3 && p.priority <= 6) {
                                    enqueue(mlfq[i], &p); // Stay in current level
                                } else {
                                    p.queue_level++;
                                    enqueue(mlfq[i + 1], &p); // Move to next level
                                }
                            } else { // Level 3: Priority 7-10
                                enqueue(mlfq[i], &p); // Stay in current level
                            }


                        }

                        return; // One process per cycle
                    }
                }

                break;
            }
            default:
            printf("Unsupported scheduling algorithm %d\n", scheduling_algorithm);
            break;
              
        }  
}

void updateWaitingTimes(int currentRunningProcessID) {
    // Update waiting times for SJF (Priority Queue)
    if (scheduling_algorithm == 1) { // SJF
        PriorityNode *node = pq->head;
        while (node) {
            struct process *p = (struct process *)node->data;
            if (p->id != currentRunningProcessID) {
                p->waiting++;
            }
            node = node->next;
        }
    }

    // Update waiting times for HPF (Comparative Priority Queue)
    else if (scheduling_algorithm == 2) { // HPF
        CompPriorityNode *node = cpq->head;
        while (node) {
            struct process *p = (struct process *)node->data;
            //if (p->id != currentRunningProcessID && p->state == 0) {
            if (p->id != currentRunningProcessID) {
                p->waiting++;
            }
            node = node->next;
        }
    }

    // Update waiting times for Round Robin
    else if (scheduling_algorithm == 3) { // RR
         struct process temp;
        int size = p_queue->size;

        for (int i = 0; i < size; i++) {
            dequeue(p_queue, &temp);
            if (temp.id != currentRunningProcessID) {
                temp.waiting++;
                //total_waiting++;
            }
            enqueue(p_queue, &temp);
        }
        size = backupQueue->size;
    for (int i = 0; i < size; i++) {
        dequeue(backupQueue, &temp);
        if (temp.id != currentRunningProcessID) { // Only update ready processes
            temp.waiting++;
            //total_waiting++;
        }
        enqueue(backupQueue, &temp); // Reinsert the process back into the backup queue
    }
    }

    else if (scheduling_algorithm == 4)
    {
        for (int i = 0; i < NUM_LEVELS; i++) { // Iterate through all MLFQ levels
        int size = mlfq[i]->size; // Get the size of the queue

        for (int j = 0; j < size; j++) {
            struct process temp;
            dequeue(mlfq[i], &temp); // Remove the process from the queue temporarily

            if (temp.id != currentRunningProcessID) { // If not the running process and ready
                temp.waiting++; // Increment waiting time
            }

            enqueue(mlfq[i], &temp); // Reinsert the process back into the queue
        }
    }
    }
}



void logProcessEvent(struct process *p, const char *state,int time) {
    //int time = getClk();
    if (strcmp(state,"finished")==0)
    {
        finished_count++;
        total_waiting=total_waiting+p->waiting;
        TA= (time-(p->arrival));
        WTA= (TA/p->running);
        total_WTA=total_WTA+WTA;
        fprintf(logFile, "At time %d process %d %s arr %d total %d remain %d wait %d  TA %.0f WTA %.2f\n",
            time, p->id, state, p->arrival, p->running, p->remaining, p->waiting, TA, WTA);
        fflush(logFile); // Ensure the data is written immediately   
    }
    else{
    fprintf(logFile, "At time %d process %d %s arr %d total %d remain %d wait %d\n",
            time, p->id, state, p->arrival, p->running, p->remaining, p->waiting);
    fflush(logFile); // Ensure the data is written immediately   
    }   
    
}


void generatePerfFile() {
    fflush(stdout);
    static bool flag=false;
if (flag == false){
if (process_count==finished_count){
    flag=true;
    printf("keda al mafrood al purf yetla3");
    fflush(stdout);
    perfFile = fopen("scheduler.perf", "w");
    if (!perfFile) {
        perror("Failed to open scheduler.perf");
        return;
    }

        fflush(stdout);
        fflush(stdout);
        fflush(stdout);


    float cpu_utilization = ((float)total_running/getClk())*100;
    float avg_waiting_time = (float)total_waiting/(float)process_count;
    float avg_wta = total_WTA/(float)process_count;

    fprintf(perfFile, "CPU utilization = %.2f%%\n", cpu_utilization);
    fflush(perfFile); 
    fprintf(perfFile, "Avg WTA = %.2f\n", avg_wta);
    fflush(perfFile); 
    fprintf(perfFile, "Avg Waiting = %.2f\n", avg_waiting_time);
    fflush(perfFile); 

    fclose(perfFile);
}
}
}


void aging() {
    static int agingcounter=0;
    agingcounter++;
    if (agingcounter==10){
        for (int i = 1; i < NUM_LEVELS; i++) { // Skip the highest-priority queue
            int size = mlfq[i]->size;
            for (int j = 0; j < size; j++) {
                struct process temp;
                dequeue(mlfq[i], &temp);
                if (getClk() - temp.arrival > 10) { // Example aging threshold: 10 units
                    temp.queue_level = i - 1; // Promote to higher-priority queue
                    enqueue(mlfq[i - 1], &temp);
                } else {
                    enqueue(mlfq[i], &temp); // Keep in the same queue
                }
            }
        }
    }
}