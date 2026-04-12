import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from matplotlib.widgets import CheckButtons
import time
from datetime import datetime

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

# Visibility state
lines_visible = [True, True]

def animate(i):
    try:
        # Read the entire log file, skipping bad lines
        df = pd.read_csv('ollama_monitor_log.txt', on_bad_lines='skip')
        df['Timestamp'] = pd.to_datetime(df['Timestamp'], errors='coerce')
        df.dropna(subset=['Timestamp'], inplace=True) # Drop rows where timestamp could not be parsed

        x = df['Timestamp']
        y1 = df['CPU Usage (%)']
        y2 = df['CPU Temp (°C)']

        line1.set_data(x, y1)
        line2.set_data(x, y2)

        for ax in [ax1, ax2]:
            ax.relim()
            ax.autoscale_view()
        
        fig.autofmt_xdate()

    except FileNotFoundError:
        print("Log file not found. Make sure ollama_monitor is running.")
        time.sleep(1)
    except pd.errors.EmptyDataError:
        # Log file is empty, just wait
        time.sleep(1)
    except Exception as e:
        print(f"An error occurred: {e}")
        time.sleep(1)

ani = animation.FuncAnimation(fig, animate, interval=1000)

# --- Checkbox for toggling lines ---
rax = plt.axes([0.01, 0.4, 0.1, 0.15], frameon=False)
labels = ['CPU Usage', 'CPU Temp']
visibility = [line1.get_visible(), line2.get_visible()]
check = CheckButtons(rax, labels, visibility)

def func(label):
    index = labels.index(label)
    lines = [line1, line2]
    lines[index].set_visible(not lines[index].get_visible())
    plt.draw()

check.on_clicked(func)

def on_close(event):
    timestamp = datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    filename = f"ollama_monitor_graph_{timestamp}.png"
    print(f"\nSaving final graph to {filename}")
    fig.savefig(filename, facecolor=fig.get_facecolor(), edgecolor='none')
    print("Graph saved. Exiting.")

fig.canvas.mpl_connect('close_event', on_close)


plt.tight_layout(rect=[0.05, 0, 1, 0.95])
plt.show()
