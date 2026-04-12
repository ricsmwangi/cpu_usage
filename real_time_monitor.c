#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <stdbool.h>
#include <signal.h>
#include <time.h>
#include <ctype.h>

#define CPU_SPIKE_THRESHOLD 50.0 // Spike if CPU usage is over 50%
#define MAX_CORES 128

FILE *log_file = NULL;

// Generic function to find a hwmon file (for temp or fan)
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

// Read a value from a sysfs file (like temp, fan speed)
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


typedef struct {
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
} CpuStats;

// Structure to hold all CPU stats (total + per-core)
typedef struct {
    CpuStats total_stats;
    CpuStats core_stats[MAX_CORES];
    int num_cores;
} AllCpuStats;

// Get total and per-core CPU stats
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


void handle_sigint(int sig) {
    printf("\nCaught signal %d. Closing log file and exiting.\n", sig);
    if (log_file) {
        fclose(log_file);
    }
    exit(0);
}

// (get_top_process function would be here, but it's complex and unchanged, so omitting for brevity)
// For this example, we'll just mock it to keep the focus on the new features.
void get_top_process(char* top_process_name, int buffer_size) {
    FILE *fp;
    char line[256];
    
    // Check if total CPU is actually spiking by caller, but here we just get the top cpu consumer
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


int main() {
    AllCpuStats prev_stats, curr_stats;
    float core_usages[MAX_CORES];

    signal(SIGINT, handle_sigint);

    // Find sensor files
    char* temp_file = find_hwmon_file("temp", "_input");
    char* fan_file = find_hwmon_file("fan", "_input");

    // Initial stat collection to get number of cores
    get_all_cpu_stats(&prev_stats);
    get_all_cpu_stats(&curr_stats); // Call twice to populate prev/curr

    log_file = fopen("system_monitor_log.txt", "a");
    if (log_file == NULL) {
        perror("Failed to open log file");
        return 1;
    }
    
    fseek(log_file, 0, SEEK_END);
    if (ftell(log_file) == 0) {
        fprintf(log_file, "Timestamp,CPU_Total,CPU_Temp,Fan_RPM,Top_Process");
        for (int i = 0; i < curr_stats.num_cores; i++) {
            fprintf(log_file, ",CPU%d", i);
        }
        fprintf(log_file, "\n");
    }

    printf("Starting advanced resource monitor... (Cores: %d) (Press Ctrl+C to stop)\n", curr_stats.num_cores);

    while (1) {
        sleep(2);
        prev_stats = curr_stats;
        get_all_cpu_stats(&curr_stats);

        // Calculate usages
        float total_cpu_usage = calculate_cpu_usage(&prev_stats.total_stats, &curr_stats.total_stats);
        for (int i = 0; i < curr_stats.num_cores; i++) {
            core_usages[i] = calculate_cpu_usage(&prev_stats.core_stats[i], &curr_stats.core_stats[i]);
        }
        
        // Get sensor data
        long temp_val = read_sysfs_value(temp_file);
        float temperature = (temp_val != -1) ? (float)temp_val / 1000.0 : -1.0;
        long fan_rpm = read_sysfs_value(fan_file);

        char top_process[256] = "N/A";
        if (total_cpu_usage > CPU_SPIKE_THRESHOLD) {
            get_top_process(top_process, sizeof(top_process));
        }

        // Get timestamp
        time_t now = time(NULL);
        char time_str[30];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));

        // Log to file
        fprintf(log_file, "%s,%.2f,%.2f,%ld,%s", time_str, total_cpu_usage, temperature, fan_rpm, top_process);
        for (int i = 0; i < curr_stats.num_cores; i++) {
            fprintf(log_file, ",%.2f", core_usages[i]);
        }
        fprintf(log_file, "\n");
        fflush(log_file);

        // Print to console (a simplified version)
        printf("\rTotal CPU: %5.2f%% | Temp: %5.2f°C | Fan: %4ld RPM | Core 0: %5.2f%%", 
               total_cpu_usage, temperature, fan_rpm, core_usages[0]);
        fflush(stdout);
    }

    free(temp_file);
    free(fan_file);
    fclose(log_file);
    return 0;
}
