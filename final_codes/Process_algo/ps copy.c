/**
 * Priority Scheduling Performance Analyzer
 * Cross-platform comparison with CONSTANT processes
 * Same 10 processes every run for fair OS comparison
 * Note: Lower priority number = higher priority (1 is highest)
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
            Sleep(microseconds / 1000);  // Convert to milliseconds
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
    
    /* Priority-specific fields */
    int executed;
    
    /* Microsecond precision timings */
    long long arrival_timestamp_us;
    long long start_timestamp_us;
    long long completion_timestamp_us;
    long long execution_time_us;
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
    
    /* Priority-specific metrics */
    double priority_inversion_count;
    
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

/* FIXED: Generate 10 CONSTANT processes (same every run) */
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
        processes[i].completion_time = 0;
        processes[i].turnaround_time = 0;
        processes[i].waiting_time = 0;
        processes[i].response_time = 0;
        processes[i].start_time = 0;
        processes[i].end_time = 0;
        processes[i].arrival_timestamp_us = 0;
        processes[i].start_timestamp_us = 0;
        processes[i].completion_timestamp_us = 0;
        processes[i].execution_time_us = 0;
        processes[i].overhead_us = 0;
        processes[i].latency_us = 0;
        processes[i].executed = 0;
    }
}

/* Helper function to find the highest priority process that has arrived */
int find_highest_priority_job(int current_time) {
    int highest_priority_index = -1;
    int highest_priority = 100;  // Lower number = higher priority, so start high
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (!processes[i].executed && 
            processes[i].arrival_time <= current_time &&
            processes[i].priority < highest_priority) {
            highest_priority = processes[i].priority;
            highest_priority_index = i;
        }
    }
    
    /* If multiple processes have same priority, choose one with smaller PID */
    if (highest_priority_index != -1) {
        for (int i = 0; i < NUM_PROCESSES; i++) {
            if (!processes[i].executed && 
                processes[i].arrival_time <= current_time &&
                processes[i].priority == highest_priority &&
                processes[i].pid < processes[highest_priority_index].pid) {
                highest_priority_index = i;
            }
        }
    }
    
    return highest_priority_index;
}

/* Simulate different banking operations */
void execute_banking_operation(Process* p, int* transaction_units, int* trans_count) {
    long long sleep_time_us = p->burst_time * 1000;  // Convert ms to us
    
    switch(p->operation) {
        case TRANSACTION_PROCESSING:
            // Simulate transaction processing
            *transaction_units += (p->pid * 100) - 500;  // Deterministic change based on PID
            (*trans_count)++;
            sleep_us(sleep_time_us);
            break;
            
        case AUTHENTICATION:
            // Simulate authentication
            sleep_us(sleep_time_us * 0.8);  // Authentication is faster
            break;
            
        case LOGGING:
            // Simulate logging
            sleep_us(sleep_time_us * 0.6);  // Logging is faster
            break;
            
        case BACKGROUND_REPORTING:
            // Simulate background reporting
            sleep_us(sleep_time_us * 1.2);  // Reporting takes more time
            break;
    }
}

/* Execute Priority Scheduling algorithm */
/* Execute Priority Scheduling algorithm */
void execute_priority() {
    /* Initialize metrics */
    memset(&metrics, 0, sizeof(PerformanceMetrics));
    metrics.program_start_time_us = get_timestamp_us();
    metrics.total_transaction_units = total_transaction_units;
    metrics.transaction_count = transaction_count;
    
    /* RECORD ARRIVAL TIMESTAMPS FOR ALL PROCESSES FIRST */
    for (int i = 0; i < NUM_PROCESSES; i++) {
        processes[i].arrival_timestamp_us = metrics.program_start_time_us + 
                                            (processes[i].arrival_time * 1000000LL);  // Convert ms to us
    }
    
    int current_time = 0;
    int completed_processes = 0;
    long long total_burst_time = 0;
    long long total_idle_time = 0;
    double total_execution_time = 0;
    int priority_inversions = 0;
    int last_priority = -1;
    
    printf("Executing Priority Scheduling Algorithm...\n");
    printf("Note: Lower priority number = Higher priority (1 is highest)\n");
    printf("Execution order: ");
    
    while (completed_processes < NUM_PROCESSES) {
        int next_job_index = find_highest_priority_job(current_time);
        
        /* If no job is available, advance time */
        if (next_job_index == -1) {
            current_time++;
            total_idle_time++;
            continue;
        }
        
        /* Mark process as selected */
        Process* p = &processes[next_job_index];
        
        /* Check for priority inversion */
        if (last_priority != -1 && p->priority > last_priority) {
            priority_inversions++;
        }
        last_priority = p->priority;
        
        /* Record start time and timestamp */
        p->start_time = current_time;
        p->start_timestamp_us = get_timestamp_us();
        
        /* Print execution info */
        printf("P%d(P%d) ", p->pid, p->priority);
        
        /* Execute the process */
        execute_banking_operation(p, &metrics.total_transaction_units, &metrics.transaction_count);
        
        /* Record completion time and timestamp */
        long long completion_timestamp = get_timestamp_us();
        p->completion_timestamp_us = completion_timestamp;
        
        /* Calculate actual execution time in microseconds */
        p->execution_time_us = completion_timestamp - p->start_timestamp_us;
        
        /* Calculate overhead (difference between actual and expected time) */
        long long expected_time_us = p->burst_time * 1000;
        p->overhead_us = p->execution_time_us - expected_time_us;
        if (p->overhead_us < 0) p->overhead_us = 0;
        
        /* Calculate latency (time from arrival to start) */
        p->latency_us = p->start_timestamp_us - p->arrival_timestamp_us;
        
        /* Update times */
        p->end_time = current_time + p->burst_time;
        p->completion_time = p->end_time;
        p->turnaround_time = p->completion_time - p->arrival_time;
        p->waiting_time = p->start_time - p->arrival_time;
        p->response_time = p->start_time - p->arrival_time;
        
        /* Mark process as executed */
        p->executed = 1;
        completed_processes++;
        
        /* Move to next time */
        current_time = p->completion_time;
        total_burst_time += p->burst_time;
        total_execution_time += p->burst_time;
        
        /* Accumulate performance metrics */
        metrics.total_execution_time_us += p->execution_time_us;
        metrics.total_overhead_us += p->overhead_us;
        metrics.total_latency_us += p->latency_us;
    }
    
    printf("\n");
    
    /* Record priority inversions */
    metrics.priority_inversion_count = priority_inversions;
    
    /* Record program end time */
    metrics.program_end_time_us = get_timestamp_us();
    metrics.execution_duration_us = metrics.program_end_time_us - metrics.program_start_time_us;
    metrics.real_time_duration_us = metrics.execution_duration_us;
    
    /* Calculate final metrics */
    long long total_program_time_us = metrics.execution_duration_us;
    
    /* Calculate averages */
    double total_turnaround = 0, total_waiting = 0, total_response = 0;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        total_turnaround += processes[i].turnaround_time;
        total_waiting += processes[i].waiting_time;
        total_response += processes[i].response_time;
    }
    
    metrics.avg_turnaround_time = total_turnaround / NUM_PROCESSES;
    metrics.avg_waiting_time = total_waiting / NUM_PROCESSES;
    metrics.avg_response_time = total_response / NUM_PROCESSES;
    metrics.avg_overhead = (double)metrics.total_overhead_us / NUM_PROCESSES / 1000.0;  // in ms
    metrics.avg_latency = (double)metrics.total_latency_us / NUM_PROCESSES / 1000.0;     // in ms
    metrics.avg_execution_time = total_execution_time / NUM_PROCESSES;  // in ms
    
    /* Calculate CPU utilization */
    if (current_time > 0) {
        metrics.cpu_utilization = (double)total_burst_time * 100.0 / current_time;
    } else {
        metrics.cpu_utilization = 100.0;
    }
    
    /* Calculate throughput (processes per second) */
    metrics.throughput = (double)NUM_PROCESSES / (total_program_time_us / 1000000.0);
    
    /* Calculate scheduler and context switch overhead */
    metrics.scheduler_overhead_us = total_program_time_us - metrics.total_execution_time_us;
    if (NUM_PROCESSES > 0) {
        metrics.context_switch_overhead_us = metrics.scheduler_overhead_us / NUM_PROCESSES;
    } else {
        metrics.context_switch_overhead_us = 0;
    }
}

/* Display process execution results */
void display_process_results() {
    printf("\n=== Process Execution Results (Priority Scheduling) ===\n");
    printf("PID  Operation           Arrival  Burst  Priority  Wait  Turnaround  Response  Start(ms) End(ms)  Exec(ms)\n");
    printf("-----------------------------------------------------------------------------------------------------------\n");
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        printf("%-4d %-18s %-7d %-6d %-9d %-5d %-11d %-9d %-9lld %-9lld %-8.1f\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority,
               processes[i].waiting_time,
               processes[i].turnaround_time,
               processes[i].response_time,
               processes[i].start_timestamp_us / 1000,
               processes[i].completion_timestamp_us / 1000,
               processes[i].execution_time_us / 1000.0);
    }
    
    printf("\n=== Summary Statistics (Priority) ===\n");
    printf("Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    printf("Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    printf("Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    printf("Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    printf("Priority Inversions:      %8.0f\n", metrics.priority_inversion_count);
    printf("Final Transaction Units:  %8d\n", metrics.total_transaction_units);
    printf("Total Transactions:       %8d\n", metrics.transaction_count);
    printf("Total Execution Time:     %8lld ms\n", metrics.execution_duration_us / 1000);
    printf("Total Real Time:          %8lld ms\n", metrics.real_time_duration_us / 1000);
}

/* Display comprehensive performance metrics */
void display_performance_metrics() {
    printf("\n1. TIME METRICS (Priority Scheduling):\n");
    printf("   ----------------------------------\n");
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
    printf("   Priority Inversions:      %8.0f\n", metrics.priority_inversion_count);
    
    printf("\n3. OVERHEAD ANALYSIS:\n");
    printf("   -------------------\n");
    printf("   Total Program Time:       %8lld us\n", metrics.execution_duration_us);
    printf("   Total Execution Time:     %8lld us\n", metrics.total_execution_time_us);
    printf("   Total Overhead Time:      %8lld us\n", metrics.total_overhead_us);
    printf("   Scheduler Overhead:       %8lld us\n", metrics.scheduler_overhead_us);
    printf("   Context Switch Overhead:  %6lld us\n", metrics.context_switch_overhead_us);
    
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
    
    printf("\n6. PROCESS WORKLOAD (CONSTANT FOR ALL RUNS):\n");
    printf("   -----------------------------------------\n");
    printf("   PID  Operation           Arrival  Burst  Priority\n");
    printf("   -----------------------------------------------\n");
    for (int i = 0; i < NUM_PROCESSES; i++) {
        printf("   %-4d %-18s %-7d %-6d %-9d\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority);
    }
    printf("   Total Processes: %d | Total Burst Time: %d ms\n", 
           NUM_PROCESSES, (int)(metrics.avg_execution_time * NUM_PROCESSES));
    
    printf("\n7. PRIORITY DISTRIBUTION:\n");
    printf("   ----------------------\n");
    printf("   Priority 1 (Highest): Processes 2, 9, 10\n");
    printf("   Priority 2:           Process 7\n");
    printf("   Priority 3:           Processes 1, 4, 5, 6\n");
    printf("   Priority 4 (Lowest):  Processes 3, 8\n");
}

/* Save ALL results to output_priority.txt file */
void save_all_results_to_output_txt() {
    char filename[100];
    #ifdef _WIN32
        sprintf(filename, "priority_windows_%lld.txt", metrics.program_start_time_us);
    #else
        sprintf(filename, "priority_linux_%lld.txt", metrics.program_start_time_us);
    #endif
    
    FILE* file = fopen(filename, "w");
    if (file == NULL) {
        printf("Error: Could not create output file\n");
        return;
    }
    
    /* Save header with platform info */
    fprintf(file, "=========================================================\n");
    fprintf(file, "      PRIORITY SCHEDULING ANALYSIS - CONSTANT WORKLOAD\n");
    #ifdef _WIN32
        fprintf(file, "      Platform: WINDOWS\n");
    #else
        fprintf(file, "      Platform: LINUX/UNIX\n");
    #endif
    fprintf(file, "      Same 10 processes for fair OS comparison\n");
    fprintf(file, "      Note: Lower priority number = Higher priority\n");
    fprintf(file, "=========================================================\n\n");
    
    /* Save process execution results */
    fprintf(file, "=== Process Execution Results (Priority Scheduling) ===\n");
    fprintf(file, "PID  Operation           Arrival  Burst  Priority  Wait  Turnaround  Response  Start(ms) End(ms)  Exec(ms)\n");
    fprintf(file, "-----------------------------------------------------------------------------------------------------------\n");
    
    for (int i = 0; i < NUM_PROCESSES; i++) {
        fprintf(file, "%-4d %-18s %-7d %-6d %-9d %-5d %-11d %-9d %-9lld %-9lld %-8.1f\n",
               processes[i].pid,
               operation_to_string(processes[i].operation),
               processes[i].arrival_time,
               processes[i].burst_time,
               processes[i].priority,
               processes[i].waiting_time,
               processes[i].turnaround_time,
               processes[i].response_time,
               processes[i].start_timestamp_us / 1000,
               processes[i].completion_timestamp_us / 1000,
               processes[i].execution_time_us / 1000.0);
    }
    
    /* Save summary statistics */
    fprintf(file, "\n=== Summary Statistics (Priority) ===\n");
    fprintf(file, "Average Waiting Time:     %8.2f ms\n", metrics.avg_waiting_time);
    fprintf(file, "Average Turnaround Time:  %8.2f ms\n", metrics.avg_turnaround_time);
    fprintf(file, "Average Response Time:    %8.2f ms\n", metrics.avg_response_time);
    fprintf(file, "Average Execution Time:   %8.2f ms\n", metrics.avg_execution_time);
    fprintf(file, "Priority Inversions:      %8.0f\n", metrics.priority_inversion_count);
    fprintf(file, "Final Transaction Units:  %8d\n", metrics.total_transaction_units);
    fprintf(file, "Total Transactions:       %8d\n", metrics.transaction_count);
    fprintf(file, "Total Execution Time:     %8lld ms\n", metrics.execution_duration_us / 1000);
    fprintf(file, "Total Real Time:          %8lld ms\n", metrics.real_time_duration_us / 1000);
    
    /* Save detailed performance metrics */
    fprintf(file, "\n1. TIME METRICS (Priority Scheduling):\n");
    fprintf(file, "   ----------------------------------\n");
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
    fprintf(file, "   Priority Inversions:      %8.0f\n", metrics.priority_inversion_count);
    
    fprintf(file, "\n3. OVERHEAD ANALYSIS:\n");
    fprintf(file, "   -------------------\n");
    fprintf(file, "   Total Program Time:       %8lld us\n", metrics.execution_duration_us);
    fprintf(file, "   Total Execution Time:     %8lld us\n", metrics.total_execution_time_us);
    fprintf(file, "   Total Overhead Time:      %8lld us\n", metrics.total_overhead_us);
    fprintf(file, "   Scheduler Overhead:       %8lld us\n", metrics.scheduler_overhead_us);
    fprintf(file, "   Context Switch Overhead:  %6lld us\n", metrics.context_switch_overhead_us);
    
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
    
    fprintf(file, "\n6. CONSTANT WORKLOAD (SAME FOR ALL RUNS):\n");
    fprintf(file, "   ---------------------------------------\n");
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
    
    /* Save priority analysis */
    fprintf(file, "\n7. PRIORITY ANALYSIS:\n");
    fprintf(file, "   ------------------\n");
    fprintf(file, "   Priority Distribution:\n");
    fprintf(file, "   - Priority 1 (Highest): Processes 2, 9, 10\n");
    fprintf(file, "   - Priority 2:           Process 7\n");
    fprintf(file, "   - Priority 3:           Processes 1, 4, 5, 6\n");
    fprintf(file, "   - Priority 4 (Lowest):  Processes 3, 8\n");
    fprintf(file, "\n   Priority Scheduling Characteristics:\n");
    fprintf(file, "   - Higher priority processes execute first\n");
    fprintf(file, "   - Starvation possible for low priority processes\n");
    fprintf(file, "   - Aging can be used to prevent starvation\n");
    fprintf(file, "   - Good for real-time systems\n");
    
    /* Save cross-platform comparison notes */
    fprintf(file, "\n=== CROSS-PLATFORM COMPARISON NOTES ===\n");
    fprintf(file, "1. This workload is IDENTICAL on Windows and Linux\n");
    fprintf(file, "2. Compare these metrics between platforms:\n");
    fprintf(file, "   - Total Execution Time (us): Lower is better\n");
    fprintf(file, "   - Context Switch Overhead (us): Lower is better\n");
    fprintf(file, "   - Efficiency Ratio (%%): Higher is better\n");
    fprintf(file, "   - Priority Inversions: Lower is better\n");
    fprintf(file, "3. Priority Scheduling characteristics:\n");
    fprintf(file, "   - High priority processes get CPU first\n");
    fprintf(file, "   - Can cause starvation for low priority processes\n");
    fprintf(file, "   - Good for systems where priority matters (real-time)\n");
    fprintf(file, "4. Compare with FCFS, SJF, and RR on same platform\n");
    fprintf(file, "5. Platform with lower overhead = better scheduler efficiency\n");
    
    fclose(file);
    printf("\nResults saved to: %s\n", filename);
}

/* Main function - runs everything automatically */
int main() {
    /* Record program start time */
    program_start_time_us = get_timestamp_us();
    
    /* Display header */
    printf("=========================================================\n");
    printf("      PRIORITY SCHEDULING - CROSS-PLATFORM COMPARISON\n");
    printf("      CONSTANT WORKLOAD - 10 IDENTICAL PROCESSES\n");
    printf("      Note: Lower priority number = Higher priority (1 is highest)\n");
    printf("      Run on BOTH Windows and Linux for fair comparison\n");
    printf("=========================================================\n\n");
    
    #ifdef _WIN32
        printf("Running on: WINDOWS\n");
    #else
        printf("Running on: LINUX/UNIX\n");
    #endif
    
    /* Step 1: Generate CONSTANT processes (same every run) */
    generate_constant_processes();
    
    /* Step 2: Execute Priority scheduling */
    printf("Executing Priority Scheduling algorithm...\n");
    execute_priority();
    
    /* Step 3: Display all results */
    printf("\n");
    display_process_results();
    display_performance_metrics();
    
    /* Step 4: Save results to file with platform name */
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
        printf("   Windows: priority_windows_*.txt\n");
        printf("   Linux:   priority_linux_*.txt\n");
    #else
        printf("   Linux:   priority_linux_*.txt\n");
        printf("   Windows: priority_windows_*.txt\n");
    #endif
    printf("4. Compare Priority vs FCFS, SJF, and RR results on same OS\n");
    printf("5. Priority scheduling favors high-priority processes\n");
    printf("6. Watch for starvation of low-priority processes\n");
    printf("=========================================================\n");
    
    return 0;
}
