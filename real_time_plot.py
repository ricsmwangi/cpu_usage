"""
=============================================================================
Real-Time Resource Monitor - Matplotlib Desktop Visualizer
=============================================================================

PURPOSE:
  A desktop visualization tool that displays real-time system resource data
  from the C monitor using animated Matplotlib plots. Features interactive
  controls to toggle visibility of different metrics.

FEATURES:
  - Animated real-time CPU usage plot
  - Animated real-time CPU temperature plot
  - Checkbox controls to toggle metric visibility
  - Auto-save screenshot on window close
  - Dark theme for comfortable viewing

USAGE:
  python real_time_plot.py

REQUIRES:
  - real_time_monitor.c running in another terminal
  - Python packages: pandas, matplotlib

=============================================================================
"""

import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from matplotlib.widgets import CheckButtons
import time
from datetime import datetime

# =============================================================================
# Configuration
# =============================================================================
LOG_FILE = 'system_monitor_log.txt'  # Must match real_time_monitor.c output
SAVE_PREFIX = 'resource_monitor_graph'

# =============================================================================
# Figure Setup
# =============================================================================
fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(10, 8))
fig.suptitle('Real-Time Resource Monitor', fontsize=16)

# --- Styling ---
plt.style.use('dark_background')
fig.patch.set_facecolor('#2e2e2e')

for ax in [ax1, ax2]:
    ax.set_facecolor('#3c3c3c')
    ax.spines['top'].set_visible(False)
    ax.spines['right'].set_visible(False)
    ax.spines['left'].set_color('white')
    ax.spines['bottom'].set_color('white')
    ax.tick_params(axis='x', colors='white')
    ax.tick_params(axis='y', colors='white')
    ax.yaxis.label.set_color('white')
    ax.xaxis.label.set_color('white')
    ax.title.set_color('white')
    ax.grid(True, which='both', linestyle='--', linewidth=0.5, color='gray')

# --- CPU Usage Plot ---
ax1.set_ylabel('CPU Usage (%)')
ax1.set_title('CPU Usage Over Time')
line1, = ax1.plot([], [], 'c-', marker='o', markersize=3, label='CPU Usage')
ax1.legend(loc='upper left')

# --- CPU Temperature Plot ---
ax2.set_ylabel('CPU Temp (°C)')
ax2.set_title('CPU Temperature Over Time')
line2, = ax2.plot([], [], 'm-', marker='o', markersize=3, label='CPU Temp')
ax2.legend(loc='upper left')

plt.xlabel('Time')

# Visibility state for checkboxes
lines_visible = [True, True]

# =============================================================================
# Animation Function
# =============================================================================
def animate(i):
    """
    Animation callback - reads log file and updates plots.
    Called every 'interval' milliseconds by FuncAnimation.
    """
    try:
        # Read the log file, skipping malformed lines
        df = pd.read_csv(LOG_FILE, on_bad_lines='skip')
        df['Timestamp'] = pd.to_datetime(df['Timestamp'], errors='coerce')
        df.dropna(subset=['Timestamp'], inplace=True)

        x = df['Timestamp']

        # Map column names from C monitor output
        # CSV format: Timestamp,CPU_Total,CPU_Temp,Fan_RPM,Top_Process,CPU0,CPU1,...
        y1 = pd.to_numeric(df.get('CPU_Total', pd.Series()), errors='coerce')
        y2 = pd.to_numeric(df.get('CPU_Temp', pd.Series()), errors='coerce')

        line1.set_data(x, y1)
        line2.set_data(x, y2)

        # Rescale axes to fit new data
        for ax in [ax1, ax2]:
            ax.relim()
            ax.autoscale_view()

        fig.autofmt_xdate()

    except FileNotFoundError:
        print(f"Log file not found: {LOG_FILE}")
        print("Make sure real_time_monitor is running in another terminal.")
    except pd.errors.EmptyDataError:
        # Log file is empty - data is being collected
        pass
    except Exception as e:
        print(f"An error occurred: {e}")

# =============================================================================
# Animation Setup
# =============================================================================
ani = animation.FuncAnimation(fig, animate, interval=1000)  # Update every 1 second

# =============================================================================
# Checkbox Controls
# =============================================================================
rax = plt.axes([0.01, 0.4, 0.1, 0.15], frameon=False)
labels = ['CPU Usage', 'CPU Temp']
visibility = [line1.get_visible(), line2.get_visible()]
check = CheckButtons(rax, labels, visibility)

def func(label):
    """Toggle line visibility when checkbox is clicked."""
    index = labels.index(label)
    lines = [line1, line2]
    lines[index].set_visible(not lines[index].get_visible())
    plt.draw()

check.on_clicked(func)

# =============================================================================
# Window Close Handler - Auto-save screenshot
# =============================================================================
def on_close(event):
    """Save a screenshot of the current plot when window is closed."""
    timestamp = datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    filename = f"{SAVE_PREFIX}_{timestamp}.png"
    print(f"\nSaving final graph to {filename}")
    fig.savefig(filename, facecolor=fig.get_facecolor(), edgecolor='none')
    print("Graph saved. Exiting.")

fig.canvas.mpl_connect('close_event', on_close)

plt.tight_layout(rect=[0.05, 0, 1, 0.95])
plt.show()

"""
=============================================================================
COMPILATION AND USAGE
=============================================================================

Prerequisites:
  pip install pandas matplotlib

Run:
  # Terminal 1: Start the C monitor
  ./real_time_monitor

  # Terminal 2: Start the visualizer
  python real_time_plot.py

Controls:
  - Click checkboxes to toggle CPU Usage / CPU Temp visibility
  - Close window to auto-save screenshot

Output:
  - Interactive matplotlib window with real-time updates
  - PNG screenshot saved on close

=============================================================================
"""
