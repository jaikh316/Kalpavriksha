
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>

#define MAX_PROCESS_NAME 50
#define INITIAL_HASH_CAPACITY 16
#define HASH_LOAD_FACTOR 0.70

#define NO_IO -1
#define NO_COMPLETION_TIME -1

typedef enum {
    READY,
    RUNNING,
    WAITING,
    TERMINATED
} ProcessState;

typedef struct Process {
    char name[MAX_PROCESS_NAME];
    int pid;
    int total_cpu_burst;
    int io_start;
    int io_duration;
    int executed_cpu;
    int remaining_io;
    int completion_time;
    bool io_started;
    ProcessState state;
} Process;

typedef struct QueueNode {
    Process *process;
    struct QueueNode *next;
} QueueNode;

typedef struct {
    QueueNode *front;
    QueueNode *rear;
    int size;
} Queue;

typedef struct {
    int key;
    Process *value;
    bool occupied;
} HashEntry;

typedef struct {
    HashEntry *entries;
    size_t capacity;
    size_t size;
} HashMap;

typedef struct {
    int pid;
    int kill_time;
    bool applied;
} KillEvent;

void initialize_queue(Queue *queue) {
    queue->front = NULL;
    queue->rear = NULL;
    queue->size = 0;
}

bool enqueue(Queue *queue, Process *process) {
    QueueNode *new_node = malloc(sizeof(QueueNode));

    if (new_node == NULL) {
        return false;
    }

    new_node->process = process;
    new_node->next = NULL;

    if (queue->rear == NULL) {
        queue->front = new_node;
        queue->rear = new_node;
    } else {
        queue->rear->next = new_node;
        queue->rear = new_node;
    }

    queue->size++;
    return true;
}

Process *dequeue(Queue *queue) {
    if (queue->front == NULL) {
        return NULL;
    }

    QueueNode *removed_node = queue->front;
    Process *process = removed_node->process;

    queue->front = removed_node->next;

    if (queue->front == NULL) {
        queue->rear = NULL;
    }

    free(removed_node);
    queue->size--;

    return process;
}

bool remove_from_queue(Queue *queue, int pid) {
    QueueNode *current_node = queue->front;
    QueueNode *previous_node = NULL;

    while (current_node != NULL) {
        if (current_node->process->pid == pid) {
            if (previous_node == NULL) {
                queue->front = current_node->next;
            } else {
                previous_node->next = current_node->next;
            }

            if (current_node == queue->rear) {
                queue->rear = previous_node;
            }

            free(current_node);
            queue->size--;

            return true;
        }

        previous_node = current_node;
        current_node = current_node->next;
    }

    return false;
}

void clear_queue(Queue *queue) {
    while (queue->front != NULL) {
        dequeue(queue);
    }
}

void enqueue_or_exit(Queue *queue, Process *process) {
    if (!enqueue(queue, process)) {
        fprintf(stderr, "Memory allocation failed while enqueueing.\n");
        exit(EXIT_FAILURE);
    }
}

size_t hash_pid(int pid, size_t capacity) {
    unsigned int hash_value = (unsigned int)pid;

    hash_value ^= hash_value >> 16;
    hash_value *= 0x7feb352dU;
    hash_value ^= hash_value >> 15;

    return hash_value % capacity;
}

bool initialize_hashmap(HashMap *map, size_t capacity) {
    map->entries = calloc(capacity, sizeof(HashEntry));

    if (map->entries == NULL) {
        return false;
    }

    map->capacity = capacity;
    map->size = 0;

    return true;
}

bool hashmap_insert(HashMap *map, Process *process) {
    size_t starting_index = hash_pid(process->pid, map->capacity);

    for (size_t probe_index = 0;
         probe_index < map->capacity;
         probe_index++) {

        size_t current_index =
            (starting_index + probe_index) % map->capacity;

        HashEntry *entry = &map->entries[current_index];

        if (!entry->occupied) {
            entry->key = process->pid;
            entry->value = process;
            entry->occupied = true;
            map->size++;

            return true;
        }

        if (entry->key == process->pid) {
            return false;
        }
    }

    return false;
}

Process *hashmap_search(HashMap *map, int pid) {
    size_t starting_index = hash_pid(pid, map->capacity);

    for (size_t probe_index = 0; probe_index < map->capacity; probe_index++) {
        size_t current_index = (starting_index + probe_index) % map->capacity;

        HashEntry *entry = &map->entries[current_index];
        if (!entry->occupied) {
            return NULL;
        }

        if (entry->key == pid) {
            return entry->value;
        }
    }

    return NULL;
}

void destroy_hashmap(HashMap *map) {
    free(map->entries);

    map->entries = NULL;
    map->capacity = 0;
    map->size = 0;
}

bool parse_io_value(const char *input, int *value) {
    if (strcmp(input, "-") == 0) {
        *value = NO_IO;
        return true;
    }

    char *end_pointer;
    errno = 0;

    long parsed_value = strtol(input, &end_pointer, 10);

    if (errno != 0 ||
        *end_pointer != '\0' ||
        parsed_value < 0 ||
        parsed_value > INT_MAX) {
        return false;
    }

    *value = (int)parsed_value;
    return true;
}

bool initialize_processes(
    Process **processes,
    int process_count,
    HashMap *process_map,
    Queue *ready_queue
) {
    for (int process_index = 0;
         process_index < process_count;
         process_index++) {

        char process_name[MAX_PROCESS_NAME];
        char io_start_input[32];
        char io_duration_input[32];

        int pid;
        int cpu_burst;
        int io_start;
        int io_duration;

        printf("\nEnter details for process %d:\n",
               process_index + 1);

        printf("Name PID CPU_Burst IO_Start IO_Duration\n");

        if (scanf("%49s %d %d %31s %31s",
                  process_name,
                  &pid,
                  &cpu_burst,
                  io_start_input,
                  io_duration_input) != 5) {
            printf("Invalid process input.\n");
            return false;
        }

        if (!parse_io_value(io_start_input, &io_start) ||
            !parse_io_value(io_duration_input, &io_duration)) {
            printf("Invalid I/O values.\n");
            return false;
        }

        if (io_start == 0 && io_duration == 0) {
            io_start = NO_IO;
            io_duration = NO_IO;
        }

        if (pid < 0 || cpu_burst <= 0) {
            printf("PID must be non-negative and CPU burst must be positive.\n");
            return false;
        }

        if ((io_start == NO_IO && io_duration != NO_IO) ||
            (io_start != NO_IO && io_duration == NO_IO)) {
            printf("Both I/O values must be '-' or numeric.\n");
            return false;
        }

        if (io_start != NO_IO &&
            (io_start <= 0 ||
             io_start >= cpu_burst ||
             io_duration <= 0)) {
            printf("Invalid I/O configuration.\n");
            return false;
        }

        Process *new_process = calloc(1, sizeof(Process));

        if (new_process == NULL) {
            printf("Memory allocation failed.\n");
            return false;
        }

        strcpy(new_process->name, process_name);

        new_process->pid = pid;
        new_process->total_cpu_burst = cpu_burst;
        new_process->io_start = io_start;
        new_process->io_duration = io_duration;
        new_process->executed_cpu = 0;
        new_process->remaining_io = 0;
        new_process->completion_time = NO_COMPLETION_TIME;
        new_process->io_started = false;
        new_process->state = READY;

        processes[process_index] = new_process;

        if (!hashmap_insert(process_map, new_process)) {
            printf("Duplicate PID or HashMap insertion failed.\n");
            return false;
        }

        enqueue_or_exit(ready_queue, new_process);
    }

    return true;
}

bool initialize_kill_events(
    KillEvent *kill_events,
    int kill_count,
    HashMap *process_map
) {
    for (int event_index = 0;
         event_index < kill_count;
         event_index++) {

        char command[16];
        int pid;
        int kill_time;

        printf("\nEnter kill event %d (KILL PID TIME):\n",
               event_index + 1);

        if (scanf("%15s %d %d",
                  command,
                  &pid,
                  &kill_time) != 3) {
            printf("Invalid kill event input.\n");
            return false;
        }

        if (strcmp(command, "KILL") != 0 || kill_time < 0) {
            printf("Invalid KILL command.\n");
            return false;
        }

        if (hashmap_search(process_map, pid) == NULL) {
            printf("PID %d does not exist.\n", pid);
            return false;
        }

        kill_events[event_index].pid = pid;
        kill_events[event_index].kill_time = kill_time;
        kill_events[event_index].applied = false;
    }

    return true;
}

void terminate_process(
    Process *process,
    int current_time,
    Process **running_process,
    Queue *ready_queue,
    Queue *waiting_queue,
    Queue *terminated_queue
) {
    if (process == NULL || process->state == TERMINATED) {
        return;
    }

    if (process->state == READY) {
        remove_from_queue(ready_queue, process->pid);
    }

    if (process->state == WAITING) {
        remove_from_queue(waiting_queue, process->pid);
    }

    if (*running_process == process) {
        *running_process = NULL;
    }

    process->state = TERMINATED;
    process->completion_time = current_time;

    enqueue_or_exit(terminated_queue, process);
}

void process_kill_events(
    KillEvent *kill_events,
    int kill_count,
    int current_time,
    HashMap *process_map,
    Process **running_process,
    Queue *ready_queue,
    Queue *waiting_queue,
    Queue *terminated_queue,
    int *terminated_count
) {
    for (int event_index = 0;
         event_index < kill_count;
         event_index++) {

        KillEvent *event = &kill_events[event_index];

        if (event->applied || event->kill_time != current_time) {
            continue;
        }

        event->applied = true;

        Process *process = hashmap_search(process_map, event->pid);

        if (process == NULL || process->state == TERMINATED) {
            continue;
        }

        printf("[TIME %d] KILL: PID %d (%s)\n",
               current_time,
               process->pid,
               process->name);

        terminate_process(
            process,
            current_time,
            running_process,
            ready_queue,
            waiting_queue,
            terminated_queue
        );

        (*terminated_count)++;
    }
}

void update_io_operations(
    Queue *waiting_queue,
    Queue *ready_queue,
    int waiting_process_count,
    int current_time
) {
    for (int process_index = 0;
         process_index < waiting_process_count;
         process_index++) {

        Process *process = dequeue(waiting_queue);

        if (process == NULL) {
            break;
        }

        process->remaining_io--;

        if (process->remaining_io == 0) {
            process->state = READY;

            printf("[TIME %d] IO COMPLETED: PID %d (%s)\n",
                   current_time + 1,
                   process->pid,
                   process->name);

            enqueue_or_exit(ready_queue, process);
        } else {
            enqueue_or_exit(waiting_queue, process);
        }
    }
}

void start_io_operation(
    Process *process,
    Queue *waiting_queue,
    int current_time
) {
    process->io_started = true;
    process->remaining_io = process->io_duration;
    process->state = WAITING;

    printf("[TIME %d] IO STARTED: PID %d (%s), Duration: %d\n",
           current_time + 1,
           process->pid,
           process->name,
           process->io_duration);

    enqueue_or_exit(waiting_queue, process);
}

void run_scheduler(
    int process_count,
    HashMap *process_map,
    KillEvent *kill_events,
    int kill_count,
    Queue *ready_queue,
    Queue *waiting_queue,
    Queue *terminated_queue
) {
    int current_time = 0;
    int terminated_count = 0;

    Process *running_process = NULL;

    printf("\n========== SCHEDULER STARTED ==========\n");

    while (terminated_count < process_count) {

        process_kill_events(
            kill_events,
            kill_count,
            current_time,
            process_map,
            &running_process,
            ready_queue,
            waiting_queue,
            terminated_queue,
            &terminated_count
        );

        if (running_process == NULL) {
            running_process = dequeue(ready_queue);

            if (running_process != NULL) {
                running_process->state = RUNNING;

                printf("[TIME %d] CPU DISPATCH: PID %d (%s)\n",
                       current_time,
                       running_process->pid,
                       running_process->name);
            }
        }

        int waiting_process_count = waiting_queue->size;

        if (running_process != NULL) {
            running_process->executed_cpu++;

            printf("[TIME %d-%d] CPU EXECUTION: PID %d (%s), "
                   "CPU Used: %d/%d\n",
                   current_time,
                   current_time + 1,
                   running_process->pid,
                   running_process->name,
                   running_process->executed_cpu,
                   running_process->total_cpu_burst);
        } else {
            printf("[TIME %d-%d] CPU IDLE\n",
                   current_time,
                   current_time + 1);
        }

        update_io_operations(
            waiting_queue,
            ready_queue,
            waiting_process_count,
            current_time
        );

        if (running_process != NULL) {
            Process *current_process = running_process;

            if (current_process->executed_cpu ==
                current_process->total_cpu_burst) {

                printf("[TIME %d] PROCESS COMPLETED: PID %d (%s)\n",
                       current_time + 1,
                       current_process->pid,
                       current_process->name);

                terminate_process(
                    current_process,
                    current_time + 1,
                    &running_process,
                    ready_queue,
                    waiting_queue,
                    terminated_queue
                );

                terminated_count++;

            } else if (!current_process->io_started &&
                       current_process->io_start != NO_IO &&
                       current_process->executed_cpu ==
                       current_process->io_start) {

                start_io_operation(
                    current_process,
                    waiting_queue,
                    current_time
                );

                running_process = NULL;
            }
        }

        current_time++;
    }

    printf("\n========== SCHEDULER COMPLETED ==========\n");
}

void display_statistics(
    Process **processes,
    int process_count,
    int has_kill_events
) {
    printf("\n================ FINAL PROCESS STATISTICS ================\n\n");

    if (has_kill_events) {
        printf("%-8s %-15s %-8s %-8s %-15s %-12s %-10s\n",
               "PID", "Name", "CPU", "IO", "Status",
               "Turnaround", "Waiting");
    } else {
        printf("%-8s %-15s %-8s %-8s %-15s %-10s\n",
               "PID", "Name", "CPU", "IO",
               "Turnaround", "Waiting");
    }

    printf("----------------------------------------------------------------"
           "----------------\n");

    for (int process_index = 0;
         process_index < process_count;
         process_index++) {

        Process *process = processes[process_index];

        int total_io_time =
            process->io_duration == NO_IO
            ? 0
            : process->io_duration;

        if (process->state == TERMINATED &&
            process->completion_time >= 0 &&
            process->executed_cpu < process->total_cpu_burst) {

            if (has_kill_events) {
                printf("%-8d %-15s %-8d %-8d %-15s %-12s %-10s\n",
                       process->pid,
                       process->name,
                       process->total_cpu_burst,
                       total_io_time,
                       "KILLED",
                       "-",
                       "-");
            }

        } else {
            int turnaround_time = process->completion_time;
            int waiting_time =
                turnaround_time - process->total_cpu_burst;

            if (has_kill_events) {
                printf("%-8d %-15s %-8d %-8d %-15s %-12d %-10d\n",
                       process->pid,
                       process->name,
                       process->total_cpu_burst,
                       total_io_time,
                       "OK",
                       turnaround_time,
                       waiting_time);
            } else {
                printf("%-8d %-15s %-8d %-8d %-15d %-10d\n",
                       process->pid,
                       process->name,
                       process->total_cpu_burst,
                       total_io_time,
                       turnaround_time,
                       waiting_time);
            }
        }
    }

    printf("\n===========================================================\n");
}

int main(void) {
    int process_count;
    int kill_count;

    printf("============================================\n");
    printf(" FCFS - OS PROCESS SCHEDULING SIMULATOR\n");
    printf("============================================\n");

    printf("\nEnter number of processes: ");

    if (scanf("%d", &process_count) != 1 || process_count <= 0) {
        printf("Invalid process count.\n");
        return EXIT_FAILURE;
    }

    Process **processes =
        calloc((size_t)process_count, sizeof(Process *));

    if (processes == NULL) {
        printf("Memory allocation failed.\n");
        return EXIT_FAILURE;
    }

    Queue ready_queue;
    Queue waiting_queue;
    Queue terminated_queue;

    initialize_queue(&ready_queue);
    initialize_queue(&waiting_queue);
    initialize_queue(&terminated_queue);

    size_t hashmap_capacity = INITIAL_HASH_CAPACITY;

    while ((double)process_count / hashmap_capacity > HASH_LOAD_FACTOR) {
        hashmap_capacity *= 2;
    }

    HashMap process_map;

    if (!initialize_hashmap(&process_map, hashmap_capacity)) {
        printf("HashMap initialization failed.\n");
        free(processes);
        return EXIT_FAILURE;
    }

    printf("\nEnter process details in the format:\n");
    printf("Name PID CPU_Burst IO_Start IO_Duration\n");
    printf("Use - - or 0 0 when a process has no I/O operation.\n");

    if (!initialize_processes(
            processes,
            process_count,
            &process_map,
            &ready_queue)) {
        goto cleanup;
    }

    printf("\nEnter number of KILL events: ");

    if (scanf("%d", &kill_count) != 1 || kill_count < 0) {
        printf("Invalid kill event count.\n");
        goto cleanup;
    }

    KillEvent *kill_events = NULL;

    if (kill_count > 0) {
        kill_events =
            calloc((size_t)kill_count, sizeof(KillEvent));

        if (kill_events == NULL) {
            printf("Kill event allocation failed.\n");
            goto cleanup;
        }

        if (!initialize_kill_events(
                kill_events,
                kill_count,
                &process_map)) {
            free(kill_events);
            goto cleanup;
        }
    }

    run_scheduler(
        process_count,
        &process_map,
        kill_events,
        kill_count,
        &ready_queue,
        &waiting_queue,
        &terminated_queue
    );

    display_statistics(
        processes,
        process_count,
        kill_count > 0
    );

    free(kill_events);

cleanup:

    clear_queue(&ready_queue);
    clear_queue(&waiting_queue);
    clear_queue(&terminated_queue);

    destroy_hashmap(&process_map);

    for (int process_index = 0; process_index < process_count; process_index++) {
        free(processes[process_index]);
    }

    free(processes);

    return EXIT_SUCCESS;
}
