"""
=============================================================================
Real-Time Resource Monitor - Dash Web Dashboard
=============================================================================

PURPOSE:
  A web-based dashboard for visualizing system resource data collected by
  real_time_monitor.c. Provides interactive graphs, alerting, and event logging.

FEATURES:
  - Multi-core CPU usage stacked area chart
  - Dual-axis graph overlaying Temperature and Fan RPM
  - Event log showing CPU spikes with responsible processes
  - Red alert banner when CPU temperature exceeds 80°C
  - Dark-themed UI for comfortable viewing
  - Auto-refresh every 2 seconds

USAGE:
  python app.py

Then open http://127.0.0.1:8050 in your browser.

REQUIRES:
  - real_time_monitor.c running in another terminal
  - Python packages: dash, plotly, pandas

=============================================================================
"""

import dash
from dash import dcc, html
from dash.dependencies import Input, Output
import plotly.graph_objs as go
import pandas as pd
from datetime import datetime
import os

# =============================================================================
# Configuration
# =============================================================================
LOG_FILE = 'system_monitor_log.txt'  # Must match real_time_monitor.c output
TEMP_ALERT_THRESHOLD = 80.0          # Temperature (°C) to trigger alert
REFRESH_INTERVAL_MS = 2000           # Dashboard refresh interval

# =============================================================================
# Dash App Setup
# =============================================================================
app = dash.Dash(__name__, external_stylesheets=['https://codepen.io/chriddyp/pen/bWLwgP.css'])
app.title = "Advanced Real-Time Resource Monitor"

# =============================================================================
# Layout Definition
# =============================================================================
app.layout = html.Div(style={'backgroundColor': '#1e1e1e', 'color': 'white'}, children=[
    # Alert banner (hidden by default)
    html.Div(id='alert-banner', style={'display': 'none'}),

    # Header
    html.H1('Real-Time System Monitor', style={'textAlign': 'center', 'padding': '20px'}),

    # Live status text
    html.Div(id='live-update-text', style={'textAlign': 'center', 'padding': '10px'}),

    # Graphs container
    html.Div([
        dcc.Graph(id='live-update-graph-cpu'),
        dcc.Graph(id='live-update-graph-temp-fan'),
    ], style={'padding': '20px'}),

    # Refresh interval timer
    dcc.Interval(id='interval-component', interval=REFRESH_INTERVAL_MS, n_intervals=0),

    # Event log table
    html.Div(style={'padding': '20px'}, children=[
        html.H3('Event Log (Top Processes During Spikes)'),
        html.Table(id='event-log-table', style={'width': '100%'})
    ])
])

# =============================================================================
# Callback Functions
# =============================================================================
@app.callback(
    [Output('live-update-graph-cpu', 'figure'),
     Output('live-update-graph-temp-fan', 'figure'),
     Output('live-update-text', 'children'),
     Output('event-log-table', 'children'),
     Output('alert-banner', 'style'),
     Output('alert-banner', 'children')],
    [Input('interval-component', 'n_intervals')]
)
def update_graph_live(n):
    """
    Main callback function that updates all dashboard components.
    Called every REFRESH_INTERVAL_MS milliseconds.

    Returns:
        tuple: (cpu_figure, temp_fan_figure, status_text, event_table, alert_style, alert_text)
    """
    try:
        df = pd.read_csv(LOG_FILE, on_bad_lines='skip')
        df['Timestamp'] = pd.to_datetime(df['Timestamp'], errors='coerce')
        df.dropna(subset=['Timestamp'], inplace=True)
    except Exception as e:
        return (go.Figure(), go.Figure(),
                f"Waiting for data... ({e})", [],
                {'display': 'none'}, "")

    if df.empty:
        return go.Figure(), go.Figure(), "Waiting for data...", [], {'display': 'none'}, ""

    # Identify core columns (CPU0, CPU1, CPU2, ...)
    core_cols = [c for c in df.columns if c.startswith('CPU') and c[-1].isdigit()]

    # ==========================================================================
    # Graph 1: Multi-core CPU Breakdown (Stacked Area Chart)
    # ==========================================================================
    fig_cpu = go.Figure()
    for col in core_cols:
        fig_cpu.add_trace(go.Scatter(
            x=df['Timestamp'],
            y=pd.to_numeric(df[col], errors='coerce'),
            mode='lines',
            stackgroup='one',
            name=col
        ))

    fig_cpu.update_layout(
        plot_bgcolor='#3c3c3c',
        paper_bgcolor='#1e1e1e',
        font_color='white',
        title='Per-Core CPU Usage (Stacked)',
        yaxis_title='Usage (%)',
        margin=dict(l=40, r=40, t=40, b=40)
    )

    # ==========================================================================
    # Graph 2: Thermal & Cooling Overlay (Dual Y-Axis)
    # ==========================================================================
    fig_temp_fan = go.Figure()

    if 'CPU_Temp' in df.columns:
        fig_temp_fan.add_trace(go.Scatter(
            x=df['Timestamp'],
            y=pd.to_numeric(df['CPU_Temp'], errors='coerce'),
            name='Temperature (°C)',
            line=dict(color='magenta', width=2),
            yaxis='y1'
        ))

    if 'Fan_RPM' in df.columns:
        fig_temp_fan.add_trace(go.Scatter(
            x=df['Timestamp'],
            y=pd.to_numeric(df['Fan_RPM'], errors='coerce'),
            name='Fan RPM',
            line=dict(color='cyan', width=2, dash='dot'),
            yaxis='y2'
        ))

    fig_temp_fan.update_layout(
        plot_bgcolor='#3c3c3c',
        paper_bgcolor='#1e1e1e',
        font_color='white',
        title='Thermal & Cooling Overlay',
        yaxis=dict(
            title='Temperature (°C)',
            title_font=dict(color='magenta'),
            tickfont=dict(color='magenta')
        ),
        yaxis2=dict(
            title='Fan Speed (RPM)',
            title_font=dict(color='cyan'),
            tickfont=dict(color='cyan'),
            overlaying='y',
            side='right'
        ),
        margin=dict(l=40, r=40, t=40, b=40)
    )

    # ==========================================================================
    # Status Text and Alerting
    # ==========================================================================
    latest = df.iloc[-1]
    temp_val = pd.to_numeric(latest.get('CPU_Temp', 0), errors='coerce')
    live_text = (f"Latest: Total CPU: {latest.get('CPU_Total', 'N/A')}% | "
                 f"Temp: {temp_val}°C | Fan: {latest.get('Fan_RPM', 'N/A')} RPM")

    alert_style, alert_text = {'display': 'none'}, ""
    if pd.notna(temp_val) and temp_val > TEMP_ALERT_THRESHOLD:
        alert_style = {
            'padding': '15px',
            'textAlign': 'center',
            'fontWeight': 'bold',
            'fontSize': '20px',
            'backgroundColor': 'red',
            'color': 'white',
            'display': 'block'
        }
        alert_text = f"⚠️ WARNING: High Temperature Detected ({temp_val}°C) ⚠️"

    # ==========================================================================
    # Event Log Table (CPU Spikes with Top Processes)
    # ==========================================================================
    table_header = [
        html.Tr([html.Th('Timestamp'), html.Th('CPU Total (%)'), html.Th('Top Process')])
    ]
    table_rows = []

    if 'Top_Process' in df.columns:
        spike_events = df.dropna(subset=['Top_Process'])
        valid_spikes = spike_events[spike_events['Top_Process'].astype(str) != 'N/A']
        table_rows = [
            html.Tr([
                html.Td(row['Timestamp'].strftime('%Y-%m-%d %H:%M:%S')),
                html.Td(str(row.get('CPU_Total', ''))),
                html.Td(str(row['Top_Process']))
            ])
            for _, row in valid_spikes.tail(10).iterrows()
        ]

    if not table_rows:
        table_rows = [
            html.Tr([html.Td('No spikes recorded.', colSpan=3, style={'textAlign': 'center'})])
        ]

    return fig_cpu, fig_temp_fan, live_text, table_header + table_rows, alert_style, alert_text


# =============================================================================
# Main Entry Point
# =============================================================================
if __name__ == '__main__':
    print("=" * 50)
    print("  Real-Time Resource Monitor - Web Dashboard")
    print("=" * 50)
    print(f"Log file: {LOG_FILE}")
    print(f"Alert threshold: {TEMP_ALERT_THRESHOLD}°C")
    print(f"Refresh interval: {REFRESH_INTERVAL_MS}ms")
    print("=" * 50)
    print("\nOpen http://127.0.0.1:8050 in your browser\n")
    print("Press Ctrl+C to stop the server\n")

    app.run(debug=True, port=8051)
