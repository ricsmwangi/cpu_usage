/*
 * =============================================================================
 * Real-Time System Resource Monitor
 * =============================================================================
 *
 * PURPOSE:
 *   A comprehensive C-based system monitor that tracks CPU usage (total and
 *   per-core), CPU temperature, fan RPM, and identifies top processes during
 *   CPU spikes. Data is logged to CSV for correlation with other monitoring tools.
 *
 * FEATURES:
 *   - Total CPU usage percentage
 *   - Per-core CPU usage breakdown (up to MAX_CORES)
 *   - CPU temperature from hwmon sensors
 *   - Fan RPM from hwmon sensors
 *   - Top process identification during CPU spikes
 *   - CSV logging for integration with dashboards
 *
 * USAGE:
 *   ./real_time_monitor
 *
 * OUTPUT:
 *   - Console: Real-time summary (Total CPU, Temp, Fan RPM, Core 0)
 *   - CSV: system_monitor_log.txt
 *
 * =============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <stdbool.h>
#include <signal.h>
#include <time.h>
#include <ctype.h>

/* =============================================================================
 * Configuration Constants - Modify these to tune behavior
 * ============================================================================= */
#define CPU_SPIKE_THRESHOLD 10.0      /* Trigger process tracking above this % */
#define MAX_CORES 128                  /* Maximum CPU cores to track */
#define LOG_INTERVAL_SEC 2             /* Seconds between log entries */
#define LOG_FILENAME "system_monitor_log.txt"

FILE *log_file = NULL;

/* =============================================================================
 * Hardware Monitoring Functions
 * ============================================================================= */

/**
 * Find a hardware monitor file by prefix and suffix pattern.
 * Searches /sys/class/hwmon for files matching the pattern.
 *
 * @param prefix  File prefix to search for (e.g., "temp", "fan")
 * @param suffix  File suffix to match (e.g., "_input")
 * @return        Allocated string with full path, or NULL if not found
 *                Caller is responsible for freeing the returned string
 */
char* find_hwmon_file(const char* prefix, const char* suffix) {
    DIR *dir;
    struct dirent *entry;
    char path[512];
    char *found_file = NULL;

    if ((dir = opendir("/sys/class/hwmon")) == NULL) {
        perror("Failed to open /sys/class/hwmon");
        return NULL;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "hwmon", 5) == 0) {
            snprintf(path, sizeof(path), "/sys/class/hwmon/%s", entry->d_name);
            DIR *hwmon_dir = opendir(path);
            if (hwmon_dir == NULL) continue;

            struct dirent *hwmon_entry;
            while ((hwmon_entry = readdir(hwmon_dir)) != NULL) {
                if (strncmp(hwmon_entry->d_name, prefix, strlen(prefix)) == 0 && 
                    strstr(hwmon_entry->d_name, suffix) != NULL) {
                    
                    found_file = (char *)malloc(512);
                    if (found_file) {
                        snprintf(found_file, 512, "%s/%s", path, hwmon_entry->d_name);
                        FILE *f = fopen(found_file, "r");
                        if (f) {
                            fclose(f);
                            closedir(hwmon_dir);
                            closedir(dir);
                            return found_file;
                        }
                        free(found_file);
                        found_file = NULL;
                    }
                }
            }
            closedir(hwmon_dir);
        }
    }
    closedir(dir);
    return NULL;
}

/**
 * Read a numeric value from a sysfs file.
 *
 * @param file_path  Path to the sysfs file
 * @return           Numeric value, or -1 on error
 */
long read_sysfs_value(const char* file_path) {
    if (file_path == NULL) return -1;
    FILE *fp = fopen(file_path, "r");
    if (fp == NULL) return -1;
    long value;
    if (fscanf(fp, "%ld", &value) != 1) {
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return value;
}


/* =============================================================================
 * CPU Statistics Structures and Functions
 * ============================================================================= */

/**
 * CPU statistics for a single CPU (total or core)
 * Values are cumulative counters from /proc/stat
 */
typedef struct {
    unsigned long long user;
    unsigned long long nice;
    unsigned long long system;
    unsigned long long idle;
    unsigned long long iowait;
    unsigned long long irq;
    unsigned long long softirq;
    unsigned long long steal;
} CpuStats;

/**
 * Structure to hold all CPU stats (total + per-core)
 */
typedef struct {
    CpuStats total_stats;      /* Aggregate across all cores */
    CpuStats core_stats[MAX_CORES];  /* Per-core breakdown */
    int num_cores;             /* Actual number of cores detected */
} AllCpuStats;

/**
 * Read CPU statistics from /proc/stat
 * Populates both total and per-core statistics
 *
 * @param stats  Pointer to AllCpuStats structure to populate
 */
void get_all_cpu_stats(AllCpuStats *stats) {
    FILE *fp = fopen("/proc/stat", "r");
    if (fp == NULL) {
        perror("Failed to open /proc/stat");
        exit(1);
    }
    
    char buffer[256];
    stats->num_cores = 0;

    while (fgets(buffer, sizeof(buffer), fp)) {
        if (strncmp(buffer, "cpu", 3) == 0) {
            if (buffer[3] == ' ') { // This is the total "cpu" line
                sscanf(buffer, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
                       &stats->total_stats.user, &stats->total_stats.nice, &stats->total_stats.system, 
                       &stats->total_stats.idle, &stats->total_stats.iowait, &stats->total_stats.irq, 
                       &stats->total_stats.softirq, &stats->total_stats.steal);
            } else { // This is a per-core "cpuN" line
                if (stats->num_cores < MAX_CORES) {
                    sscanf(buffer, "cpu%*d %llu %llu %llu %llu %llu %llu %llu %llu",
                           &stats->core_stats[stats->num_cores].user, &stats->core_stats[stats->num_cores].nice, 
                           &stats->core_stats[stats->num_cores].system, &stats->core_stats[stats->num_cores].idle, 
                           &stats->core_stats[stats->num_cores].iowait, &stats->core_stats[stats->num_cores].irq, 
                           &stats->core_stats[stats->num_cores].softirq, &stats->core_stats[stats->num_cores].steal);
                    stats->num_cores++;
                }
            }
        } else {
            break; // No more CPU lines
        }
    }
    fclose(fp);
}

/**
 * Calculate CPU usage percentage between two stat samples.
 * Uses the standard formula: (total_delta - idle_delta) / total_delta * 100
 *
 * @param prev  Previous CPU statistics
 * @param curr  Current CPU statistics
 * @return      CPU usage percentage (0.0 - 100.0)
 */
float calculate_cpu_usage(const CpuStats *prev, const CpuStats *curr) {
    unsigned long long prev_idle = prev->idle + prev->iowait;
    unsigned long long curr_idle = curr->idle + curr->iowait;

    unsigned long long prev_non_idle = prev->user + prev->nice + prev->system + prev->irq + prev->softirq + prev->steal;
    unsigned long long curr_non_idle = curr->user + curr->nice + curr->system + curr->irq + curr->softirq + curr->steal;

    unsigned long long prev_total = prev_idle + prev_non_idle;
    unsigned long long curr_total = curr_idle + curr_non_idle;

    unsigned long long total_diff = curr_total - prev_total;
    unsigned long long idle_diff = curr_idle - prev_idle;

    if (total_diff == 0) return 0.0;
    return (float)(total_diff - idle_diff) * 100.0 / (float)total_diff;
}


/**
 * Signal handler for graceful shutdown (Ctrl+C)
 */
void handle_sigint(int sig) {
    (void)sig;  /* Suppress unused parameter warning */
    printf("\nCaught interrupt signal. Closing log file and exiting.\n");
    if (log_file) {
        fclose(log_file);
    }
    exit(0);
}

/* =============================================================================
 * Process Monitoring Functions
 * ============================================================================= */

/**
 * Get the name and CPU usage of the top CPU-consuming process.
 * Only called when total CPU exceeds CPU_SPIKE_THRESHOLD.
 *
 * @param top_process_name  Buffer to store process name
 * @param buffer_size       Size of the buffer
 */
void get_top_process(char* top_process_name, int buffer_size) {
    FILE *fp;
    char line[256];

    /* Use ps to get the process with highest CPU usage */
    fp = popen("ps -eo pcpu,comm --no-headers --sort=-pcpu | head -n 1", "r");
    if (fp == NULL) {
        snprintf(top_process_name, buffer_size, "N/A");
        return;
    }

    if (fgets(line, sizeof(line), fp) != NULL) {
        float pcpu;
        char comm[256];
        if (sscanf(line, "%f %255s", &pcpu, comm) == 2) {
            snprintf(top_process_name, buffer_size, "%s(%.1f%%)", comm, pcpu);
        } else {
            snprintf(top_process_name, buffer_size, "unknown");
        }
    } else {
        snprintf(top_process_name, buffer_size, "N/A");
    }

    pclose(fp);
}


/* =============================================================================
 * Main Entry Point
 * ============================================================================= */
int main(void) {
    AllCpuStats prev_stats, curr_stats;
    float core_usages[MAX_CORES];
    char *temp_file = NULL;
    char *fan_file = NULL;

    /* Register signal handler for graceful shutdown */
    signal(SIGINT, handle_sigint);

    /* Find hardware sensor files */
    printf("Initializing hardware sensors...\n");
    temp_file = find_hwmon_file("temp", "_input");
    fan_file = find_hwmon_file("fan", "_input");

    if (temp_file) {
        printf("  Temperature sensor: %s\n", temp_file);
    } else {
        printf("  Warning: No temperature sensor found\n");
    }

    if (fan_file) {
        printf("  Fan sensor: %s\n", fan_file);
    } else {
        printf("  Warning: No fan speed sensor found\n");
    }

    /* Initial CPU stat collection */
    get_all_cpu_stats(&prev_stats);
    get_all_cpu_stats(&curr_stats);  /* Call twice to establish baseline */

    /* Open log file */
    log_file = fopen(LOG_FILENAME, "a");
    if (log_file == NULL) {
        perror("Failed to open log file");
        free(temp_file);
        free(fan_file);
        return 1;
    }

    /* Write CSV header if file is empty */
    fseek(log_file, 0, SEEK_END);
    if (ftell(log_file) == 0) {
        fprintf(log_file, "Timestamp,CPU_Total,CPU_Temp,Fan_RPM,Top_Process");
        for (int i = 0; i < curr_stats.num_cores; i++) {
            fprintf(log_file, ",CPU%d", i);
        }
        fprintf(log_file, "\n");
    }

    printf("\n");
    printf("==============================================\n");
    printf("  Real-Time System Monitor Started\n");
    printf("==============================================\n");
    printf("Monitoring %d CPU core(s)\n", curr_stats.num_cores);
    printf("Logging to: %s\n", LOG_FILENAME);
    printf("Press Ctrl+C to stop\n");
    printf("==============================================\n\n");

    /* Main monitoring loop */
    while (1) {
        sleep(LOG_INTERVAL_SEC);

        /* Update CPU statistics */
        prev_stats = curr_stats;
        get_all_cpu_stats(&curr_stats);

        /* Calculate CPU usage percentages */
        float total_cpu_usage = calculate_cpu_usage(&prev_stats.total_stats, &curr_stats.total_stats);
        for (int i = 0; i < curr_stats.num_cores; i++) {
            core_usages[i] = calculate_cpu_usage(&prev_stats.core_stats[i], &curr_stats.core_stats[i]);
        }

        /* Read hardware sensors */
        long temp_val = read_sysfs_value(temp_file);
        float temperature = (temp_val != -1) ? (float)temp_val / 1000.0 : -1.0;
        long fan_rpm = read_sysfs_value(fan_file);

        /* Identify top process only during CPU spikes */
        char top_process[256] = "N/A";
        if (total_cpu_usage > CPU_SPIKE_THRESHOLD) {
            get_top_process(top_process, sizeof(top_process));
        }

        /* Generate timestamp */
        time_t now = time(NULL);
        char time_str[30];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));

        /* Write CSV log entry */
        fprintf(log_file, "%s,%.2f,%.2f,%ld,%s", time_str, total_cpu_usage, temperature, fan_rpm, top_process);
        for (int i = 0; i < curr_stats.num_cores; i++) {
            fprintf(log_file, ",%.2f", core_usages[i]);
        }
        fprintf(log_file, "\n");
        fflush(log_file);

        /* Update console display */
        printf("\rTotal CPU: %5.2f%% | Temp: %5.2f°C | Fan: %4ld RPM | Core 0: %5.2f%%",
               total_cpu_usage, temperature, fan_rpm, core_usages[0]);
        fflush(stdout);
    }

    /* Cleanup (unreachable in normal operation, but good practice) */
    free(temp_file);
    free(fan_file);
    fclose(log_file);
    return 0;
}

/*
 * =============================================================================
 * COMPILATION AND USAGE
 * =============================================================================
 *
 * Compile:
 *   gcc -o real_time_monitor real_time_monitor.c -O2
 *
 * Run:
 *   ./real_time_monitor
 *
 * Output:
 *   - Console: Real-time CPU, temperature, and fan readings
 *   - CSV File: system_monitor_log.txt
 *
 * Configuration:
 *   Edit the constants at the top of this file:
 *   - CPU_SPIKE_THRESHOLD: CPU % above which to log top process
 *   - MAX_CORES: Maximum number of CPU cores to track
 *   - LOG_INTERVAL_SEC: Seconds between log entries
 *
 * =============================================================================
 */
