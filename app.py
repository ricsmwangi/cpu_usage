import dash
from dash import dcc, html
from dash.dependencies import Input, Output
import plotly.graph_objs as go
import pandas as pd
from datetime import datetime

# Initialize the Dash app
app = dash.Dash(__name__, external_stylesheets=['https://codepen.io/chriddyp/pen/bWLwgP.css'])
app.title = "Ollama Resource Monitor"

# App layout
app.layout = html.Div(style={'backgroundColor': '#1e1e1e', 'color': 'white'}, children=[
    html.H1(
        children='Ollama Real-Time Resource Monitor',
        style={'textAlign': 'center', 'padding': '20px'}
    ),
    
    html.Div(id='live-update-text', style={'textAlign': 'center', 'padding': '10px'}),
    
    dcc.Graph(id='live-update-graph-cpu'),
    dcc.Graph(id='live-update-graph-temp'),
    
    dcc.Interval(
        id='interval-component',
        interval=2*1000,  # in milliseconds
        n_intervals=0
    ),
    
    html.Div(style={'padding': '20px'}, children=[
        html.H3('Event Log (CPU Spikes > 50%)'),
        html.Table(id='event-log-table', style={'width': '100%'})
    ])
])

# Callback to update graphs and text
@app.callback(
    [Output('live-update-graph-cpu', 'figure'),
     Output('live-update-graph-temp', 'figure'),
     Output('live-update-text', 'children'),
     Output('event-log-table', 'children')],
    [Input('interval-component', 'n_intervals')]
)
def update_graph_live(n):
    try:
        # Read the CSV file manually to handle malformed lines with commas in process names
        data = []
        with open('ollama_monitor_log.txt', 'r') as f:
            for line in f:
                line = line.strip()
                # Skip empty lines, comments, and header lines
                if not line or line.startswith('-') or line.startswith('Timestamp'):
                    continue
                # Split only on first 3 commas to handle commas in process name
                parts = line.split(',', 3)
                if len(parts) >= 3:
                    timestamp = parts[0]
                    cpu_usage = parts[1]
                    cpu_temp = parts[2]
                    top_process = parts[3] if len(parts) > 3 else 'N/A'
                    data.append({
                        'Timestamp': timestamp,
                        'CPU Usage (%)': cpu_usage,
                        'CPU Temp (°C)': cpu_temp,
                        'Top Process': top_process
                    })

        df = pd.DataFrame(data)

        if df.empty:
            return {}, {}, "Log file is empty. Waiting for data...", []

        # Data cleaning
        df['Timestamp'] = pd.to_datetime(df['Timestamp'], errors='coerce')
        df.dropna(subset=['Timestamp'], inplace=True)
        df['CPU Temp (°C)'] = pd.to_numeric(df['CPU Temp (°C)'], errors='coerce')
        df['CPU Usage (%)'] = pd.to_numeric(df['CPU Usage (%)'], errors='coerce')
        df['Top Process'].fillna('N/A', inplace=True)


    except FileNotFoundError:
        return {}, {}, "Log file not found. Waiting for data...", []
    except Exception as e:
        print(f"Error during data processing: {e}")
        return {}, {}, f"An error occurred: {str(e)}", []


    # --- Create Figures ---
    fig_cpu = go.Figure()
    fig_temp = go.Figure()

    # Add traces
    fig_cpu.add_trace(go.Scatter(x=df['Timestamp'], y=df['CPU Usage (%)'], name='CPU Usage',
                                 line=dict(color='cyan', width=2), mode='lines'))
    fig_temp.add_trace(go.Scatter(x=df['Timestamp'], y=df['CPU Temp (°C)'], name='CPU Temp',
                                  line=dict(color='magenta', width=2), mode='lines'))

    # Style figures
    for fig in [fig_cpu, fig_temp]:
        fig.update_layout(
            plot_bgcolor='#3c3c3c',
            paper_bgcolor='#1e1e1e',
            font_color='white',
            xaxis=dict(gridcolor='gray'),
            yaxis=dict(gridcolor='gray'),
            uirevision='true' # Persist zoom/pan across updates
        )
    fig_cpu.update_layout(title_text='CPU Usage Over Time', yaxis_title='CPU Usage (%)')
    fig_temp.update_layout(title_text='CPU Temperature Over Time', yaxis_title='CPU Temp (°C)')

    # --- Live Text Update ---
    if not df.empty:
        latest_row = df.iloc[-1]
        live_text = f"Latest Reading: CPU: {latest_row['CPU Usage (%)']:.2f}% | Temp: {latest_row['CPU Temp (°C)']:.2f}°C"
    else:
        live_text = "Waiting for data..."

    # --- Event Log for Spikes ---
    spike_events = df[df['Top Process'] != 'N/A']
    table_header = [html.Tr([html.Th('Timestamp'), html.Th('CPU Usage (%)'), html.Th('Top Process')])]
    
    if not spike_events.empty:
        table_rows = [html.Tr([
            html.Td(row['Timestamp'].strftime('%Y-%m-%d %H:%M:%S')),
            html.Td(f"{row['CPU Usage (%)']:.2f}"),
            html.Td(row['Top Process'])
        ]) for i, row in spike_events.tail(10).iterrows()]
    else:
        table_rows = [html.Tr([html.Td('No CPU spikes recorded yet.', colSpan=3, style={'textAlign': 'center'})])]

    return fig_cpu, fig_temp, live_text, table_header + table_rows


if __name__ == '__main__':
    app.run(debug=True)
