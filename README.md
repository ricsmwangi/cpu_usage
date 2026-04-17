# Ollama Monitor - Comprehensive System Monitoring Suite

A complete resource monitoring solution for tracking system performance during AI/ML workloads, particularly Ollama LLM inference. This project provides tools to correlate token generation speed with system resource usage for optimal performance tuning.

## Table of Contents

- [Overview](#overview)
- [Architecture](#architecture)
- [Components](#components)
- [Quick Start](#quick-start)
- [Detailed Component Documentation](#detailed-component-documentation)
- [Data Flow](#data-flow)
- [Configuration Reference](#configuration-reference)
- [Troubleshooting](#troubleshooting)
- [Upgrade Guide](#upgrade-guide)

---

## Overview

This monitoring suite consists of three main components:

1. **Token Generation Monitor** (`token_gen.c`) - Measures LLM inference speed
2. **System Resource Monitor** (`real_time_monitor.c`) - Tracks CPU, temperature, fan RPM
3. **Visualization Tools** - Web dashboard and desktop plotter for real-time data

### Use Cases

- **AI Inference Optimization**: Correlate tokens/second with CPU usage and temperature
- **System Tuning**: Identify thermal throttling points during sustained AI workloads
- **Performance Baseline**: Establish baseline metrics before/after system changes
- **Process Analysis**: Identify which processes consume resources during AI inference

---

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           MONITORING ARCHITECTURE                           │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  ┌─────────────────┐         ┌─────────────────┐                           │
│  │  token_gen.c    │         │real_time_monitor│                           │
│  │                 │         │                 │                           │
│  │  Ollama API     │         │  /proc/stat     │                           │
│  │  HTTP Requests  │         │  /sys/class/hwmon│                          │
│  └────────┬────────┘         └────────┬────────┘                           │
│           │                           │                                     │
│           ▼                           ▼                                     │
│  ┌─────────────────┐         ┌─────────────────┐                           │
│  │token_gen_log.txt│         │system_monitor_  │                           │
│  │                 │         │log.txt          │                           │
│  │  - Timestamp    │         │  - Timestamp    │                           │
│  │  - Model        │         │  - CPU Total    │                           │
│  │  - Tokens       │         │  - CPU Per-Core │                           │
│  │  - Tokens/sec   │         │  - Temperature  │                           │
│  │  - Total time   │         │  - Fan RPM      │                           │
│  └────────┬────────┘         │  - Top Process  │                           │
│           │                   └────────┬────────┘                           │
│           │                           │                                     │
│           └───────────┬───────────────┘                                     │
│                       ▼                                                     │
│           ┌───────────────────────┐                                         │
│           │   Visualization       │                                         │
│           │   - app.py (Dash)     │                                         │
│           │   - real_time_plot.py │                                         │
│           └───────────────────────┘                                         │
│                                                                             │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## Components

| File | Purpose | Language | Output |
|------|---------|----------|--------|
| `token_gen.c` | Measure Ollama token generation speed | C | `token_gen_log.txt` |
| `real_time_monitor.c` | Monitor CPU, temp, fan, processes | C | `system_monitor_log.txt` |
| `patch_top_process.c` | Standalone top process detector | C | Console |
| `app.py` | Web-based real-time dashboard | Python | Browser UI |
| `real_time_plot.py` | Desktop matplotlib visualizer | Python | Interactive window |

---

## Quick Start

### Prerequisites

```bash
# Arch Linux
sudo pacman -S gcc curl python python-pip lm_sensors

# Debian/Ubuntu
sudo apt install gcc libcurl4-openssl-dev python3 python3-pip lm-sensors

# Configure hardware sensors
sudo sensors-detect
```

### Installation

```bash
# Create and activate virtual environment
python -m venv venv
source venv/bin/activate

# Install Python dependencies
pip install -r requirements.txt
```

### Compile C Components

```bash
# Compile all C monitors
gcc -o token_gen token_gen.c -lcurl -O2
gcc -o real_time_monitor real_time_monitor.c -O2
gcc -o patch_top_process patch_top_process.c -O2
```

### Run the Monitors

```bash
# Terminal 1: Start system resource monitor
./real_time_monitor

# Terminal 2: Test token generation (with Ollama running)
./token_gen llama2 "Explain quantum computing"

# Terminal 3: Start web dashboard
python app.py
```

### Access the Dashboard

Open your browser to: `http://127.0.0.1:8050`

---

## Detailed Component Documentation

### 1. Token Generation Monitor (`token_gen.c`)

**Purpose**: Measures LLM inference performance by querying the Ollama API and tracking tokens generated per second.

#### Features

- Streaming and non-streaming API support
- JSON response parsing for token counts
- CSV logging for correlation analysis
- Support for Ollama and OpenAI-compatible APIs

#### Usage

```bash
# Basic usage with defaults
./token_gen

# Specify model
./token_gen llama3

# Specify model and prompt
./token_gen mistral "Write a haiku about programming"

# View help
./token_gen --help
```

#### Output Format

**Console Output**:
```
==============================================
  Token Generation Speed Monitor
==============================================
Model:  llama3
Prompt: Write a haiku about programming
API:    http://localhost:11434/api/generate
==============================================

Sending request...
Waiting for response...

==============================================
  Results
==============================================
Total Tokens:     45
  - Prompt:       12
  - Generated:    33
Total Time:       2.543 seconds
Tokens/Second:    12.98 t/s
==============================================
```

**CSV Log Format** (`token_gen_log.txt`):
```csv
Timestamp,Model,Total_Tokens,Prompt_Tokens,Eval_Tokens,Total_Time_Sec,Tokens_Per_Sec
2024-01-15 10:30:45,llama3,45,12,33,2.543,12.98
```

#### API Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/generate` | POST | Legacy completion API |
| `/api/chat` | POST | Chat completion API (future support) |

#### Response Parsing

The monitor parses these JSON fields:

| Field | Source | Description |
|-------|--------|-------------|
| `eval_count` | Ollama | Tokens generated |
| `prompt_eval_count` | Ollama | Tokens in prompt |
| `total_tokens` | OpenAI | Total tokens used |
| `completion_tokens` | OpenAI | Generated tokens |

---

### 2. Real-Time System Monitor (`real_time_monitor.c`)

**Purpose**: Comprehensive hardware monitoring for CPU usage, temperature, fan speed, and process identification.

#### Features

- Total CPU usage percentage
- Per-core CPU breakdown (up to 128 cores)
- CPU temperature from hwmon sensors
- Fan RPM monitoring
- Top process identification during CPU spikes
- CSV logging for dashboard integration

#### Usage

```bash
# Start monitoring
./real_time_monitor

# Output appears in terminal and is logged to CSV
```

#### Console Display

```
==============================================
  Real-Time System Monitor Started
==============================================
Monitoring 8 CPU core(s)
Logging to: system_monitor_log.txt
Press Ctrl+C to stop
==============================================

Total CPU:  45.23% | Temp:  65.50°C | Fan: 1200 RPM | Core 0:  52.10%
```

#### CSV Log Format

```csv
Timestamp,CPU_Total,CPU_Temp,Fan_RPM,Top_Process,CPU0,CPU1,CPU2,CPU3,CPU4,CPU5,CPU6,CPU7
2024-01-15 10:30:45,45.23,65.50,1200,firefox(45.3%),52.10,48.20,42.15,38.90,41.25,39.80,44.10,46.55
```

#### Configuration Constants

Edit these values in `real_time_monitor.c`:

```c
#define CPU_SPIKE_THRESHOLD 10.0      /* CPU % to trigger process tracking */
#define MAX_CORES 128                  /* Maximum cores to track */
#define LOG_INTERVAL_SEC 2             /* Seconds between log entries */
```

#### Hardware Sensor Detection

The monitor automatically searches `/sys/class/hwmon` for:

- Temperature sensors: Files matching `temp*_input`
- Fan sensors: Files matching `fan*_input`

If sensors are not found, ensure `lm_sensors` is configured:

```bash
sudo sensors-detect
sensors  # Verify readings
```

---

### 3. Top Process Detector (`patch_top_process.c`)

**Purpose**: Lightweight utility to identify the CPU-intensive process. Can be used standalone or integrated into other tools.

#### Usage

```bash
# Compile
gcc -o patch_top_process patch_top_process.c -O2

# Run
./patch_top_process
```

#### Output

```
Top CPU Process: firefox(45.3%)
```

#### Integration

Copy the `get_top_process()` function into your own monitoring tools:

```c
void get_top_process(char* top_process_name, int buffer_size);
```

---

### 4. Web Dashboard (`app.py`)

**Purpose**: Browser-based real-time visualization of system metrics.

#### Features

- Multi-core stacked area chart
- Dual-axis temperature/fan graph
- Event log for CPU spikes
- High-temperature alert banner
- Auto-refresh every 2 seconds

#### Usage

```bash
# Start the dashboard
python app.py

# Open browser to:
# http://127.0.0.1:8050
```

#### Configuration

Edit these values at the top of `app.py`:

```python
LOG_FILE = 'system_monitor_log.txt'
TEMP_ALERT_THRESHOLD = 80.0  # Celsius
REFRESH_INTERVAL_MS = 2000
```

#### Dashboard Components

| Component | Description |
|-----------|-------------|
| Alert Banner | Red warning when temp > threshold |
| Status Text | Latest readings summary |
| CPU Graph | Stacked per-core usage |
| Temp/Fan Graph | Dual-axis thermal overlay |
| Event Log | Table of CPU spikes with processes |

---

### 5. Desktop Plotter (`real_time_plot.py`)

**Purpose**: Matplotlib-based desktop visualizer with interactive controls.

#### Features

- Animated real-time plots
- Checkbox controls for toggling metrics
- Auto-save screenshot on close
- Dark theme

#### Usage

```bash
# Terminal 1: Start monitor
./real_time_monitor

# Terminal 2: Start plotter
python real_time_plot.py
```

#### Controls

- **Checkboxes**: Toggle CPU Usage / CPU Temp visibility
- **Close Window**: Auto-saves PNG screenshot

#### Output Files

Screenshots saved as:
```
resource_monitor_graph_2024-01-15_10-30-45.png
```

---

## Data Flow

### Token Generation Pipeline

```
1. User runs ./token_gen [model] [prompt]
           │
           ▼
2. HTTP POST to Ollama API (/api/generate)
           │
           ▼
3. Receive JSON response with token counts
           │
           ▼
4. Calculate tokens/second metric
           │
           ▼
5. Log to token_gen_log.txt (CSV)
           │
           ▼
6. Display results in terminal
```

### System Monitoring Pipeline

```
1. ./real_time_monitor starts
           │
           ▼
2. Every 2 seconds:
   ├─ Read /proc/stat for CPU usage
   ├─ Read /sys/class/hwmon for temp/fan
   ├─ If CPU > threshold: get top process
           │
           ▼
3. Append to system_monitor_log.txt (CSV)
           │
           ▼
4. Update terminal display
           │
           ▼
5. Dashboard reads CSV and visualizes
```

---

## Configuration Reference

### File Locations

| File | Purpose |
|------|---------|
| `token_gen_log.txt` | Token generation metrics |
| `system_monitor_log.txt` | System resource metrics |
| `resource_monitor_graph_*.png` | Saved screenshots |

### Environment Variables

No environment variables required. All configuration is via:

- Compile-time constants in C files
- Module-level constants in Python files

### Port Configuration

| Service | Default Port | Configurable |
|---------|--------------|--------------|
| Ollama API | 11434 | Yes (in token_gen.c) |
| Dash Dashboard | 8050 | Yes (in app.py) |

---

## Troubleshooting

### Token Generation Issues

| Problem | Solution |
|---------|----------|
| "Failed to initialize curl" | Install libcurl: `sudo pacman -S curl` |
| "curl request failed" | Ensure Ollama is running: `ollama list` |
| "Could not parse token counts" | Check Ollama API response format |
| Connection refused | Verify Ollama is at `http://localhost:11434` |

### System Monitor Issues

| Problem | Solution |
|---------|----------|
| "Could not find temperature sensor" | Run `sudo sensors-detect` |
| Temperature shows -1.00 | Check `/sys/class/hwmon` for sensors |
| Fan RPM shows 0 | Some systems don't expose fan data |
| Log file not created | Check write permissions in directory |

### Dashboard Issues

| Problem | Solution |
|---------|----------|
| Dashboard not loading | Verify `system_monitor_log.txt` has data |
| Graphs are empty | Check CSV column names match |
| Port 8050 in use | Change port in `app.py` |
| Slow refresh | Increase `REFRESH_INTERVAL_MS` |

### General Issues

| Problem | Solution |
|---------|----------|
| Permission denied | Run with appropriate permissions |
| Module not found | `pip install -r requirements.txt` |
| Compilation errors | Install gcc and development packages |

---

## Upgrade Guide

### Current Version Features

This is the initial comprehensive release with:

- [x] Token generation speed monitoring
- [x] Multi-core CPU tracking
- [x] Hardware temperature monitoring
- [x] Fan RPM monitoring
- [x] Top process identification
- [x] Web dashboard with alerting
- [x] Desktop matplotlib visualizer
- [x] CSV logging for all metrics

### Planned Upgrades

#### Token Generation Monitor

```c
// FUTURE: Streaming token counter
// Currently waits for full response
// Upgrade to count tokens as they arrive in streaming mode
```

**Upgrade Path**:
1. Implement streaming curl callback
2. Parse partial JSON for token updates
3. Update display in real-time during generation

#### System Monitor

```c
// FUTURE: Memory usage tracking
// FUTURE: GPU utilization (NVIDIA/AMD)
// FUTURE: Network I/O monitoring
```

**Upgrade Path**:
1. Add `/proc/meminfo` parsing for memory
2. Add NVML/ROCm integration for GPU
3. Add `/proc/net/dev` for network stats

#### Dashboard

```python
# FUTURE: Correlation view (tokens/sec vs CPU)
# FUTURE: Historical data persistence
# FUTURE: Export to InfluxDB/Prometheus
```

**Upgrade Path**:
1. Add new route for correlation graph
2. Implement SQLite backend for history
3. Add exporters for monitoring stacks

### Recommended Enhancements

#### 1. Unified Log Format

Create a single log file with all metrics for easier correlation:

```csv
Timestamp,Source,Metric,Value
2024-01-15 10:30:45,token_gen,tokens_per_sec,12.98
2024-01-15 10:30:45,system_monitor,cpu_total,45.23
2024-01-15 10:30:45,system_monitor,temp,65.50
```

#### 2. Real-Time Correlation

Add a new visualization that overlays:
- Tokens/second (from token_gen)
- CPU usage (from system_monitor)
- Temperature (from system_monitor)

This enables direct correlation of inference speed with system state.

#### 3. Alerting System

Extend the dashboard with:
- Configurable temperature thresholds
- Token speed degradation alerts
- Email/Slack notifications
- Historical trend analysis

#### 4. Docker Container

Package the monitoring suite for easy deployment:

```dockerfile
FROM archlinux:latest
RUN pacman -Syu gcc curl python python-pip lm_sensors --noconfirm
COPY . /app
RUN gcc -o token_gen token_gen.c -lcurl -O2 && \
    gcc -o real_time_monitor real_time_monitor.c -O2
```

---

## Project Structure

```
ollama_monitor/
├── token_gen.c              # Token generation speed monitor
├── real_time_monitor.c      # System resource monitor
├── patch_top_process.c      # Top process detector (standalone)
├── app.py                   # Dash web dashboard
├── real_time_plot.py        # Matplotlib desktop visualizer
├── requirements.txt         # Python dependencies
├── README.md                # This documentation
├── .gitignore               # Git ignore rules
├── token_gen_log.txt        # Runtime: Token metrics (generated)
└── system_monitor_log.txt   # Runtime: System metrics (generated)
```

---

## License

This project is provided as-is for educational and performance tuning purposes.

---

## Contributing

When modifying components:

1. Update the header documentation in each file
2. Keep CSV column names consistent across versions
3. Test with both empty and populated log files
4. Verify no memory leaks in C components

---

## Support

For issues related to:
- **Ollama API**: Check https://ollama.ai/docs
- **lm_sensors**: Check https://wiki.archlinux.org/title/lm_sensors
- **Dash/Plotly**: Check https://plotly.com/dash/
