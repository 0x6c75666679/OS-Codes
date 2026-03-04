/**
 * Round Robin (RR) Scheduling Performance Analyzer
 * Cross-platform comparison with CONSTANT processes
 * Same 10 processes every run for fair OS comparison
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Platform-specific headers */
#ifdef _WIN32
    #include <windows.h>
    #include <sys/timeb.h>
    #define THREAD_RETURN unsigned __stdcall
    #define THREAD_TYPE HANDLE
    #define MUTEX_TYPE HANDLE
    
    /* Windows high-resolution timer */
    long long get_timestamp_us() {
        LARGE_INTEGER frequency;
        LARGE_INTEGER counter;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&counter);
        return (counter.QuadPart * 1000000) / frequency.QuadPart;
    }
    
    void sleep_us(long long microseconds) {
        if (microseconds >= 1000) {
            Sleep(microseconds / 1000);
        }
    }
#else
    #include <unistd.h>
    #include <pthread.h>
    #include <sys/time.h>
    #include <sys/sysinfo.h>
    #define THREAD_RETURN void*
    #define THREAD_TYPE pthread_t
    #define MUTEX_TYPE pthread_mutex_t
    
    /* Linux high-resolution timer */
    long long get_timestamp_us() {
        struct timeval tv;
        gettimeofday(&tv, NULL);
        return (long long)tv.tv_sec * 1000000 + tv.tv_usec;
    }
    
    void sleep_us(long long microseconds) {
        if (microseconds > 0) {
            usleep(microseconds);
        }
    }
#endif

/* Constants */
#define NUM_PROCESSES 10
#define TIME_QUANTUM 4

/* Process types */
typedef enum {
    TRANSACTION_PROCESSING,
    AUTHENTICATION,
    LOGGING,
    BACKGROUND_REPORTING
} OperationType;

/* Process Control Block with timing metrics */
typedef struct {
    int pid;
    int arrival_time;
    int burst_time;
    int priority;
    OperationType operation;
    int completion_time;
    int turnaround_time;
    int waiting_time;
    int response_time;
    int start_time;
    int end_time;
    
    /* RR specific fields */
    int remaining_time;
    int first_execution;
    int context_switches;
    
    /* Microsecond precision timings */
    long long arrival_timestamp_us;
    long long start_timestamp_us;
    long long completion_timestamp_us;
    long long total_execution_time_us;
    long long overhead_us;
    long long latency_us;
} Process;

/* Performance Metrics Structure */
typedef struct {
    /* Time Metrics */
    double avg_turnaround_time;
    double avg_waiting_time;
    double avg_response_time;
    double avg_latency;
    double avg_overhead;
    double avg_execution_time;
    
    /* System Performance */
    double cpu_utilization;
    double throughput;
    
    /* RR Specific Metrics */
    int time_quantum;
    int total_context_switches;
    double avg_context_switches;
    double quantum_utilization;
    
    /* Timing Metrics */
    long long total_execution_time_us;
    long long total_overhead_us;
    long long total_latency_us;
    long long scheduler_overhead_us;
    long long context_switch_overhead_us;
    long long program_start_time_us;
    long long program_end_time_us;
    long long execution_duration_us;
    long long real_time_duration_us;
    
    /* Process Statistics */
    int total_transaction_units;
    int transaction_count;
} PerformanceMetrics;

/* Global variables */
Process processes[NUM_PROCESSES];
PerformanceMetrics metrics;
long long program_start_time_us;
int total_transaction_units = 1000;
int transaction_count = 0;
int time_quantum = TIME_QUANTUM;

/* Function to convert operation type to string */
const char* operation_to_string(OperationType op) {
    switch(op) {
        case TRANSACTION_PROCESSING: return "Transaction";
        case AUTHENTICATION: return "Authentication";
        case LOGGING: return "Logging";
        case BACKGROUND_REPORTING: return "Reporting";
        default: return "Unknown";
    }
}

/* Generate 10 CONSTANT processes (SAME as FCFS/SJF/Priority) */
void generate_constant_processes() {
    /* Process 1: Transaction - Arrives early, short burst */
    processes[0].pid = 1;
    processes[0].arrival_time = 0;
    processes[0].burst_time = 4;
    processes[0].priority = 3;
    processes[0].operation = TRANSACTION_PROCESSING;
    
    /* Process 2: Authentication - Arrives early, medium burst */
    processes[1].pid = 2;
    processes[1].arrival_time = 0;
    processes[1].burst_time = 4;
    processes[1].priority = 1;
    processes[1].operation = AUTHENTICATION;
    
    /* Process 3: Reporting - Arrives slightly later, short burst */
    processes[2].pid = 3;
    processes[2].arrival_time = 1;
    processes[2].burst_time = 2;
    processes[2].priority = 4;
    processes[2].operation = BACKGROUND_REPORTING;
    
    /* Process 4: Logging - Arrives early, long burst */
    processes[3].pid = 4;
    processes[3].arrival_time = 1;
    processes[3].burst_time = 4;
    processes[3].priority = 3;
    processes[3].operation = LOGGING;
    
    /* Process 5: Authentication - Arrives early, very short burst */
    processes[4].pid = 5;
    processes[4].arrival_time = 1;
    processes[4].burst_time = 1;
    processes[4].priority = 3;
    processes[4].operation = AUTHENTICATION;
    
    /* Process 6: Authentication - Arrives mid, medium burst */
    processes[5].pid = 6;
    processes[5].arrival_time = 2;
    processes[5].burst_time = 2;
    processes[5].priority = 3;
    processes[5].operation = AUTHENTICATION;
    
    /* Process 7: Reporting - Arrives mid, medium burst */
    processes[6].pid = 7;
    processes[6].arrival_time = 2;
    processes[6].burst_time = 3;
    processes[6].priority = 2;
    processes[6].operation = BACKGROUND_REPORTING;
    
    /* Process 8: Logging - Arrives mid, long burst */
    processes[7].pid = 8;
    processes[7].arrival_time = 2;
    processes[7].burst_time = 5;
    processes[7].priority = 4;
    processes[7].operation = LOGGING;
    
    /* Process 9: Transaction - Arrives late, medium burst */
    processes[8].pid = 9;
    processes[8].arrival_time = 3;
    processes[8].burst_time = 3;
    processes[8].priority = 1;
    processes[8].operation = TRANSACTION_PROCESSING;
    
    /* Process 10: Logging - Arrives late, short burst */
    processes[9].pid = 10;
    processes[9].arrival_time = 3;
    processes[9].burst_time = 1;
    processes[9].priority = 1;
    processes[9].operation = LOGGING;
    
    /* Initialize all timing fields to 0 */
    for (int i = 0; i < NUM_PROCESSES; i++) {
        processes[i].remaining_time = processes[i].burst_time;
        processes[i].first_execution = 1;
        processes[i].context_switches = 0;
        processes[i].completion_time = 0;
        processes[i].turnaround_time = 0;
        processes[i].waiting_time = 0;
        processes[i].response_time = -1;
        processes[i].start_time = -1;
        processes[i].end_time = 0;
        processes[i].arrival_timestamp_us = 0;
        processes[i].start_timestamp_us = 0;
        processes[i].completion_timestamp_us = 0;
        processes[i].total_execution_time_us = 0;
        processes[i].overhead_us = 0;
        processes[i].latency_us = 0;
    }
}

/* Circular Queue for Round Robin */
typedef struct {
    Process* items[NUM_PROCESSES * 2];
    int front;
    int rear;
    int size;
} Queue;

void queue_init(Queue* q) {
    q->front = 0;
    q->rear = -1;
    q->size = 0;
}

int queue_is_empty(Queue* q) {
    return q->size == 0;
}

int queue_is_full(Queue* q) {
    return q->size == (NUM_PROCESSES * 2);
}

void enqueue(Queue* q, Process* process) {
    if (!queue_is_full(q)) {
        q->rear = (q->rear + 1) % (NUM_PROCESSES * 2);
        q->items[q->rear] = process;
        q->size++;
    }
}

Process* dequeue(Queue* q) {
    if (!queue_is_empty(q)) {
        Process* process = q->items[q->front];
        q->front = (q->front + 1) % (NUM_PROCESSES * 2);
        q->size--;
        return process;
    }
    return NULL;
}

/* Simulate banking operation for a time slice */
void execute_banking_operation_slice(Process* p, int slice_time, int* transaction_units, int* trans_count) {
    long long sleep_time_us = slice_time * 1000;
    
    /* Record start time if first execution */
    if (p->first_execution) {
        p->start_timestamp_us = get_timestamp_us();
        p->first_execution = 0;
    }
    
    switch(p->operation) {
        case TRANSACTION_PROCESSING:
            if (slice_time > 0) {
                *transaction_units += (p->pid * 100) - 500;
                (*trans_count)++;
            }
            sleep_us(sleep_time_us);
            break;
            
        case AUTHENTICATION:
            sleep_us(sleep_time_us * 0.8);
            break;
            
        case LOGGING:
            sleep_us(sleep_time_us * 0.6);
            break;
            
        case BACKGROUND_REPORTING:
            sleep_us(sleep_time_us * 1.2);
            break;
    }
    
    /* Accumulate execution time */
    p->total_execution_time_us += sleep_time_us;
    p->context_switches++;
}

/* Execute Round Robin scheduling algorithm */
void execute_round_robin() {
    /* Initialize metrics */
    memset(&metrics, 0, sizeof(PerformanceMetrics));
    metrics.program_start_time_us = get_timestamp_us();
    metrics.total_transaction_units = total_transaction_units;
    metrics.transaction_count = transaction_count;
    metrics.time_quantum = time_quantum;
    
    /* Initialize ready queue */
    Queue ready_queue;
    queue_init(&ready_queue);
    
    int current_time = 0;
    int completed = 0;
    long long total_burst_time = 0;
    long long total_idle_time = 0;
    double total_execution_time = 0;
    Process* current_process = NULL;
    int quantum_remaining = 0;
    int total_context_switches = 0;
    
    printf("Executing Round Robin Scheduling (Time Quantum: %d ms)...\n", time_quantum);
    
    while (completed < NUM_PROCESSES) {
        /* Add arriving processes to queue */
        for (int i = 0; i < NUM_PROCESSES; i++) {
            if (processes[i].arrival_time == current_time && processes[i].remaining_time > 0) {
                processes[i].arrival_timestamp_us = metrics.program_start_time_us + (current_time * 1000);
                enqueue(&ready_queue, &processes[i]);
            }
        }
        
        /* If current process finished or quantum expired */
        if (current_process != NULL) {
            if (current_process->remaining_time <= 0) {
                /* Process completed */
                current_process->completion_time = current_time;
                current_process->end_time = current_time;
                current_process->completion_timestamp_us = get_timestamp_us();
                current_process->turnaround_time = current_process->completion_time - current_process->arrival_time;
                current_process->waiting_time = current_process->turnaround_time - current_process->burst_time;
                
                /* Calculate overhead */
                long long expected_time_us = current_process->burst_time * 1000;
                current_process->overhead_us = current_process->total_execution_time_us - expected_time_us;
                if (current_process->overhead_us < 0) current_process->overhead_us = 0;
                
                /* Calculate latency */
                if (current_process->start_timestamp_us > 0) {
                    current_process->latency_us = current_process->start_timestamp_us - current_process->arrival_timestamp_us;
                }
                
                completed++;
                current_process = NULL;
                quantum_remaining = 0;
            } else if (quantum_remaining <= 0) {
                /* Quantum expired, put back in queue */
                enqueue(&ready_queue, current_process);
                current_process = NULL;
                quantum_remaining = 0;
                total_context_switches++;
            }
        }
        
        /* If no process running, get next from queue */
        if (current_process == NULL && !queue_is_empty(&ready_queue)) {
            current_process = dequeue(&ready_queue);
            quantum_remaining = time_quantum;
            total_context_switches++;
            
            /* Set response time if first time */
            if (current_process->response_time == -1) {
                current_process->response_time = current_time - current_process->arrival_time;
                current_process->start_time = current_time;
            }
        }
        
        /* Execute current process for 1 time unit */
        if (current_process != NULL) {
            /* Execute for 1ms slice */
            int slice = (current_process->remaining_time < 1) ? current_process->remaining_time : 1;
            slice = (slice < 1) ? 1 : slice;
            
            execute_banking_operation_slice(current_process, slice, 
                                          &metrics.total_transaction_units, 
                                          &metrics.transaction_count);
            
            current_process->remaining_time--;
            quantum_remaining--;
            total_burst_time++;
            total_execution_time++;
            
            /* Update waiting times for other ready processes */
            for (int i = 0; i < ready_queue.size; i++) {
                int index = (ready_queue.front + i) % (NUM_PROCESSES * 2);
                ready_queue.items[index]->waiting_time++;
            }
        } else {
            /* CPU idle */
            total_idle_time++;
        }
        
        current_time++;
    }
    
    metrics.total_context_switches = total_context_switches;
    metrics.avg_context_switches = (double)total_context_switches / NUM_PROCESSES;
    
    /* Record program end time */
    metrics.program_end_time_us = get_timestamp_us();
    metrics.execution_duration_us = metrics.program_end_time_us - metrics.program_start_time_us;
    metrics.real_time_duration_us = metrics.execution_duration_us;
    
    /* Calculate final metrics */
    long long total_program_time_us = metrics.execution_duration_us;
    
    /* Calculate averages and totals */
    double total_turnaround = 0, total_waiting = 0, total_response = 0;
    long long total_latency = 0, total_overhead = 0, total_exec_us = 0;
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        total_turnaround += processes[i].turnaround_time;
        total_waiting += processes[i].waiting_time;
        total_response += processes[i].response_time;
        total_latency += processes[i].latency_us;
        total_overhead += processes[i].overhead_us;
        total_exec_us += processes[i].total_execution_time_us;
    }
    
    metrics.avg_turnaround_time = total_turnaround / NUM_PROCESSES;
    metrics.avg_waiting_time = total_waiting / NUM_PROCESSES;
    metrics.avg_response_time = total_response / NUM_PROCESSES;
    metrics.avg_overhead = (double)total_overhead / NUM_PROCESSES / 1000.0;
    metrics.avg_latency = (double)total_latency / NUM_PROCESSES / 1000.0;
    metrics.avg_execution_time = total_execution_time / NUM_PROCESSES;
    metrics.total_execution_time_us = total_exec_us;
    metrics.total_overhead_us = total_overhead;
    metrics.total_latency_us = total_latency;
    
    /* Calculate CPU utilization */
    if (current_time > 0) {
        metrics.cpu_utilization = (double)(current_time - total_idle_time) * 100.0 / current_time;
    } else {
        metrics.cpu_utilization = 100.0;
    }
    
    /* Calculate quantum utilization */
    int total_time_slices = current_time - total_idle_time;
    if (total_time_slices > 0) {
        metrics.quantum_utilization = (double)(total_burst_time) * 100.0 / total_time_slices;
    } else {
        metrics.quantum_utilization = 100.0;
    }
    
    /* Calculate throughput */
    metrics.throughput = (double)NUM_PROCESSES / (total_program_time_us / 1000000.0);
    
    /* Calculate scheduler overhead */
    metrics.scheduler_overhead_us = total_program_time_us - metrics.total_execution_time_us;
    if (metrics.total_context_switches > 0) {
        metrics.context_switch_overhead_us = metrics.scheduler_overhead_us / metrics.total_context_switches;
    } else {
        metrics.context_switch_overhead_us = 0;
    }
}

/* Display process execution results */
void display_process_results() {
    printf("\n=== Process Execution Results (Round Robin - Quantum: %d ms) ===\n", time_quantum);
    printf("PID  Operation           Arrival  Burst  Priority  Wait  Turnaround  Response  ContextSw  Start  End\n");
    printf("----------------------------------------------------------------------------------------------------\n");
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        printf("%-4d %-18s %-7d %-6d %-9d %-5d %-11d %-9d %-10d %-5d %-5d\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority,
               processes[i].waiting_time,
               processes[i].turnaround_time,
               processes[i].response_time,
               processes[i].context_switches,
               processes[i].start_time,
               processes[i].completion_time);
    }
    
    printf("\n=== Summary Statistics (Round Robin) ===\n");
    printf("Time Quantum:             %8d ms\n", time_quantum);
    printf("Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    printf("Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    printf("Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    printf("Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    printf("Total Context Switches:   %8d\n", metrics.total_context_switches);
    printf("Avg Context Switches:     %8.2f\n", metrics.avg_context_switches);
    printf("Quantum Utilization:      %8.2f %%\n", metrics.quantum_utilization);
    printf("Final Transaction Units:  %8d\n", metrics.total_transaction_units);
    printf("Total Transactions:       %8d\n", metrics.transaction_count);
    printf("Total Execution Time:     %8lld ms\n", metrics.execution_duration_us / 1000);
    printf("Total Real Time:          %8lld ms\n", metrics.real_time_duration_us / 1000);
}

/* Display comprehensive performance metrics */
void display_performance_metrics() {
    printf("\n1. TIME METRICS:\n");
    printf("   -----------------\n");
    printf("   Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    printf("   Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    printf("   Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    printf("   Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    printf("   Average Latency:          %8.2f ms\n", metrics.avg_latency);
    printf("   Average Overhead:         %8.2f ms\n", metrics.avg_overhead);
    
    printf("\n2. SYSTEM PERFORMANCE:\n");
    printf("   --------------------\n");
    printf("   CPU Utilization:          %8.2f %%\n", metrics.cpu_utilization);
    printf("   Throughput:               %8.2f processes/second\n", metrics.throughput);
    printf("   Quantum Utilization:      %8.2f %%\n", metrics.quantum_utilization);
    
    printf("\n3. OVERHEAD ANALYSIS:\n");
    printf("   -------------------\n");
    printf("   Total Program Time:       %8lld us\n", metrics.execution_duration_us);
    printf("   Total Execution Time:     %8lld us\n", metrics.total_execution_time_us);
    printf("   Total Overhead Time:      %8lld us\n", metrics.total_overhead_us);
    printf("   Scheduler Overhead:       %8lld us\n", metrics.scheduler_overhead_us);
    printf("   Context Switches:         %8d\n", metrics.total_context_switches);
    printf("   Per-switch Overhead:      %8lld us\n", metrics.context_switch_overhead_us);
    
    printf("\n4. MICROSECOND TIMINGS:\n");
    printf("   ---------------------\n");
    printf("   Total Latency:           %8lld us\n", metrics.total_latency_us);
    printf("   Program Start:           %8lld us (absolute)\n", metrics.program_start_time_us);
    printf("   Program End:             %8lld us (absolute)\n", metrics.program_end_time_us);
    printf("   Execution Duration:      %8lld us\n", metrics.execution_duration_us);
    printf("   Real Time Duration:      %8lld us\n", metrics.real_time_duration_us);
    printf("   Efficiency Ratio:        %8.2f %%\n", 
           (double)metrics.total_execution_time_us * 100.0 / metrics.real_time_duration_us);
    
    printf("\n5. PLATFORM INFORMATION:\n");
    printf("   ----------------------\n");
    #ifdef _WIN32
        printf("   Platform:                Windows\n");
        SYSTEM_INFO sysInfo;
        GetSystemInfo(&sysInfo);
        printf("   CPU Cores:               %d\n", sysInfo.dwNumberOfProcessors);
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);
        printf("   Total RAM:               %lld MB\n", memInfo.ullTotalPhys / (1024 * 1024));
    #else
        printf("   Platform:                Linux/Unix\n");
        printf("   CPU Cores:               %ld\n", sysconf(_SC_NPROCESSORS_ONLN));
        struct sysinfo memInfo;
        sysinfo(&memInfo);
        printf("   Total RAM:               %ld MB\n", (memInfo.totalram * memInfo.mem_unit) / (1024 * 1024));
    #endif
    
    printf("\n6. ROUND ROBIN SPECIFIC METRICS:\n");
    printf("   -----------------------------\n");
    printf("   Time Quantum Size:         %8d ms\n", metrics.time_quantum);
    printf("   Total Time Units:          %8lld\n", metrics.execution_duration_us / 1000);
    printf("   Context Switch Frequency:  %8.2f switches/sec\n", 
           (double)metrics.total_context_switches / (metrics.execution_duration_us / 1000000.0));
    
    /* Calculate FCFS comparison */
    double fcfs_avg_wait = 0;
    int fcfs_time = 0;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        int start = (fcfs_time > processes[i].arrival_time) ? fcfs_time : processes[i].arrival_time;
        fcfs_avg_wait += (start - processes[i].arrival_time);
        fcfs_time = start + processes[i].burst_time;
    }
    fcfs_avg_wait /= NUM_PROCESSES;
    
    printf("\n   Comparison with FCFS:\n");
    printf("   - Average Wait (RR):     %8.2f ms\n", metrics.avg_waiting_time);
    printf("   - Average Wait (FCFS):   %8.2f ms\n", fcfs_avg_wait);
    printf("   - Difference:            %8.2f ms\n", metrics.avg_waiting_time - fcfs_avg_wait);
    
    /* Processes completing in one quantum */
    int completes_in_one_quantum = 0;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (processes[i].burst_time <= time_quantum) {
            completes_in_one_quantum++;
        }
    }
    
    printf("\n   Quantum Analysis:\n");
    printf("   - Processes in 1 quantum: %d/%d\n", completes_in_one_quantum, NUM_PROCESSES);
    printf("   - Quantum Efficiency:     %.2f %%\n", metrics.quantum_utilization);
}

/* Save ALL results to platform-specific file */
void save_all_results_to_output_txt() {
    char filename[100];
    #ifdef _WIN32
        sprintf(filename, "rr_windows_%lld.txt", metrics.program_start_time_us);
    #else
        sprintf(filename, "rr_linux_%lld.txt", metrics.program_start_time_us);
    #endif
    
    FILE* file = fopen(filename, "w");
    if (file == NULL) {
        printf("Error: Could not create output file\n");
        return;
    }
    
    /* Save header with platform info */
    fprintf(file, "=========================================================\n");
    fprintf(file, "      ROUND ROBIN SCHEDULING ANALYSIS - CONSTANT WORKLOAD\n");
    #ifdef _WIN32
        fprintf(file, "      Platform: WINDOWS\n");
    #else
        fprintf(file, "      Platform: LINUX/UNIX\n");
    #endif
    fprintf(file, "      Time Quantum: %d ms\n", time_quantum);
    fprintf(file, "      Same 10 processes as FCFS/SJF/Priority for fair comparison\n");
    fprintf(file, "=========================================================\n\n");
    
    /* Save process execution results */
    fprintf(file, "=== Process Execution Results (Round Robin - Quantum: %d ms) ===\n", time_quantum);
    fprintf(file, "PID  Operation           Arrival  Burst  Priority  Wait  Turnaround  Response  ContextSw  Start  End\n");
    fprintf(file, "----------------------------------------------------------------------------------------------------\n");
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        fprintf(file, "%-4d %-18s %-7d %-6d %-9d %-5d %-11d %-9d %-10d %-5d %-5d\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority,
               processes[i].waiting_time,
               processes[i].turnaround_time,
               processes[i].response_time,
               processes[i].context_switches,
               processes[i].start_time,
               processes[i].completion_time);
    }
    
    /* Save summary statistics */
    fprintf(file, "\n=== Summary Statistics (Round Robin) ===\n");
    fprintf(file, "Time Quantum:             %8d ms\n", time_quantum);
    fprintf(file, "Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    fprintf(file, "Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    fprintf(file, "Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    fprintf(file, "Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    fprintf(file, "Total Context Switches:   %8d\n", metrics.total_context_switches);
    fprintf(file, "Avg Context Switches:     %8.2f\n", metrics.avg_context_switches);
    fprintf(file, "Quantum Utilization:      %8.2f %%\n", metrics.quantum_utilization);
    fprintf(file, "Final Transaction Units:  %8d\n", metrics.total_transaction_units);
    fprintf(file, "Total Transactions:       %8d\n", metrics.transaction_count);
    fprintf(file, "Total Execution Time:     %8lld ms\n", metrics.execution_duration_us / 1000);
    fprintf(file, "Total Real Time:          %8lld ms\n", metrics.real_time_duration_us / 1000);
    
    /* Save detailed performance metrics */
    fprintf(file, "\n1. TIME METRICS:\n");
    fprintf(file, "   -----------------\n");
    fprintf(file, "   Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    fprintf(file, "   Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    fprintf(file, "   Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    fprintf(file, "   Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    fprintf(file, "   Average Latency:          %8.2f ms\n", metrics.avg_latency);
    fprintf(file, "   Average Overhead:         %8.2f ms\n", metrics.avg_overhead);
    
    fprintf(file, "\n2. SYSTEM PERFORMANCE:\n");
    fprintf(file, "   --------------------\n");
    fprintf(file, "   CPU Utilization:          %8.2f %%\n", metrics.cpu_utilization);
    fprintf(file, "   Throughput:               %8.2f processes/second\n", metrics.throughput);
    fprintf(file, "   Quantum Utilization:      %8.2f %%\n", metrics.quantum_utilization);
    
    fprintf(file, "\n3. OVERHEAD ANALYSIS:\n");
    fprintf(file, "   -------------------\n");
    fprintf(file, "   Total Program Time:       %8lld us\n", metrics.execution_duration_us);
    fprintf(file, "   Total Execution Time:     %8lld us\n", metrics.total_execution_time_us);
    fprintf(file, "   Total Overhead Time:      %8lld us\n", metrics.total_overhead_us);
    fprintf(file, "   Scheduler Overhead:       %8lld us\n", metrics.scheduler_overhead_us);
    fprintf(file, "   Context Switches:         %8d\n", metrics.total_context_switches);
    fprintf(file, "   Per-switch Overhead:      %8lld us\n", metrics.context_switch_overhead_us);
    
    fprintf(file, "\n4. MICROSECOND TIMINGS:\n");
    fprintf(file, "   ---------------------\n");
    fprintf(file, "   Total Latency:           %8lld us\n", metrics.total_latency_us);
    fprintf(file, "   Program Start:           %8lld us (absolute)\n", metrics.program_start_time_us);
    fprintf(file, "   Program End:             %8lld us (absolute)\n", metrics.program_end_time_us);
    fprintf(file, "   Execution Duration:      %8lld us\n", metrics.execution_duration_us);
    fprintf(file, "   Real Time Duration:      %8lld us\n", metrics.real_time_duration_us);
    fprintf(file, "   Efficiency Ratio:        %8.2f %%\n", 
           (double)metrics.total_execution_time_us * 100.0 / metrics.real_time_duration_us);
    
    fprintf(file, "\n5. PLATFORM INFORMATION:\n");
    fprintf(file, "   ----------------------\n");
    #ifdef _WIN32
        fprintf(file, "   Platform:                Windows\n");
        SYSTEM_INFO sysInfo;
        GetSystemInfo(&sysInfo);
        fprintf(file, "   CPU Cores:               %d\n", sysInfo.dwNumberOfProcessors);
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);
        fprintf(file, "   Total RAM:               %lld MB\n", memInfo.ullTotalPhys / (1024 * 1024));
    #else
        fprintf(file, "   Platform:                Linux/Unix\n");
        fprintf(file, "   CPU Cores:               %ld\n", sysconf(_SC_NPROCESSORS_ONLN));
        struct sysinfo memInfo;
        sysinfo(&memInfo);
        fprintf(file, "   Total RAM:               %ld MB\n", (memInfo.totalram * memInfo.mem_unit) / (1024 * 1024));
    #endif
    
    fprintf(file, "\n6. CONSTANT WORKLOAD (SAME as FCFS/SJF/Priority):\n");
    fprintf(file, "   -----------------------------------------------\n");
    fprintf(file, "   PID  Operation           Arrival  Burst  Priority\n");
    fprintf(file, "   -----------------------------------------------\n");
    for (int i = 0; i < NUM_PROCESSES; i++) {
        fprintf(file, "   %-4d %-18s %-7d %-6d %-9d\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority);
    }
    
    /* Calculate algorithm comparisons */
    double fcfs_avg_wait = 0;
    int fcfs_time = 0;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        int start = (fcfs_time > processes[i].arrival_time) ? fcfs_time : processes[i].arrival_time;
        fcfs_avg_wait += (start - processes[i].arrival_time);
        fcfs_time = start + processes[i].burst_time;
    }
    fcfs_avg_wait /= NUM_PROCESSES;
    
    fprintf(file, "\n7. ROUND ROBIN CHARACTERISTICS:\n");
    fprintf(file, "   ----------------------------\n");
    fprintf(file, "   Time Quantum: %d ms\n", time_quantum);
    fprintf(file, "   Total Context Switches: %d\n", metrics.total_context_switches);
    fprintf(file, "   Context Switch Overhead: %lld us per switch\n", metrics.context_switch_overhead_us);
    
    fprintf(file, "\n   Comparison with FCFS for Same Workload:\n");
    fprintf(file, "   Algorithm       Avg Wait(ms)  Context Switches  Overhead\n");
    fprintf(file, "   ------------------------------------------------------\n");
    fprintf(file, "   FCFS            %12.2f  %15d  Low\n", fcfs_avg_wait, 0);
    fprintf(file, "   Round Robin     %12.2f  %15d  High\n", 
           metrics.avg_waiting_time, metrics.total_context_switches);
    
    fprintf(file, "\n   Round Robin Analysis:\n");
    fprintf(file, "   - Advantages: Excellent fairness, good response time\n");
    fprintf(file, "   - Disadvantages: High context switching overhead\n");
    fprintf(file, "   - Best for: Time-sharing systems, interactive applications\n");
    fprintf(file, "   - Quantum Size Analysis: %d ms is ", time_quantum);
    
    int short_processes = 0;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (processes[i].burst_time <= time_quantum) {
            short_processes++;
        }
    }
    
    if (short_processes >= NUM_PROCESSES / 2) {
        fprintf(file, "appropriate (most processes complete in 1 quantum)\n");
    } else {
        fprintf(file, "small (many processes need multiple quanta)\n");
    }
    
    /* Cross-platform comparison notes */
    fprintf(file, "\n=== CROSS-PLATFORM COMPARISON NOTES ===\n");
    fprintf(file, "1. This EXACT same workload used for all scheduling algorithms\n");
    fprintf(file, "2. Compare Windows vs Linux Round Robin performance:\n");
    fprintf(file, "   - Context switch overhead (lower = better)\n");
    fprintf(file, "   - Total execution time (lower = better)\n");
    fprintf(file, "   - Efficiency ratio (higher = better)\n");
    fprintf(file, "3. Lower platform with lower overhead = better RR implementation\n");
    
    fclose(file);
    printf("\nResults saved to: %s\n", filename);
}

/* Main function - runs everything automatically */
int main() {
    /* Record program start time */
    program_start_time_us = get_timestamp_us();
    
    /* Display header */
    printf("=========================================================\n");
    printf("      ROUND ROBIN SCHEDULING - CROSS-PLATFORM COMPARISON\n");
    printf("      CONSTANT WORKLOAD - 10 IDENTICAL PROCESSES\n");
    printf("      Time Quantum: %d ms\n", time_quantum);
    printf("      Same workload as FCFS/SJF/Priority\n");
    printf("=========================================================\n\n");
    
    #ifdef _WIN32
        printf("Running on: WINDOWS\n");
    #else
        printf("Running on: LINUX/UNIX\n");
    #endif
    
    printf("Program Start Time: %lld us\n", program_start_time_us);
    
    /* Generate constant processes */
    printf("\nGenerating 10 CONSTANT processes for fair comparison...\n");
    generate_constant_processes();
    
    /* Display the constant workload */
    printf("\n=== CONSTANT WORKLOAD (Same on Windows and Linux) ===\n");
    printf("PID  Operation           Arrival  Burst  Priority\n");
    printf("-------------------------------------------------\n");
    for (int i = 0; i < NUM_PROCESSES; i++) {
        printf("%-4d %-18s %-7d %-6d %-9d\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority);
    }
    
    /* Execute Round Robin scheduling */
    printf("\nExecuting Round Robin scheduling algorithm...\n");
    execute_round_robin();
    
    /* Display all results */
    printf("\n");
    display_process_results();
    display_performance_metrics();
    
    /* Save results to file */
    printf("\n");
    save_all_results_to_output_txt();
    
    /* Display footer with comparison instructions */
    long long program_end_time_us = get_timestamp_us();
    long long total_program_duration = program_end_time_us - program_start_time_us;
    
    printf("\n=========================================================\n");
    printf("Total Program Duration:   %lld microseconds\n", total_program_duration);
    printf("Execution Efficiency:     %.2f %%\n", 
           (double)metrics.total_execution_time_us * 100.0 / total_program_duration);
    printf("\n=== COMPARISON INSTRUCTIONS ===\n");
    printf("1. Run this EXACT same program on Windows\n");
    printf("2. Run this EXACT same program on Linux\n");
    printf("3. Compare output files:\n");
    #ifdef _WIN32
        printf("   Windows: rr_windows_*.txt\n");
        printf("   Linux:   rr_linux_*.txt\n");
    #else
        printf("   Linux:   rr_linux_*.txt\n");
        printf("   Windows: rr_windows_*.txt\n");
    #endif
    printf("4. Lower context switch overhead = Better OS scheduler\n");
    printf("=========================================================\n");
    
    return 0;
}
