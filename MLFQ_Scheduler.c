#include <stdio.h>
#include <stdlib.h>
#include <string.h> // For memset
#include <limits.h> // For INT_MAX

/* --- Constants --- */
#define NUM_QUEUES 3
#define BOOST_INTERVAL 100 // Priority boost time
#define MAX_PROCESSES 10
#define MAX_IO_BURSTS 4
#define IO_DURATION 20 // All I/O takes 20 time units

// Time quanta for each queue level
// Q2 uses INT_MAX, effectively making it FCFS
const int TIME_QUANTA[NUM_QUEUES] = {8, 16, INT_MAX};

/* --- Enums and Structs --- */

// Enum for process state
typedef enum {
    NEW,        // Just created, not yet arrived
    READY,      // In a ready queue, waiting for CPU
    RUNNING,    // Currently on the CPU
    BLOCKED,    // Performing I/O
    TERMINATED  // Finished execution
} ProcessState;

// Forward declaration of Process
struct Process;

// A doubly-linked list node for a queue
typedef struct Process {
    int pid;
    ProcessState state;
    int priority_level; // 0 (highest) to NUM_QUEUES-1 (lowest)

    int arrival_time;
    int cpu_time_needed; // Total CPU burst time
    int cpu_time_run;    // How much CPU time it has received

    // Time slice tracking
    int time_in_current_queue;

    // I/O burst tracking
    int io_bursts_at[MAX_IO_BURSTS];     // CPU times at which to block
    int io_durations[MAX_IO_BURSTS];   // How long to block for
    int num_io_bursts;
    int current_io_burst_index;
    int io_wake_up_time; // Time when I/O will complete

    // Statistics
    int completion_time;
    int first_run_time;
    int total_wait_time;

    // Pointers for doubly-linked list
    struct Process *next;
    struct Process *prev;
} Process;

// A queue structure (head/tail of the linked list)
typedef struct {
    Process *head;
    Process *tail;
    int level; // 0, 1, or 2
} Queue;

/* --- Global Variables --- */
int current_time = 0;
Queue priority_queues[NUM_QUEUES];
Queue blocked_list;                 // A list (not a queue) of blocked processes
Process *running_process = NULL;    // Process currently on the CPU
int total_processes = 0;
int num_processes_terminated = 0;

// The master list of all processes. Queues will only store pointers to these.
Process master_process_list[MAX_PROCESSES];

/* --- Queue Management Utilities --- */

/**
 * @brief Initializes a queue.
 */
void init_queue(Queue *q, int level) {
    q->head = NULL;
    q->tail = NULL;
    q->level = level;
}

/**
 * @brief Checks if a queue is empty.
 */
int is_empty(Queue *q) {
    return q->head == NULL;
}

/**
 * @brief Adds a process to the tail (end) of a queue.
 */
void enqueue(Queue *q, Process *p) {
    p->next = NULL;
    p->prev = q->tail;
    if (q->tail != NULL) {
        q->tail->next = p;
    }
    q->tail = p;
    if (q->head == NULL) {
        q->head = p;
    }
    p->state = READY;
}

/**
 * @brief Removes a process from the head (front) of a queue.
 */
Process* dequeue(Queue *q) {
    if (q->head == NULL) {
        return NULL;
    }
    Process *p = q->head;
    q->head = p->next;
    if (q->head != NULL) {
        q->head->prev = NULL;
    } else {
        q->tail = NULL; // Queue is now empty
    }
    p->next = NULL;
    p->prev = NULL;
    return p;
}

/**
 * @brief Removes a specific process from any position in a queue.
 * This is the power of a doubly-linked list.
 */
void remove_process(Queue *q, Process *p) {
    if (p->prev != NULL) {
        p->prev->next = p->next;
    } else {
        q->head = p->next; // p was the head
    }
    if (p->next != NULL) {
        p->next->prev = p->prev;
    } else {
        q->tail = p->prev; // p was the tail
    }
    p->next = NULL;
    p->prev = NULL;
}

/* --- Process Initialization --- */

/**
 * @brief Sets up all the test processes for the simulation.
 */
void initialize_processes() {
    // Clear the master list
    memset(master_process_list, 0, sizeof(master_process_list));
    total_processes = 0;

    // Process 1: I/O-bound (interactive)
    Process *p = &master_process_list[total_processes++];
    p->pid = 1;
    p->arrival_time = 0;
    p->cpu_time_needed = 30;
    p->num_io_bursts = 2;
    p->io_bursts_at[0] = 5;  // Block after 5ms of CPU time
    p->io_durations[0] = IO_DURATION;
    p->io_bursts_at[1] = 15; // Block after 15ms of CPU time
    p->io_durations[1] = IO_DURATION;
    p->first_run_time = -1;
    p->state = NEW;

    // Process 2: CPU-bound (long-running)
    p = &master_process_list[total_processes++];
    p->pid = 2;
    p->arrival_time = 5;
    p->cpu_time_needed = 80;
    p->num_io_bursts = 0; // No I/O
    p->first_run_time = -1;
    p->state = NEW;

    // Process 3: Mixed (arrives later)
    p = &master_process_list[total_processes++];
    p->pid = 3;
    p->arrival_time = 10;
    p->cpu_time_needed = 40;
    p->num_io_bursts = 1;
    p->io_bursts_at[0] = 20;
    p->io_durations[0] = IO_DURATION;
    p->first_run_time = -1;
    p->state = NEW;

    // Process 4: Short, interactive (arrives with P2)
    p = &master_process_list[total_processes++];
    p->pid = 4;
    p->arrival_time = 5;
    p->cpu_time_needed = 15;
    p->num_io_bursts = 1;
    p->io_bursts_at[0] = 7;
    p->io_durations[0] = IO_DURATION;
    p->first_run_time = -1;
    p->state = NEW;
    
    // Process 5: Another long CPU-bound process
    p = &master_process_list[total_processes++];
    p->pid = 5;
    p->arrival_time = 15;
    p->cpu_time_needed = 60;
    p->num_io_bursts = 0;
    p->first_run_time = -1;
    p->state = NEW;
}

/* --- Scheduler Core Logic --- */

/**
 * @brief Checks for new process arrivals and adds them to the highest queue (Q0).
 */
void handle_arrivals() {
    for (int i = 0; i < total_processes; i++) {
        Process *p = &master_process_list[i];
        if (p->state == NEW && p->arrival_time == current_time) {
            printf("[Time %d] Process %d ARrives. Enqueuing to Q0.\n", current_time, p->pid);
            p->priority_level = 0; // Start at highest priority
            p->time_in_current_queue = 0;
            enqueue(&priority_queues[0], p);
        }
    }
}

/**
 * @brief Checks the blocked list for processes finishing I/O.
 * Promotes completed I/O processes to the highest queue (Q0).
 */
void handle_io_completions() {
    Process *p = blocked_list.head;
    while (p != NULL) {
        Process *next = p->next; // Store next in case p is removed
        if (p->io_wake_up_time == current_time) {
            printf("[Time %d] Process %d FINISHED I/O. Promoting to Q0.\n", current_time, p->pid);
            remove_process(&blocked_list, p);
            
            // **PROMOTION RULE**
            p->priority_level = 0; // Promote to highest priority
            p->time_in_current_queue = 0;
            enqueue(&priority_queues[0], p);
        }
        p = next;
    }
}

/**
 * @brief Implements the priority boost to prevent starvation.
 * Moves ALL processes from all queues back to Q0.
 */
void handle_priority_boost() {
    if (current_time > 0 && current_time % BOOST_INTERVAL == 0) {
        printf("\n[Time %d] *** PRIORITY BOOST *** Moving all jobs to Q0.\n\n", current_time);
        
        // Stop the current process and move it
        if (running_process != NULL) {
            running_process->priority_level = 0;
            running_process->time_in_current_queue = 0;
            enqueue(&priority_queues[0], running_process);
            running_process = NULL;
        }

        // Move all processes from Q1 and Q2
        for (int i = 1; i < NUM_QUEUES; i++) {
            while (!is_empty(&priority_queues[i])) {
                Process *p = dequeue(&priority_queues[i]);
                p->priority_level = 0;
                p->time_in_current_queue = 0;
                enqueue(&priority_queues[0], p);
            }
        }
        
        // Move all processes from the blocked list (they will be in Q0 when they unblock)
        Process *p = blocked_list.head;
        while (p != NULL) {
            p->priority_level = 0; // Reset priority
            p->time_in_current_queue = 0;
            p = p->next;
        }
    }
}

/**
 * @brief Peeks at the ready queues to find the highest-priority job.
 * Does NOT remove the job from its queue.
 */
Process* get_highest_priority_job() {
    for (int i = 0; i < NUM_QUEUES; i++) {
        if (!is_empty(&priority_queues[i])) {
            return priority_queues[i].head;
        }
    }
    return NULL;
}

/**
 * @brief Updates wait times for all processes currently in a READY queue.
 */
void update_wait_times() {
    for (int i = 0; i < NUM_QUEUES; i++) {
        Process *p = priority_queues[i].head;
        while (p != NULL) {
            p->total_wait_time++;
            p = p->next;
        }
    }
}

/**
 * @brief Prints final statistics for all processes.
 */
void print_stats() {
    printf("\n--- Simulation Complete ---\n");
    printf("Total Time: %d\n", current_time);
    
    printf("\nProcess | Turnaround | Response | Wait Time\n");
    printf("--------------------------------------------\n");
    
    int total_turnaround = 0;
    int total_response = 0;
    int total_wait = 0;
    
    for (int i = 0; i < total_processes; i++) {
        Process *p = &master_process_list[i];
        int turnaround = p->completion_time - p->arrival_time;
        int response = p->first_run_time - p->arrival_time;
        
        printf("   P%d   |    %d \t |    %d \t |    %d\n",
            p->pid, turnaround, response, p->total_wait_time);
            
        total_turnaround += turnaround;
        total_response += response;
        total_wait += p->total_wait_time;
    }
    
    printf("--------------------------------------------\n");
    printf("Average |   %.2f \t |   %.2f \t |   %.2f\n",
        (double)total_turnaround / total_processes,
        (double)total_response / total_processes,
        (double)total_wait / total_processes);
}


/* --- Main Simulation --- */

int main() {
    initialize_processes();

    // Initialize all queues
    for (int i = 0; i < NUM_QUEUES; i++) {
        init_queue(&priority_queues[i], i);
    }
    init_queue(&blocked_list, -1); // -1 for blocked queue

    printf("--- MLFQ Scheduler Simulation Starting ---\n");
    printf("Processes: %d\n", total_processes);
    printf("Q0 Quantum: %d | Q1 Quantum: %d | Q2 Quantum: FCFS\n", TIME_QUANTA[0], TIME_QUANTA[1]);
    printf("Priority Boost: Every %d time units.\n\n", BOOST_INTERVAL);

    // Main simulation loop
    // Runs as long as there are processes not yet terminated
    while (num_processes_terminated < total_processes) {
        
        // 1. Handle new arrivals
        handle_arrivals();

        // 2. Handle processes finishing I/O
        handle_io_completions();
        
        // 3. Handle priority boost
        handle_priority_boost();

        // 4. Update the running process
        if (running_process != NULL) {
            // Increment CPU time and time in this quantum
            running_process->cpu_time_run++;
            running_process->time_in_current_queue++;

            int current_quantum = TIME_QUANTA[running_process->priority_level];

            // --- Check for state changes ---

            // A. Process Termination
            if (running_process->cpu_time_run == running_process->cpu_time_needed) {
                printf("[Time %d] Process %d TERMINATED.\n", current_time, running_process->pid);
                running_process->state = TERMINATED;
                running_process->completion_time = current_time + 1; // Completes at end of this tick
                num_processes_terminated++;
                running_process = NULL;
            
            // B. I/O Block (Promotion Rule)
            } else if (running_process->current_io_burst_index < running_process->num_io_bursts &&
                       running_process->cpu_time_run == running_process->io_bursts_at[running_process->current_io_burst_index]) {
                
                printf("[Time %d] Process %d BLOCKED for I/O (ran for %dms).\n", 
                    current_time, running_process->pid, running_process->time_in_current_queue);
                
                running_process->state = BLOCKED;
                running_process->io_wake_up_time = current_time + running_process->io_durations[running_process->current_io_burst_index];
                running_process->current_io_burst_index++;
                
                // Add to blocked list (not a queue, just a list)
                // Using 'enqueue' function for convenience
                enqueue(&blocked_list, running_process); 
                running_process = NULL;

            // C. Quantum Expiry (Demotion Rule)
            } else if (running_process->time_in_current_queue == current_quantum) {
                // Check if it's not FCFS queue
                if (running_process->priority_level < NUM_QUEUES - 1) {
                    int old_level = running_process->priority_level;
                    running_process->priority_level++; // Demote
                    running_process->time_in_current_queue = 0;
                    
                    printf("[Time %d] Process %d DEMOTED to Q%d (used full %dms quantum in Q%d).\n", 
                        current_time, running_process->pid, running_process->priority_level, current_quantum, old_level);
                        
                    enqueue(&priority_queues[running_process->priority_level], running_process);
                    running_process = NULL;
                }
                // If in the lowest queue (FCFS), it just continues running.
                // We reset its quantum time, but it stays in the queue.
                else {
                    running_process->time_in_current_queue = 0; // Reset for FCFS
                }
            }
        }

        // 5. Select a new process if CPU is idle
        if (running_process == NULL) {
            Process *next_job = get_highest_priority_job();
            if (next_job != NULL) {
                running_process = dequeue(&priority_queues[next_job->priority_level]);
                running_process->state = RUNNING;
                running_process->time_in_current_queue = 0; // Reset quantum timer

                if (running_process->first_run_time == -1) {
                    running_process->first_run_time = current_time;
                }
                printf("[Time %d] Process %d RUNNING from Q%d.\n", 
                    current_time, running_process->pid, running_process->priority_level);
            }
        
        // 6. Handle Preemption
        } else {
            Process *higher_priority_job = get_highest_priority_job();
            if (higher_priority_job != NULL && 
                higher_priority_job->priority_level < running_process->priority_level) {
                
                printf("[Time %d] Process %d PREEMPTED by P%d from Q%d.\n", 
                    current_time, running_process->pid, higher_priority_job->pid, higher_priority_job->priority_level);
                
                // Put the running process back in its queue
                enqueue(&priority_queues[running_process->priority_level], running_process);
                
                // Dequeue and run the new higher-priority job
                running_process = dequeue(&priority_queues[higher_priority_job->priority_level]);
                running_process->state = RUNNING;
                running_process->time_in_current_queue = 0;

                if (running_process->first_run_time == -1) {
                    running_process->first_run_time = current_time;
                }
                printf("[Time %d] Process %d RUNNING from Q%d.\n", 
                    current_time, running_process->pid, running_process->priority_level);
            }
        }
        
        // 7. Update wait times for all READY processes
        update_wait_times();

        // 8. Tick the clock
        current_time++;
        
        // Safety break for runaway simulation
        if (current_time > 10000) {
            printf("Simulation timed out!\n");
            break;
        }
    }
    
    // 9. Print final statistics
    // We adjust 'current_time - 1' because the loop exits after the increment
    current_time--; // Align with final event
    print_stats();

    return 0;
}
