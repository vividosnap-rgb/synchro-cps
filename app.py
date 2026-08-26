import streamlit as st
import pandas as pd
import serial
import time

st.set_page_config(
    page_title="SYNCHRO-CPS | Digital Twin",
    page_icon="⚡",
    layout="wide",
)

st.markdown("""
    <style>
    .main { background-color: #0e1117; }
    div[data-testid="stMetricValue"] { font-size: 28px; }
    </style>
""", unsafe_allow_html=True)

st.title("⚡ SYNCHRO-CPS: Live Edge Intelligence Mirror")
st.caption("Cross-Modal Anomaly Isolation & Cyber-Physical Telemetry")

# Sidebar
port = st.sidebar.text_input("Serial Port", value="COM6")
baud = st.sidebar.number_input("Baud Rate", value=115200)

if "telemetry" not in st.session_state:
    st.session_state.telemetry = pd.DataFrame(columns=["Time", "Vib_Delta", "Temp_Diff", "State"])
if "ser" not in st.session_state:
    st.session_state.ser = None

if st.sidebar.button("Connect Serial"):
    try:
        st.session_state.ser = serial.Serial(port, baud, timeout=0.01)
        st.sidebar.success(f"Connected to {port}")
    except Exception as e:
        st.sidebar.error(f"Error: {e}")

# Fast auto-refreshing fragment UI (updates isolated components without full page reloads)
@st.fragment(run_every=0.1)
def render_live_dashboard():
    ser = st.session_state.ser
    if ser and ser.is_open:
        # Flush outdated buffer build-up to read ONLY the latest telemetry line
        while ser.in_waiting > 100:
            ser.readline()

        # Grab latest complete line
        latest_line = None
        while ser.in_waiting:
            line = ser.readline().decode('utf-8', errors='ignore').strip()
            if line and ',' in line:
                latest_line = line

        if latest_line:
            parts = latest_line.split(',')
            if len(parts) == 4:
                try:
                    ts = float(parts[0]) / 1000.0
                    vib = float(parts[1])
                    temp = float(parts[2])
                    state = int(parts[3])

                    new_row = pd.DataFrame([{"Time": ts, "Vib_Delta": vib, "Temp_Diff": temp, "State": state}])
                    st.session_state.telemetry = pd.concat([st.session_state.telemetry, new_row], ignore_index=True).tail(50)
                except ValueError:
                    pass

    # Layout Components
    col1, col2, col3, col4 = st.columns(4)
    df = st.session_state.telemetry

    if not df.empty:
        last = df.iloc[-1]
        state_map = {0: "SYSTEM NORMAL", 1: "CRITICAL FAULT", 2: "THERMAL DRIFT", 3: "SYSTEM OVERLOAD"}
        
        col1.metric("Vibration Delta", f"{last['Vib_Delta']:.2f} m/s²")
        col2.metric("Thermal Delta", f"{last['Temp_Diff']:.2f} °C")
        col3.metric("System State", state_map.get(int(last['State']), "UNKNOWN"))
        col4.metric("Buzzer Status", "🔊 ACTIVE" if int(last['State']) in [1, 3] else "🔇 SILENT")

        chart_df = df.set_index("Time")[["Vib_Delta", "Temp_Diff"]]
        st.line_chart(chart_df)
    else:
        st.info("Click 'Connect Serial' in the sidebar to stream live telemetry.")

render_live_dashboard()