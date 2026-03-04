#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/shm.h>
#include <sys/ipc.h>
#include <sys/wait.h>
#include <sys/sysinfo.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <semaphore.h>

#define NUM_PROCESSES 10
#define TRANSACTION_AMOUNT 100
#define INITIAL_BALANCE 1000
#define SHM_KEY 12345
#define SEM_NAME "/bank_sem_sync"

// Shared memory structure
typedef struct {
    int account_balance;
    struct timeval start_times[NUM_PROCESSES];
    struct timeval end_times[NUM_PROCESSES];
    struct timeval creation_times[NUM_PROCESSES];
    struct timeval sem_acquire_times[NUM_PROCESSES];
    int completed[NUM_PROCESSES];
} SharedData;

// Performance metrics structure
typedef struct {
    struct timeval creation_time;
    struct timeval start_time;
    struct timeval sem_acquire_time;
    struct timeval end_time;
    long turnaround_time;
    long waiting_time;
    long response_time;
    long execution_time;
    long latency;
    long overhead;
    long sem_wait_time;
} ProcessMetrics;

// Global variables
SharedData *shared_data;
sem_t *semaphore;
struct timeval program_start, program_end;
ProcessMetrics metrics[NUM_PROCESSES];

// Function to get current time in microseconds
long get_time_us() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000L + tv.tv_usec;
}

// Function to perform transaction (child process)
void perform_transaction_sync(int process_id) {
    int amount = TRANSACTION_AMOUNT;
    int is_deposit = (process_id % 2 == 0);
    
    // Record process start time
    gettimeofday(&shared_data->start_times[process_id], NULL);
    
    // Wait for semaphore
    gettimeofday(&shared_data->sem_acquire_times[process_id], NULL);
    sem_wait(semaphore);
    
    printf("Process %d (PID: %d): Started - Balance: %d | ", 
           process_id, getpid(), shared_data->account_balance);
    
    if (is_deposit) {
        printf("Operation: Deposit %d\n", amount);
        usleep(1000 + (rand() % 2000));
        shared_data->account_balance += amount;
    } else {
        printf("Operation: Withdraw %d\n", amount);
        usleep(500 + (rand() % 1500));
        if (shared_data->account_balance >= amount) {
            shared_data->account_balance -= amount;
        } else {
            printf("Process %d: Insufficient funds!\n", process_id);
        }
    }
    
    printf("Process %d: Completed - New Balance: %d\n", 
           process_id, shared_data->account_balance);
    
    // Release semaphore
    sem_post(semaphore);
    
    // Record process end time
    gettimeofday(&shared_data->end_times[process_id], NULL);
    shared_data->completed[process_id] = 1;
    
    exit(0);
}

// Function to calculate and display metrics
void calculate_metrics() {
    long total_turnaround = 0;
    long total_waiting = 0;
    long total_response = 0;
    long total_exec = 0;
    long total_lat = 0;
    long total_overhead = 0;
    long total_sem_wait = 0;
    
    // Calculate metrics for each process
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (!shared_data->completed[i]) continue;
        
        // Calculate semaphore wait time
        metrics[i].sem_wait_time = 
            (shared_data->sem_acquire_times[i].tv_sec - shared_data->start_times[i].tv_sec) * 1000000L +
            (shared_data->sem_acquire_times[i].tv_usec - shared_data->start_times[i].tv_usec);
        
        metrics[i].turnaround_time = 
            (shared_data->end_times[i].tv_sec - shared_data->creation_times[i].tv_sec) * 1000000L +
            (shared_data->end_times[i].tv_usec - shared_data->creation_times[i].tv_usec);
        
        metrics[i].waiting_time = 
            (shared_data->start_times[i].tv_sec - shared_data->creation_times[i].tv_sec) * 1000000L +
            (shared_data->start_times[i].tv_usec - shared_data->creation_times[i].tv_usec);
        
        metrics[i].response_time = metrics[i].waiting_time;
        
        metrics[i].execution_time = 
            (shared_data->end_times[i].tv_sec - shared_data->start_times[i].tv_sec) * 1000000L +
            (shared_data->end_times[i].tv_usec - shared_data->start_times[i].tv_usec);
        
        metrics[i].latency = metrics[i].waiting_time;
        metrics[i].overhead = metrics[i].turnaround_time - metrics[i].execution_time;
        
        total_turnaround += metrics[i].turnaround_time;
        total_waiting += metrics[i].waiting_time;
        total_response += metrics[i].response_time;
        total_exec += metrics[i].execution_time;
        total_lat += metrics[i].latency;
        total_overhead += metrics[i].overhead;
        total_sem_wait += metrics[i].sem_wait_time;
    }
    
    long total_program_time = 
        (program_end.tv_sec - program_start.tv_sec) * 1000000L +
        (program_end.tv_usec - program_start.tv_usec);
    
    // Get system information
    struct sysinfo sys_info;
    sysinfo(&sys_info);
    
    printf("\n=== IPC PERFORMANCE METRICS (With Semaphore Sync) ===\n");
    printf("1. TIME METRICS:\n");
    printf("   -----------------\n");
    printf("   Avg Turnaround Time:    %8.2f ms\n", total_turnaround / (NUM_PROCESSES * 1000.0));
    printf("   Avg Waiting Time:       %8.2f ms\n", total_waiting / (NUM_PROCESSES * 1000.0));
    printf("   Avg Response Time:      %8.2f ms\n", total_response / (NUM_PROCESSES * 1000.0));
    printf("   Avg Execution Time:     %8.2f ms\n", total_exec / (NUM_PROCESSES * 1000.0));
    printf("   Avg Latency:            %8.2f ms\n", total_lat / (NUM_PROCESSES * 1000.0));
    printf("   Avg Overhead:           %8.2f ms\n", total_overhead / (NUM_PROCESSES * 1000.0));
    printf("   Avg Semaphore Wait:     %8.2f ms\n", total_sem_wait / (NUM_PROCESSES * 1000.0));
    
    printf("\n2. SYSTEM PERFORMANCE:\n");
    printf("   --------------------\n");
    float cpu_util = (total_exec * 100.0) / total_program_time;
    if (cpu_util > 100.0) cpu_util = 100.0;
    printf("   CPU Utilization:        %8.2f %%\n", cpu_util);
    printf("   Throughput:             %8.2f processes/sec\n", 
           (NUM_PROCESSES * 1000000.0) / total_program_time);
    printf("   Semaphore Contention:   %8.2f %%\n", 
           (total_sem_wait * 100.0) / total_program_time);
    printf("   IPC Efficiency:         %8.2f %%\n", 
           (total_exec * 100.0) / (total_exec + total_sem_wait));
    
    printf("\n3. IPC OVERHEAD ANALYSIS:\n");
    printf("   -----------------------\n");
    printf("   Total Program Time:     %8ld us\n", total_program_time);
    printf("   Total Execution Time:   %8ld us\n", total_exec);
    printf("   Total Overhead Time:    %8ld us\n", total_overhead);
    printf("   Total Semaphore Wait:   %8ld us\n", total_sem_wait);
    printf("   Process Creation Time:  %8ld us\n", total_waiting);
    printf("   IPC Communication Cost: %8.2f us/proc\n", 
           (total_overhead - total_waiting) / (float)NUM_PROCESSES);
    printf("   Semaphore Overhead:     %8.2f us/proc\n", total_sem_wait / (float)NUM_PROCESSES);
    
    printf("\n4. SYNCHRONIZATION METRICS:\n");
    printf("   -------------------------\n");
    printf("   Critical Section Time:  %8.2f ms\n", total_exec / 1000.0);
    printf("   Waiting Time for Sem:   %8.2f ms\n", total_sem_wait / 1000.0);
    printf("   Synchronization Ratio:  %8.2f %%\n", 
           (total_sem_wait * 100.0) / (total_exec + total_sem_wait));
    printf("   Serial Execution Ratio: %8.2f %%\n", 
           (total_exec * 100.0) / total_program_time);
    
    printf("\n5. MICROSECOND TIMINGS:\n");
    printf("   ---------------------\n");
    printf("   Total Latency:         %8ld us\n", total_lat);
    printf("   Program Start:         %8ld us\n", get_time_us() - total_program_time);
    printf("   Program End:           %8ld us\n", get_time_us());
    printf("   Semaphore Wait Total:  %8ld us\n", total_sem_wait);
    printf("   Real Duration:         %8ld us\n", total_program_time);
    printf("   Efficiency Ratio:      %8.2f %%\n", (total_exec * 100.0) / total_program_time);
    
    printf("\n6. PLATFORM & IPC INFO:\n");
    printf("   ---------------------\n");
    printf("   Platform:               Linux\n");
    printf("   IPC Method:             Shared Memory + Semaphores\n");
    printf("   CPU Cores:              %d\n", get_nprocs());
    printf("   Total RAM:              %ld MB\n", sys_info.totalram / (1024 * 1024));
    printf("   Process Count:          %d\n", NUM_PROCESSES);
    printf("   Synchronization:        POSIX Semaphore\n");
    printf("   Data Integrity:         Guaranteed\n");
    
    printf("\n7. PROCESS DETAILS:\n");
    printf("   -----------------\n");
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (shared_data->completed[i]) {
            printf("   Proc %d: Turnaround=%6.2fms, Exec=%6.2fms, SemWait=%6.2fms\n",
                   i, metrics[i].turnaround_time/1000.0,
                   metrics[i].execution_time/1000.0,
                   metrics[i].sem_wait_time/1000.0);
        }
    }
}

int main() {
    pid_t pids[NUM_PROCESSES];
    int shm_id;
    
    // Seed random number generator
    srand(time(NULL));
    
    printf("=== IPC BANK SIMULATION (Shared Memory - Semaphore Sync) ===\n");
    printf("Initial Balance: %d | Transaction: %d | Processes: %d\n\n",
           INITIAL_BALANCE, TRANSACTION_AMOUNT, NUM_PROCESSES);
    
    // Record program start time
    gettimeofday(&program_start, NULL);
    
    // Create/initialize semaphore
    sem_unlink(SEM_NAME);  // Remove if exists
    semaphore = sem_open(SEM_NAME, O_CREAT | O_EXCL, 0644, 1);
    if (semaphore == SEM_FAILED) {
        perror("sem_open failed");
        exit(1);
    }
    
    // Create shared memory
    shm_id = shmget(SHM_KEY, sizeof(SharedData), IPC_CREAT | 0666);
    if (shm_id < 0) {
        perror("shmget failed");
        sem_close(semaphore);
        sem_unlink(SEM_NAME);
        exit(1);
    }
    
    // Attach shared memory
    shared_data = (SharedData*)shmat(shm_id, NULL, 0);
    if (shared_data == (void*)-1) {
        perror("shmat failed");
        sem_close(semaphore);
        sem_unlink(SEM_NAME);
        exit(1);
    }
    
    // Initialize shared data
    shared_data->account_balance = INITIAL_BALANCE;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        shared_data->completed[i] = 0;
    }
    
    // Create child processes
    for (int i = 0; i < NUM_PROCESSES; i++) {
        gettimeofday(&shared_data->creation_times[i], NULL);
        
        pids[i] = fork();
        
        if (pids[i] < 0) {
            perror("fork failed");
            sem_close(semaphore);
            sem_unlink(SEM_NAME);
            exit(1);
        }
        
        if (pids[i] == 0) {
            // Child process
            perform_transaction_sync(i);
        }
    }
    
    // Parent process: wait for all children
    for (int i = 0; i < NUM_PROCESSES; i++) {
        waitpid(pids[i], NULL, 0);
    }
    
    // Record program end time
    gettimeofday(&program_end, NULL);
    
    // Calculate expected balance
    int expected_balance = INITIAL_BALANCE;
    
    printf("\n=== FINAL RESULTS ===\n");
    printf("Final Account Balance: %d\n", shared_data->account_balance);
    printf("Expected Balance: %d\n", expected_balance);
    
    if (shared_data->account_balance == expected_balance) {
        printf("RESULT: CORRECT (Semaphore synchronization successful)\n");
    } else {
        printf("RESULT: INCORRECT (Unexpected error)\n");
    }
    
    // Calculate and display metrics
    calculate_metrics();
    
    // Cleanup
    shmdt(shared_data);
    shmctl(shm_id, IPC_RMID, NULL);
    sem_close(semaphore);
    sem_unlink(SEM_NAME);
    
    return 0;
}
