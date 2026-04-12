# Ollama Resource Monitor

A comprehensive resource monitoring solution for tracking CPU usage and temperature during Ollama model inference. This project includes a lightweight C-based monitor and Python-based visualization tools.

## Components

### 1. C Monitor (`ollama_monitor.c`)

A terminal-based system monitor written in C that:
- Monitors overall CPU usage percentage
- Reads CPU temperature from system hardware sensors
- Dynamically finds the correct temperature sensor file
- Identifies top CPU-consuming processes during spikes (>50%)
- Logs data to CSV format for later analysis

### 2. Real-time Dashboard (`app.py`)

A [Plotly Dash](https://plotly.com/dash/) web application providing:
- Real-time CPU usage and temperature graphs
- Live text updates with latest readings
- Event log showing CPU spikes with responsible processes
- Dark-themed UI for comfortable viewing

### 3. Matplotlib Plotter (`real_time_plot.py`)

A desktop visualization tool using Matplotlib with:
- Animated real-time plots
- Checkbox controls to toggle CPU/temp visibility
- Automatic screenshot saving on close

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
source venv/bin/activate  # On Linux/Mac
# venv\Scripts\activate   # On Windows
pip install -r requirements.txt
```

## Quick Start

### Step 1: Compile the C Monitor

```bash
gcc -o ollama_monitor ollama_monitor.c
```

### Step 2: Run the Monitor

```bash
./ollama_monitor
```

The monitor will:
- Display real-time readings in the terminal
- Append data to `ollama_monitor_log.txt` every 2 seconds
- Run until you press `Ctrl+C`

### Step 3: View the Data

**Option A: Web Dashboard (Recommended)**

```bash
python app.py
```

Open your browser to `http://127.0.0.1:8050`

**Option B: Matplotlib Desktop App**

```bash
python real_time_plot.py
```

## Project Structure

```
ollama_monitor/
├── ollama_monitor.c      # C source code for the monitor
├── ollama_monitor        # Compiled binary (gitignored)
├── app.py                # Dash web dashboard
├── real_time_plot.py     # Matplotlib desktop visualizer
├── requirements.txt      # Python dependencies
├── README.md             # This file
├── .gitignore            # Git ignore rules
└── ollama_monitor_log.txt # Runtime log data (gitignored)
```

## Log File Format

The monitor generates a CSV file with the following columns:

| Column | Description |
|--------|-------------|
| Timestamp | Date and time of reading |
| CPU Usage (%) | Percentage of CPU used |
| CPU Temp (C) | CPU temperature in Celsius |
| Top Process | Process name when CPU > 50% |

Example:
```csv
Timestamp,CPU Usage (%),CPU Temp (C),Top Process
2026-04-12 10:37:20,57.77,54.00,ollama(1234)
```

## Configuration

You can modify the following constants in `ollama_monitor.c`:

```c
#define CPU_SPIKE_THRESHOLD 50.0  // Trigger process tracking above this %
```

The monitoring interval is set to 2 seconds (line 220).

## Troubleshooting

| Issue | Solution |
|-------|----------|
| "Could not find a CPU temperature file" | Ensure `lm_sensors` is installed and run `sudo sensors-detect` |
| Temperature shows "N/A" | Check sensor configuration or file permissions |
| "Failed to open log file" | Verify write permissions in the current directory |
| Dash app not loading | Check that `ollama_monitor_log.txt` exists and has data |

## License

This project is provided as-is for educational and monitoring purposes.
