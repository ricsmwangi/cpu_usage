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

FILE *log_file = NULL;

// Structure to hold process information
typedef struct {
    int pid;
    unsigned long utime;
    unsigned long stime;
    char comm[256];
} ProcessStat;

void handle_sigint(int sig) {
    printf("\nCaught signal %d. Closing log file and exiting.\n", sig);
    if (log_file) {
        fclose(log_file);
    }
    exit(0);
}

// Function to find the CPU temperature file
char* find_temp_file() {
    DIR *dir;
    struct dirent *entry;
    char path[512];
    char *temp_file = NULL;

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
                if (strncmp(hwmon_entry->d_name, "temp", 4) == 0 && strstr(hwmon_entry->d_name, "_input") != NULL) {
                    temp_file = (char *)malloc(512);
                    if (temp_file) {
                        snprintf(temp_file, 512, "%s/%s", path, hwmon_entry->d_name);
                        FILE *f = fopen(temp_file, "r");
                        if (f) {
                            fclose(f);
                            closedir(hwmon_dir);
                            closedir(dir);
                            return temp_file;
                        }
                        free(temp_file);
                        temp_file = NULL;
                    }
                }
            }
            closedir(hwmon_dir);
        }
    }
    closedir(dir);
    return NULL;
}

float get_cpu_temperature(const char* temp_file_path) {
    if (temp_file_path == NULL) return -1.0;
    FILE *fp = fopen(temp_file_path, "r");
    if (fp == NULL) return -1.0;
    long temp;
    if (fscanf(fp, "%ld", &temp) != 1) {
        fclose(fp);
        return -1.0;
    }
    fclose(fp);
    return (float)temp / 1000.0;
}

typedef struct {
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
} CpuStats;

void get_cpu_stats(CpuStats *stats) {
    FILE *fp = fopen("/proc/stat", "r");
    if (fp == NULL) {
        perror("Failed to open /proc/stat");
        exit(1);
    }
    char buffer[256];
    fgets(buffer, sizeof(buffer), fp);
    sscanf(buffer, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
           &stats->user, &stats->nice, &stats->system, &stats->idle,
           &stats->iowait, &stats->irq, &stats->softirq, &stats->steal);
    fclose(fp);
}

// Find the process with the highest CPU usage
void get_top_process(char* top_process_name, int buffer_size) {
    DIR *proc_dir;
    struct dirent *entry;
    static ProcessStat *prev_proc_stats = NULL;
    static int prev_proc_count = 0;
    static unsigned long long prev_total_cpu_time = 0;

    ProcessStat *curr_proc_stats = NULL;
    int curr_proc_count = 0;

    proc_dir = opendir("/proc");
    if (proc_dir == NULL) {
        perror("Could not open /proc");
        return;
    }

    while ((entry = readdir(proc_dir)) != NULL) {
        if (entry->d_type == DT_DIR) {
            char *p = entry->d_name;
            bool is_pid = true;
            while (*p) {
                if (!isdigit(*p)) {
                    is_pid = false;
                    break;
                }
                p++;
            }

            if (is_pid) {
                char stat_path[256];
                snprintf(stat_path, sizeof(stat_path), "/proc/%s/stat", entry->d_name);
                FILE *stat_file = fopen(stat_path, "r");
                if (stat_file) {
                    curr_proc_stats = realloc(curr_proc_stats, (curr_proc_count + 1) * sizeof(ProcessStat));
                    ProcessStat *ps = &curr_proc_stats[curr_proc_count];
                    ps->pid = atoi(entry->d_name);
                    // (1) pid (2) comm (14) utime (15) stime
                    fscanf(stat_file, "%*d (%255[^)]) %*c %*d %*d %*d %*d %*d %*d %*d %*d %*d %*d %lu %lu",
                           ps->comm, &ps->utime, &ps->stime);
                    curr_proc_count++;
                    fclose(stat_file);
                }
            }
        }
    }
    closedir(proc_dir);

    CpuStats current_total_stats;
    get_cpu_stats(&current_total_stats);
    unsigned long long current_total_cpu_time = current_total_stats.user + current_total_stats.nice + current_total_stats.system + current_total_stats.idle + current_total_stats.iowait + current_total_stats.irq + current_total_stats.softirq + current_total_stats.steal;

    if (prev_proc_stats != NULL) {
        float max_cpu = -1.0;
        char top_proc[256] = "N/A";

        unsigned long long total_cpu_diff = current_total_cpu_time - prev_total_cpu_time;

        for (int i = 0; i < curr_proc_count; i++) {
            for (int j = 0; j < prev_proc_count; j++) {
                if (curr_proc_stats[i].pid == prev_proc_stats[j].pid) {
                    unsigned long proc_time_diff = (curr_proc_stats[i].utime + curr_proc_stats[i].stime) - (prev_proc_stats[j].utime + prev_proc_stats[j].stime);
                    float cpu_percent = 100.0 * proc_time_diff / total_cpu_diff;
                    if (cpu_percent > max_cpu) {
                        max_cpu = cpu_percent;
                        snprintf(top_proc, sizeof(top_proc), "%s(%d)", curr_proc_stats[i].comm, curr_proc_stats[i].pid);
                    }
                    break;
                }
            }
        }
        snprintf(top_process_name, buffer_size, "%s", top_proc);
    }

    if (prev_proc_stats) free(prev_proc_stats);
    prev_proc_stats = curr_proc_stats;
    prev_proc_count = curr_proc_count;
    prev_total_cpu_time = current_total_cpu_time;
}


int main() {
    CpuStats prev_stats, curr_stats;
    char* temp_file = find_temp_file();

    signal(SIGINT, handle_sigint);

    log_file = fopen("ollama_monitor_log.txt", "a");
    if (log_file == NULL) {
        perror("Failed to open log file");
        return 1;
    }
    
    fseek(log_file, 0, SEEK_END);
    long size = ftell(log_file);
    if (size == 0) {
        fprintf(log_file, "Timestamp,CPU Usage (%%),CPU Temp (°C),Top Process\n");
    } else {
        fprintf(log_file, "\n--- NEW SESSION ---\n");
        fprintf(log_file, "Timestamp,CPU Usage (%%),CPU Temp (°C),Top Process\n");
    }


    if (temp_file == NULL) {
        fprintf(stderr, "Could not find a CPU temperature file.\n");
        fprintf(stderr, "Please ensure 'lm_sensors' is installed and configured.\n");
    }

    get_cpu_stats(&prev_stats);
    get_top_process(NULL, 0); // Initial call to populate static variables

    printf("Starting Ollama resource monitor... (Press Ctrl+C to stop)\n");
    printf("%-25s | %-15s | %-15s | %-20s\n", "Timestamp", "CPU Usage (%)", "CPU Temp (°C)", "Top Process");
    printf("--------------------------|-----------------|-----------------|---------------------\n");

    while (1) {
        sleep(2);
        get_cpu_stats(&curr_stats);

        unsigned long long prev_idle = prev_stats.idle + prev_stats.iowait;
        unsigned long long curr_idle = curr_stats.idle + curr_stats.iowait;

        unsigned long long prev_non_idle = prev_stats.user + prev_stats.nice + prev_stats.system + prev_stats.irq + prev_stats.softirq + prev_stats.steal;
        unsigned long long curr_non_idle = curr_stats.user + curr_stats.nice + curr_stats.system + curr_stats.irq + curr_stats.softirq + curr_stats.steal;

        unsigned long long prev_total = prev_idle + prev_non_idle;
        unsigned long long curr_total = curr_idle + curr_non_idle;

        unsigned long long total_diff = curr_total - prev_total;
        unsigned long long idle_diff = curr_idle - prev_idle;

        float cpu_usage = 0.0;
        if (total_diff > 0) {
            cpu_usage = (float)(total_diff - idle_diff) * 100.0 / (float)total_diff;
        }
        
        char top_process[256] = "N/A";
        if (cpu_usage > CPU_SPIKE_THRESHOLD) {
            get_top_process(top_process, sizeof(top_process));
        } else {
            get_top_process(NULL, 0); // Keep updating state even if not spiking
        }


        float temperature = get_cpu_temperature(temp_file);
        
        time_t now = time(NULL);
        char time_str[30];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));

        printf("\r%-25s | %-15.2f | %-15.2f | %-20s", time_str, cpu_usage, temperature, top_process);
        fflush(stdout);
        
        fprintf(log_file, "%s,%.2f,%.2f,%s\n", time_str, cpu_usage, temperature, top_process);
        fflush(log_file);

        prev_stats = curr_stats;
    }

    free(temp_file);
    fclose(log_file);
    return 0;
}
