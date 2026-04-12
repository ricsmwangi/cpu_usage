import dash
from dash import dcc, html
from dash.dependencies import Input, Output
import plotly.graph_objs as go
import pandas as pd
from datetime import datetime
import os

app = dash.Dash(__name__, external_stylesheets=['https://codepen.io/chriddyp/pen/bWLwgP.css'])
app.title = "Ollama Advanced Resource Monitor"

app.layout = html.Div(style={'backgroundColor': '#1e1e1e', 'color': 'white'}, children=[
    html.Div(id='alert-banner', style={'display': 'none'}),
    html.H1('Ollama Real-Time Advanced Monitor', style={'textAlign': 'center', 'padding': '20px'}),
    html.Div(id='live-update-text', style={'textAlign': 'center', 'padding': '10px'}),
    
    html.Div([
        dcc.Graph(id='live-update-graph-cpu'),
        dcc.Graph(id='live-update-graph-temp-fan'),
    ], style={'padding': '20px'}),
    
    dcc.Interval(id='interval-component', interval=2*1000, n_intervals=0),
    html.Div(style={'padding': '20px'}, children=[
        html.H3('Event Log (Top Processes During Spikes)'),
        html.Table(id='event-log-table', style={'width': '100%'})
    ])
])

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
    try:
        df = pd.read_csv('ollama_monitor_log.txt', on_bad_lines='skip')
        df['Timestamp'] = pd.to_datetime(df['Timestamp'], errors='coerce')
        df.dropna(subset=['Timestamp'], inplace=True)
    except Exception as e:
        return go.Figure(), go.Figure(), f"Waiting for data... ({e})", [], {'display': 'none'}, ""

    if df.empty:
        return go.Figure(), go.Figure(), "Waiting for data...", [], {'display': 'none'}, ""

    core_cols = [c for c in df.columns if c.startswith('CPU') and c[-1].isdigit()]
    
    # 1. Multi-core Breakdown (Stacked Area Chart)
    fig_cpu = go.Figure()
    for col in core_cols:
        fig_cpu.add_trace(go.Scatter(x=df['Timestamp'], y=pd.to_numeric(df[col], errors='coerce'),
                                     mode='lines', stackgroup='one', name=col))
    
    fig_cpu.update_layout(plot_bgcolor='#3c3c3c', paper_bgcolor='#1e1e1e', font_color='white',
                          title='Per-Core CPU Usage (Stacked)', yaxis_title='Usage (%)', margin=dict(l=40, r=40, t=40, b=40))

    # 2. Overlay Thermal Behavior and Fan RPM
    fig_temp_fan = go.Figure()
    if 'CPU_Temp' in df.columns:
        fig_temp_fan.add_trace(go.Scatter(x=df['Timestamp'], y=pd.to_numeric(df['CPU_Temp'], errors='coerce'),
                                          name='Temperature (°C)', line=dict(color='magenta', width=2), yaxis='y1'))
    if 'Fan_RPM' in df.columns:
        fig_temp_fan.add_trace(go.Scatter(x=df['Timestamp'], y=pd.to_numeric(df['Fan_RPM'], errors='coerce'),
                                          name='Fan RPM', line=dict(color='cyan', width=2, dash='dot'), yaxis='y2'))

    fig_temp_fan.update_layout(
        plot_bgcolor='#3c3c3c', paper_bgcolor='#1e1e1e', font_color='white',
        title='Thermal & Cooling Overlay', 
        yaxis=dict(title='Temperature (°C)', title_font=dict(color='magenta'), tickfont=dict(color='magenta')),
        yaxis2=dict(title='Fan Speed (RPM)', title_font=dict(color='cyan'), tickfont=dict(color='cyan'), overlaying='y', side='right'),
        margin=dict(l=40, r=40, t=40, b=40)
    )

    # 3. Handle Alerting for TEMP > 80C
    latest = df.iloc[-1]
    temp_val = pd.to_numeric(latest.get('CPU_Temp', 0), errors='coerce')
    live_text = f"Latest: Total CPU: {latest.get('CPU_Total', 'N/A')}% | Temp: {temp_val}°C | Fan: {latest.get('Fan_RPM', 'N/A')} RPM"

    alert_style, alert_text = {'display': 'none'}, ""
    if pd.notna(temp_val) and temp_val > 80.0:
        alert_style = {'padding': '15px', 'textAlign': 'center', 'fontWeight': 'bold', 'fontSize': '20px', 'backgroundColor': 'red', 'color': 'white', 'display': 'block'}
        alert_text = f"🚨 WARNING: High Temperature Detected ({temp_val}°C) 🚨"

    # Event table for spikes
    table_header = [html.Tr([html.Th('Timestamp'), html.Th('CPU Total (%)'), html.Th('Top Process')])]
    table_rows = []
    if 'Top_Process' in df.columns:
        spike_events = df.dropna(subset=['Top_Process'])
        valid_spikes = spike_events[spike_events['Top_Process'].astype(str) != 'N/A']
        table_rows = [html.Tr([html.Td(row['Timestamp'].strftime('%Y-%m-%d %H:%M:%S')),
                               html.Td(str(row.get('CPU_Total', ''))),
                               html.Td(str(row['Top_Process']))]) for _, row in valid_spikes.tail(10).iterrows()]

    if not table_rows:
        table_rows = [html.Tr([html.Td('No spikes recorded.', colSpan=3, style={'textAlign': 'center'})])]

    return fig_cpu, fig_temp_fan, live_text, table_header + table_rows, alert_style, alert_text

if __name__ == '__main__':
    app.run(debug=True, port=8050)
