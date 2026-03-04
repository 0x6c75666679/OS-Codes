#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/sysinfo.h>
#include <string.h>
#include <time.h>

#define NUM_THREADS 10
#define TRANSACTION_AMOUNT 100
#define INITIAL_BALANCE 1000

// Shared balance variable
int account_balance = INITIAL_BALANCE;
// Mutex for synchronization
pthread_mutex_t balance_mutex = PTHREAD_MUTEX_INITIALIZER;

// Performance metrics structure
typedef struct {
    struct timeval creation_time;
    struct timeval start_time;
    struct timeval mutex_acquire_time;
    struct timeval end_time;
    long turnaround_time;   // us
    long waiting_time;      // us
    long response_time;     // us
    long execution_time;    // us
    long latency;          // us
    long overhead;         // us
    long mutex_wait_time;  // us
} ThreadMetrics;

ThreadMetrics metrics[NUM_THREADS];

// Global timing variables
struct timeval program_start, program_end;
long total_program_time = 0;
long total_execution_time = 0;
long total_overhead_time = 0;
long total_latency = 0;
long total_mutex_wait_time = 0;

// Function to get current time in microseconds
long get_time_us() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000L + tv.tv_usec;
}

// Function executed by each thread
void* perform_transaction_sync(void* thread_id) {
    long tid = (long)thread_id;
    int amount = TRANSACTION_AMOUNT;
    
    // Record thread start time
    gettimeofday(&metrics[tid].start_time, NULL);
    
    // Determine transaction type: even threads deposit, odd threads withdraw
    int is_deposit = (tid % 2 == 0);
    
    // Lock the mutex before accessing shared balance
    gettimeofday(&metrics[tid].mutex_acquire_time, NULL);
    pthread_mutex_lock(&balance_mutex);
    
    printf("Thread %ld: Started - Current Balance: %d | ", tid, account_balance);
    
    if (is_deposit) {
        printf("Operation: Deposit %d\n", amount);
        // Simulate processing time
        usleep(1000 + (rand() % 2000)); // 1-3ms
        account_balance += amount;
    } else {
        printf("Operation: Withdraw %d\n", amount);
        usleep(500 + (rand() % 1500)); // 0.5-2ms
        if (account_balance >= amount) {
            account_balance -= amount;
        } else {
            printf("Thread %ld: Insufficient funds!\n", tid);
        }
    }
    
    // Display intermediate balance after transaction
    printf("Thread %ld: Completed - New Balance: %d\n", tid, account_balance);
    
    // Unlock the mutex
    pthread_mutex_unlock(&balance_mutex);
    
    // Record thread end time
    gettimeofday(&metrics[tid].end_time, NULL);
    
    pthread_exit(NULL);
}

void calculate_metrics() {
    long total_turnaround = 0;
    long total_waiting = 0;
    long total_response = 0;
    long total_exec = 0;
    long total_lat = 0;
    long total_overhead = 0;
    long total_mutex_wait = 0;
    
    for (int i = 0; i < NUM_THREADS; i++) {
        // Calculate mutex wait time
        metrics[i].mutex_wait_time = 
            (metrics[i].mutex_acquire_time.tv_sec - metrics[i].start_time.tv_sec) * 1000000L +
            (metrics[i].mutex_acquire_time.tv_usec - metrics[i].start_time.tv_usec);
        
        // Calculate individual metrics
        metrics[i].turnaround_time = 
            (metrics[i].end_time.tv_sec - metrics[i].creation_time.tv_sec) * 1000000L +
            (metrics[i].end_time.tv_usec - metrics[i].creation_time.tv_usec);
        
        metrics[i].waiting_time = 
            (metrics[i].start_time.tv_sec - metrics[i].creation_time.tv_sec) * 1000000L +
            (metrics[i].start_time.tv_usec - metrics[i].creation_time.tv_usec);
        
        metrics[i].response_time = metrics[i].waiting_time;
        
        metrics[i].execution_time = 
            (metrics[i].end_time.tv_sec - metrics[i].start_time.tv_sec) * 1000000L +
            (metrics[i].end_time.tv_usec - metrics[i].start_time.tv_usec);
        
        metrics[i].latency = metrics[i].waiting_time;
        
        metrics[i].overhead = metrics[i].turnaround_time - metrics[i].execution_time;
        
        // Accumulate totals
        total_turnaround += metrics[i].turnaround_time;
        total_waiting += metrics[i].waiting_time;
        total_response += metrics[i].response_time;
        total_exec += metrics[i].execution_time;
        total_lat += metrics[i].latency;
        total_overhead += metrics[i].overhead;
        total_mutex_wait += metrics[i].mutex_wait_time;
    }
    
    total_program_time = 
        (program_end.tv_sec - program_start.tv_sec) * 1000000L +
        (program_end.tv_usec - program_start.tv_usec);
    
    total_execution_time = total_exec;
    total_overhead_time = total_overhead;
    total_latency = total_lat;
    total_mutex_wait_time = total_mutex_wait;
    
    // Get system information
    struct sysinfo sys_info;
    sysinfo(&sys_info);
    
    printf("\n=== PERFORMANCE METRICS ===\n");
    printf("1. TIME METRICS:\n");
    printf("   -----------------\n");
    printf("   Average Turnaround Time: %8.2f ms\n", total_turnaround / (NUM_THREADS * 1000.0));
    printf("   Average Waiting Time:    %8.2f ms\n", total_waiting / (NUM_THREADS * 1000.0));
    printf("   Average Response Time:   %8.2f ms\n", total_response / (NUM_THREADS * 1000.0));
    printf("   Average Execution Time:  %8.2f ms\n", total_exec / (NUM_THREADS * 1000.0));
    printf("   Average Latency:         %8.2f ms\n", total_lat / (NUM_THREADS * 1000.0));
    printf("   Average Overhead:        %8.2f ms\n", total_overhead / (NUM_THREADS * 1000.0));
    printf("   Average Mutex Wait Time: %8.2f ms\n", total_mutex_wait / (NUM_THREADS * 1000.0));
    
    printf("\n2. SYSTEM PERFORMANCE:\n");
    printf("   --------------------\n");
    printf("   CPU Utilization:       %8.2f %%\n", 
           (total_execution_time * 100.0) / total_program_time);
    printf("   Throughput:            %8.2f processes/second\n", 
           (NUM_THREADS * 1000000.0) / total_program_time);
    printf("   Mutex Contention:      %8.2f %%\n", 
           (total_mutex_wait_time * 100.0) / total_program_time);
    
    printf("\n3. OVERHEAD ANALYSIS:\n");
    printf("   -------------------\n");
    printf("   Total Program Time:    %8ld us\n", total_program_time);
    printf("   Total Execution Time:  %8ld us\n", total_execution_time);
    printf("   Total Overhead Time:   %8ld us\n", total_overhead_time);
    printf("   Total Mutex Wait Time: %8ld us\n", total_mutex_wait_time);
    printf("   Scheduler Overhead:    %8ld us\n", total_program_time - total_execution_time);
    printf("   Per-process Overhead:  %8.2f us\n", total_overhead_time / (float)NUM_THREADS);
    
    printf("\n4. MICROSECOND TIMINGS:\n");
    printf("   ---------------------\n");
    printf("   Total Latency:        %8ld us\n", total_latency);
    printf("   Program Start:        %8ld us (absolute)\n", get_time_us() - total_program_time);
    printf("   Program End:          %8ld us (absolute)\n", get_time_us());
    printf("   Execution Duration:   %8ld us\n", total_program_time);
    printf("   Real Time Duration:   %8ld us\n", total_program_time);
    printf("   Efficiency Ratio:     %8.2f %%\n", 
           (total_execution_time * 100.0) / total_program_time);
    
    printf("\n5. PLATFORM INFORMATION:\n");
    printf("   ----------------------\n");
    printf("   Platform:                Linux\n");
    printf("   CPU Cores:               %d\n", get_nprocs());
    printf("   Total RAM:               %ld MB\n", sys_info.totalram / (1024 * 1024));
    printf("   Synchronization:         Mutex Lock\n");
    
    printf("\n6. THREAD DETAILS:\n");
    printf("   ----------------\n");
    for (int i = 0; i < NUM_THREADS; i++) {
        printf("   Thread %d: Turnaround=%6.2fms, Exec=%6.2fms, MutexWait=%6.2fms\n",
               i, metrics[i].turnaround_time/1000.0, 
               metrics[i].execution_time/1000.0,
               metrics[i].mutex_wait_time/1000.0);
    }
}

int main() {
    pthread_t threads[NUM_THREADS];
    int rc;
    long t;
    
    // Seed random number generator
    srand(time(NULL));
    
    printf("=== BANK TRANSACTION SIMULATION (With Mutex Synchronization) ===\n");
    printf("Initial Account Balance: %d\n", INITIAL_BALANCE);
    printf("Transaction Amount: %d\n", TRANSACTION_AMOUNT);
    printf("Number of Threads: %d\n\n", NUM_THREADS);
    
    // Record program start time
    gettimeofday(&program_start, NULL);
    
    // Create threads
    for (t = 0; t < NUM_THREADS; t++) {
        gettimeofday(&metrics[t].creation_time, NULL);
        rc = pthread_create(&threads[t], NULL, perform_transaction_sync, (void*)t);
        if (rc) {
            printf("ERROR: return code from pthread_create() is %d\n", rc);
            exit(-1);
        }
    }
    
    // Wait for all threads to complete
    for (t = 0; t < NUM_THREADS; t++) {
        pthread_join(threads[t], NULL);
    }
    
    // Record program end time
    gettimeofday(&program_end, NULL);
    
    // Destroy mutex
    pthread_mutex_destroy(&balance_mutex);
    
    // Calculate expected balance
    int expected_balance = INITIAL_BALANCE;
    
    printf("\n=== FINAL RESULTS ===\n");
    printf("Final Account Balance: %d\n", account_balance);
    printf("Expected Balance: %d\n", expected_balance);
    
    if (account_balance == expected_balance) {
        printf("RESULT: CORRECT (Mutex synchronization successful)\n");
    } else {
        printf("RESULT: INCORRECT (Unexpected error)\n");
    }
    
    // Calculate and display performance metrics
    calculate_metrics();
    
    pthread_exit(NULL);
}
