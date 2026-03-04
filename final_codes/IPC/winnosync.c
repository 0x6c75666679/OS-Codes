#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <psapi.h>

#pragma comment(lib, "psapi.lib")

#define NUM_PROCESSES 10
#define TRANSACTION_AMOUNT 100
#define INITIAL_BALANCE 1000
#define PIPE_NAME "\\\\.\\pipe\\BankPipe"
#define SHARED_MEM_NAME "Local\\BankSharedMem"

// Shared memory structure
typedef struct {
    int account_balance;
    LARGE_INTEGER start_times[NUM_PROCESSES];
    LARGE_INTEGER end_times[NUM_PROCESSES];
    LARGE_INTEGER creation_times[NUM_PROCESSES];
    int completed[NUM_PROCESSES];
} SharedData;

// Performance metrics structure
typedef struct {
    LARGE_INTEGER creation_time;
    LARGE_INTEGER start_time;
    LARGE_INTEGER end_time;
    long long turnaround_time;
    long long waiting_time;
    long long response_time;
    long long execution_time;
    long long latency;
    long long overhead;
} ProcessMetrics;

// Global variables
SharedData *shared_data;
HANDLE hMapFile;
LARGE_INTEGER frequency, program_start, program_end;
ProcessMetrics metrics[NUM_PROCESSES];

// Function to get current time in microseconds
long long get_time_us() {
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    return (time.QuadPart * 1000000) / frequency.QuadPart;
}

// Child process function
DWORD WINAPI child_process(LPVOID param) {
    int process_id = (int)(INT_PTR)param;
    int amount = TRANSACTION_AMOUNT;
    int is_deposit = (process_id % 2 == 0);
    
    // Record start time
    QueryPerformanceCounter(&shared_data->start_times[process_id]);
    
    // Access shared balance (no synchronization)
    int current_balance = shared_data->account_balance;
    
    printf("Process %d (PID: %d): Started - Balance: %d | ", 
           process_id, GetCurrentProcessId(), current_balance);
    
    if (is_deposit) {
        printf("Operation: Deposit %d\n", amount);
        Sleep(1 + (rand() % 3));
        shared_data->account_balance = current_balance + amount;
    } else {
        printf("Operation: Withdraw %d\n", amount);
        Sleep(rand() % 2);
        if (current_balance >= amount) {
            shared_data->account_balance = current_balance - amount;
        } else {
            printf("Process %d: Insufficient funds!\n", process_id);
        }
    }
    
    // Record end time
    QueryPerformanceCounter(&shared_data->end_times[process_id]);
    shared_data->completed[process_id] = 1;
    
    printf("Process %d: Completed - New Balance: %d\n", 
           process_id, shared_data->account_balance);
    
    return 0;
}

// Function to calculate and display metrics
void calculate_metrics() {
    long long total_turnaround = 0;
    long long total_waiting = 0;
    long long total_response = 0;
    long long total_exec = 0;
    long long total_lat = 0;
    long long total_overhead = 0;
    
    // Calculate metrics for each process
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (!shared_data->completed[i]) continue;
        
        metrics[i].turnaround_time = 
            ((shared_data->end_times[i].QuadPart - shared_data->creation_times[i].QuadPart) * 1000000) / frequency.QuadPart;
        
        metrics[i].waiting_time = 
            ((shared_data->start_times[i].QuadPart - shared_data->creation_times[i].QuadPart) * 1000000) / frequency.QuadPart;
        
        metrics[i].response_time = metrics[i].waiting_time;
        
        metrics[i].execution_time = 
            ((shared_data->end_times[i].QuadPart - shared_data->start_times[i].QuadPart) * 1000000) / frequency.QuadPart;
        
        metrics[i].latency = metrics[i].waiting_time;
        metrics[i].overhead = metrics[i].turnaround_time - metrics[i].execution_time;
        
        total_turnaround += metrics[i].turnaround_time;
        total_waiting += metrics[i].waiting_time;
        total_response += metrics[i].response_time;
        total_exec += metrics[i].execution_time;
        total_lat += metrics[i].latency;
        total_overhead += metrics[i].overhead;
    }
    
    long long total_program_time = 
        ((program_end.QuadPart - program_start.QuadPart) * 1000000) / frequency.QuadPart;
    
    // Get system information
    SYSTEM_INFO sys_info;
    GetSystemInfo(&sys_info);
    
    MEMORYSTATUSEX mem_info;
    mem_info.dwLength = sizeof(mem_info);
    GlobalMemoryStatusEx(&mem_info);
    
    printf("\n=== WINDOWS IPC PERFORMANCE METRICS (No Sync) ===\n");
    printf("1. TIME METRICS:\n");
    printf("   -----------------\n");
    printf("   Avg Turnaround Time:    %8.2f ms\n", total_turnaround / (NUM_PROCESSES * 1000.0));
    printf("   Avg Waiting Time:       %8.2f ms\n", total_waiting / (NUM_PROCESSES * 1000.0));
    printf("   Avg Response Time:      %8.2f ms\n", total_response / (NUM_PROCESSES * 1000.0));
    printf("   Avg Execution Time:     %8.2f ms\n", total_exec / (NUM_PROCESSES * 1000.0));
    printf("   Avg Latency:            %8.2f ms\n", total_lat / (NUM_PROCESSES * 1000.0));
    printf("   Avg Overhead:           %8.2f ms\n", total_overhead / (NUM_PROCESSES * 1000.0));
    
    printf("\n2. SYSTEM PERFORMANCE:\n");
    printf("   --------------------\n");
    float cpu_util = (total_exec * 100.0) / (total_program_time * sys_info.dwNumberOfProcessors);
    if (cpu_util > 100.0) cpu_util = 100.0;
    printf("   CPU Utilization:        %8.2f %%\n", cpu_util);
    printf("   Throughput:             %8.2f processes/sec\n", 
           (NUM_PROCESSES * 1000000.0) / total_program_time);
    
    printf("\n3. IPC OVERHEAD ANALYSIS:\n");
    printf("   -----------------------\n");
    printf("   Total Program Time:     %8lld us\n", total_program_time);
    printf("   Total Execution Time:   %8lld us\n", total_exec);
    printf("   Total Overhead Time:    %8lld us\n", total_overhead);
    printf("   Process Creation Time:  %8lld us\n", total_waiting);
    printf("   Context Switch Time:    %8lld us\n", total_overhead - total_waiting);
    printf("   IPC Communication Cost: %8.2f us/proc\n", 
           (total_overhead - total_waiting) / (float)NUM_PROCESSES);
    
    printf("\n4. WINDOWS SPECIFIC METRICS:\n");
    printf("   --------------------------\n");
    printf("   Page Size:               %8d bytes\n", sys_info.dwPageSize);
    printf("   Allocation Granularity:  %8d bytes\n", sys_info.dwAllocationGranularity);
    printf("   Process Handle Count:    %8d\n", NUM_PROCESSES);
    
    printf("\n5. MICROSECOND TIMINGS:\n");
    printf("   ---------------------\n");
    printf("   Total Latency:         %8lld us\n", total_lat);
    printf("   Program Start:         %8lld us\n", get_time_us() - total_program_time);
    printf("   Program End:           %8lld us\n", get_time_us());
    printf("   Real Duration:         %8lld us\n", total_program_time);
    
    printf("\n6. PLATFORM & IPC INFO:\n");
    printf("   ---------------------\n");
    printf("   Platform:               Windows\n");
    printf("   IPC Method:             File Mapping (Shared Memory)\n");
    printf("   CPU Cores:              %d\n", sys_info.dwNumberOfProcessors);
    printf("   Total RAM:              %lld MB\n", mem_info.ullTotalPhys / (1024 * 1024));
    printf("   Process Count:          %d\n", NUM_PROCESSES);
    printf("   Data Integrity:         Compromised\n");
    
    printf("\n7. PROCESS DETAILS:\n");
    printf("   -----------------\n");
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (shared_data->completed[i]) {
            printf("   Proc %d: Turnaround=%6.2fms, Exec=%6.2fms\n",
                   i, metrics[i].turnaround_time/1000.0,
                   metrics[i].execution_time/1000.0);
        }
    }
}

int main() {
    HANDLE processes[NUM_PROCESSES];
    DWORD process_ids[NUM_PROCESSES];
    char cmd_line[256];
    
    // Get frequency for performance counter
    QueryPerformanceFrequency(&frequency);
    
    // Seed random number generator
    srand((unsigned int)time(NULL));
    
    printf("=== WINDOWS IPC BANK SIMULATION (No Synchronization) ===\n");
    printf("Initial Balance: %d | Transaction: %d | Processes: %d\n\n",
           INITIAL_BALANCE, TRANSACTION_AMOUNT, NUM_PROCESSES);
    
    // Record program start time
    QueryPerformanceCounter(&program_start);
    
    // Create shared memory
    hMapFile = CreateFileMapping(
        INVALID_HANDLE_VALUE,
        NULL,
        PAGE_READWRITE,
        0,
        sizeof(SharedData),
        SHARED_MEM_NAME);
    
    if (hMapFile == NULL) {
        printf("Failed to create file mapping. Error: %d\n", GetLastError());
        return 1;
    }
    
    // Map shared memory
    shared_data = (SharedData*)MapViewOfFile(
        hMapFile,
        FILE_MAP_ALL_ACCESS,
        0,
        0,
        sizeof(SharedData));
    
    if (shared_data == NULL) {
        printf("Failed to map view of file. Error: %d\n", GetLastError());
        CloseHandle(hMapFile);
        return 1;
    }
    
    // Initialize shared data
    shared_data->account_balance = INITIAL_BALANCE;
    for (int i = 0; i < NUM_PROCESSES; i++) {
        shared_data->completed[i] = 0;
    }
    
    // Create child processes (simulate with threads for simplicity)
    for (int i = 0; i < NUM_PROCESSES; i++) {
        QueryPerformanceCounter(&shared_data->creation_times[i]);
        
        processes[i] = CreateThread(
            NULL,
            0,
            child_process,
            (LPVOID)(INT_PTR)i,
            0,
            &process_ids[i]);
        
        if (processes[i] == NULL) {
            printf("Failed to create thread %d. Error: %d\n", i, GetLastError());
            continue;
        }
    }
    
    // Wait for all processes to complete
    WaitForMultipleObjects(NUM_PROCESSES, processes, TRUE, INFINITE);
    
    // Record program end time
    QueryPerformanceCounter(&program_end);
    
    // Close thread handles
    for (int i = 0; i < NUM_PROCESSES; i++) {
        if (processes[i] != NULL) {
            CloseHandle(processes[i]);
        }
    }
    
    // Calculate expected balance
    int expected_balance = INITIAL_BALANCE;
    
    printf("\n=== FINAL RESULTS ===\n");
    printf("Final Account Balance: %d\n", shared_data->account_balance);
    printf("Expected Balance: %d\n", expected_balance);
    
    if (shared_data->account_balance == expected_balance) {
        printf("RESULT: CORRECT (No race condition)\n");
    } else {
        printf("RESULT: INCORRECT (Race condition detected!)\n");
        printf("Balance discrepancy: %d\n", shared_data->account_balance - expected_balance);
    }
    
    // Calculate and display metrics
    calculate_metrics();
    
    // Cleanup
    UnmapViewOfFile(shared_data);
    CloseHandle(hMapFile);
    
    return 0;
}
