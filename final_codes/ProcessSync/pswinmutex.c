#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <time.h>
#include <psapi.h>

#pragma comment(lib, "psapi.lib")

#define NUM_THREADS 10
#define TRANSACTION_AMOUNT 100
#define INITIAL_BALANCE 1000

// Shared balance variable
int account_balance = INITIAL_BALANCE;
// Mutex handle
HANDLE balance_mutex;

// Performance metrics structure
typedef struct {
    LARGE_INTEGER creation_time;
    LARGE_INTEGER start_time;
    LARGE_INTEGER mutex_acquire_time;
    LARGE_INTEGER end_time;
    long long turnaround_time;   // us
    long long waiting_time;      // us
    long long response_time;     // us
    long long execution_time;    // us
    long long latency;          // us
    long long overhead;         // us
    long long mutex_wait_time;  // us
} ThreadMetrics;

ThreadMetrics metrics[NUM_THREADS];

// Global timing variables
LARGE_INTEGER frequency;
LARGE_INTEGER program_start, program_end;
long long total_program_time = 0;
long long total_execution_time = 0;
long long total_overhead_time = 0;
long long total_latency = 0;
long long total_mutex_wait_time = 0;

// Function to get current time in microseconds
long long get_time_us() {
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    return (time.QuadPart * 1000000) / frequency.QuadPart;
}

// Thread function
DWORD WINAPI perform_transaction_sync(LPVOID thread_id) {
    long tid = (long)thread_id;
    int amount = TRANSACTION_AMOUNT;
    
    // Record thread start time
    QueryPerformanceCounter(&metrics[tid].start_time);
    
    // Determine transaction type
    int is_deposit = (tid % 2 == 0);
    
    // Wait for mutex before accessing shared balance
    QueryPerformanceCounter(&metrics[tid].mutex_acquire_time);
    WaitForSingleObject(balance_mutex, INFINITE);
    
    printf("Thread %ld: Started - Current Balance: %d | ", tid, account_balance);
    
    if (is_deposit) {
        printf("Operation: Deposit %d\n", amount);
        Sleep(1 + (rand() % 3)); // 1-3ms
        account_balance += amount;
    } else {
        printf("Operation: Withdraw %d\n", amount);
        Sleep(rand() % 2); // 0-1ms
        if (account_balance >= amount) {
            account_balance -= amount;
        } else {
            printf("Thread %ld: Insufficient funds!\n", tid);
        }
    }
    
    printf("Thread %ld: Completed - New Balance: %d\n", tid, account_balance);
    
    // Release mutex
    ReleaseMutex(balance_mutex);
    
    // Record thread end time
    QueryPerformanceCounter(&metrics[tid].end_time);
    
    return 0;
}

void calculate_metrics() {
    long long total_turnaround = 0;
    long long total_waiting = 0;
    long long total_response = 0;
    long long total_exec = 0;
    long long total_lat = 0;
    long long total_overhead = 0;
    long long total_mutex_wait = 0;
    
    for (int i = 0; i < NUM_THREADS; i++) {
        // Calculate mutex wait time
        metrics[i].mutex_wait_time = 
            ((metrics[i].mutex_acquire_time.QuadPart - metrics[i].start_time.QuadPart) * 1000000) / frequency.QuadPart;
        
        // Calculate individual metrics
        metrics[i].turnaround_time = 
            ((metrics[i].end_time.QuadPart - metrics[i].creation_time.QuadPart) * 1000000) / frequency.QuadPart;
        
        metrics[i].waiting_time = 
            ((metrics[i].start_time.QuadPart - metrics[i].creation_time.QuadPart) * 1000000) / frequency.QuadPart;
        
        metrics[i].response_time = metrics[i].waiting_time;
        
        metrics[i].execution_time = 
            ((metrics[i].end_time.QuadPart - metrics[i].start_time.QuadPart) * 1000000) / frequency.QuadPart;
        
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
        ((program_end.QuadPart - program_start.QuadPart) * 1000000) / frequency.QuadPart;
    
    total_execution_time = total_exec;
    total_overhead_time = total_overhead;
    total_latency = total_lat;
    total_mutex_wait_time = total_mutex_wait;
    
    // Get system information
    SYSTEM_INFO sys_info;
    GetSystemInfo(&sys_info);
    
    MEMORYSTATUSEX mem_info;
    mem_info.dwLength = sizeof(mem_info);
    GlobalMemoryStatusEx(&mem_info);
    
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
    printf("   Total Program Time:    %8lld us\n", total_program_time);
    printf("   Total Execution Time:  %8lld us\n", total_execution_time);
    printf("   Total Overhead Time:   %8lld us\n", total_overhead_time);
    printf("   Total Mutex Wait Time: %8lld us\n", total_mutex_wait_time);
    printf("   Scheduler Overhead:    %8lld us\n", total_program_time - total_execution_time);
    printf("   Per-process Overhead:  %8.2f us\n", total_overhead_time / (float)NUM_THREADS);
    
    printf("\n4. MICROSECOND TIMINGS:\n");
    printf("   ---------------------\n");
    printf("   Total Latency:        %8lld us\n", total_latency);
    printf("   Program Start:        %8lld us (absolute)\n", get_time_us() - total_program_time);
    printf("   Program End:          %8lld us (absolute)\n", get_time_us());
    printf("   Execution Duration:   %8lld us\n", total_program_time);
    printf("   Real Time Duration:   %8lld us\n", total_program_time);
    printf("   Efficiency Ratio:     %8.2f %%\n", 
           (total_execution_time * 100.0) / total_program_time);
    
    printf("\n5. PLATFORM INFORMATION:\n");
    printf("   ----------------------\n");
    printf("   Platform:                Windows\n");
    printf("   CPU Cores:               %d\n", sys_info.dwNumberOfProcessors);
    printf("   Total RAM:               %lld MB\n", mem_info.ullTotalPhys / (1024 * 1024));
    printf("   Synchronization:         Windows Mutex\n");
    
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
    HANDLE threads[NUM_THREADS];
    DWORD thread_ids[NUM_THREADS];
    long t;
    
    // Get frequency for performance counter
    QueryPerformanceFrequency(&frequency);
    
    // Create mutex
    balance_mutex = CreateMutex(
        NULL,
        FALSE,
        NULL
    );
    
    if (balance_mutex == NULL) {
        printf("ERROR: Failed to create mutex\n");
        return 1;
    }
    
    // Seed random number generator
    srand((unsigned int)time(NULL));
    
    printf("=== BANK TRANSACTION SIMULATION (With Mutex Synchronization) ===\n");
    printf("Initial Account Balance: %d\n", INITIAL_BALANCE);
    printf("Transaction Amount: %d\n", TRANSACTION_AMOUNT);
    printf("Number of Threads: %d\n\n", NUM_THREADS);
    
    // Record program start time
    QueryPerformanceCounter(&program_start);
    
    // Create threads
    for (t = 0; t < NUM_THREADS; t++) {
        QueryPerformanceCounter(&metrics[t].creation_time);
        threads[t] = CreateThread(
            NULL,
            0,
            perform_transaction_sync,
            (LPVOID)t,
            0,
            &thread_ids[t]
        );
        
        if (threads[t] == NULL) {
            printf("ERROR: Failed to create thread %ld\n", t);
            return 1;
        }
    }
    
    // Wait for all threads to complete
    WaitForMultipleObjects(NUM_THREADS, threads, TRUE, INFINITE);
    
    // Record program end time
    QueryPerformanceCounter(&program_end);
    
    // Close thread handles
    for (t = 0; t < NUM_THREADS; t++) {
        CloseHandle(threads[t]);
    }
    
    // Close mutex handle
    CloseHandle(balance_mutex);
    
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
    
    return 0;
}
