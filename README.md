# Real-Time System Monitor

A comprehensive resource monitoring solution for tracking CPU usage, multi-core breakdown, fan RPM, and temperature. This project includes a lightweight C-based monitor and Python-based visualization tools.

## Components

### 1. C Monitor (`real_time_monitor.c`)
A terminal-based system backend monitor written in C that:
- Monitors overall and per-core CPU usage percentages
- Reads CPU temperature and Fan RPM from system hardware sensors
- Dynamically finds the correct hwmon sensor files
- Identifies top CPU-consuming processes during spikes (>50%)
- Logs data to CSV format (`system_monitor_log.txt`) for real-time analysis

### 2. Real-time Dashboard (`app.py`)
A [Plotly Dash](https://plotly.com/dash/) web application providing:
- Real-time multi-core breakdown in a stacked area chart
- Dual-axis graph overlaying Temperature and Fan RPM over time
- Event log showing CPU spikes with responsible processes
- Red UI alert banners when CPU temperature exceeds 80°C
- Dark-themed UI for comfortable viewing

### 3. Matplotlib Plotter (`real_time_plot.py`)
A desktop visualization tool using Matplotlib with:
- Animated real-time plots
- Checkbox controls to toggle CPU/temp visibility

## Prerequisites

### System Dependencies
```bash
# Arch Linux
sudo pacman -S lm_sensors gcc python python-pip

# Debian/Ubuntu
sudo apt install lm-sensors gcc python3 python3-pip

# Configure sensors (required for temperature readings)
sudo sensors-detect
```

### Python Dependencies
Create a virtual environment and install packages:
```bash
python -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

## Quick Start

### Step 1: Compile the C Monitor
```bash
gcc -o real_time_monitor real_time_monitor.c
```

### Step 2: Run the Monitor
```bash
./real_time_monitor
```
The monitor will display real-time readings in the terminal and append data to `system_monitor_log.txt` every 2 seconds.

### Step 3: View the Dashboard (Web UI)
In a new terminal (with your virtual environment activated):
```bash
python app.py
```
Open your browser to `http://127.0.0.1:8050`

## Project Structure
```
real_time_monitor/
├── real_time_monitor.c    # C source code for the monitor
├── real_time_monitor      # Compiled binary
├── app.py                 # Dash web dashboard
├── real_time_plot.py      # Matplotlib desktop visualizer
├── requirements.txt       # Python dependencies
├── README.md              # This file
├── .gitignore             # Git ignore rules
└── system_monitor_log.txt # Runtime log data
```

## Configuration
You can modify the following constants directly in `real_time_monitor.c`:
```c
#define CPU_SPIKE_THRESHOLD 50.0  // Trigger process tracking above this %
#define MAX_CORES 128             // Max number of CPU cores to track
```

## Troubleshooting
| Issue | Solution |
|-------|----------|
| "Could not find a CPU temperature file" | Ensure `lm_sensors` is installed and run `sudo sensors-detect` |
| Temperature shows "N/A" | Check sensor configuration or file permissions |
| Dash app not loading | Check that `system_monitor_log.txt` exists and has data |
