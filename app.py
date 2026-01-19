from flask import Flask, render_template, jsonify
import requests
import time

app = Flask(__name__)

# -------- CONFIG --------
CHANNEL_ID = "3215937"
READ_API_KEY = "PIPAGBEKOVRTKQDB"

RATE_THRESHOLD = 0.2      # °C per second
RUNAWAY_TIME = 10         # seconds
GAS_THRESHOLD = 3700
SMOKE_THRESHOLD = 3700
# ------------------------

last_temp = None
last_time = None
rise_start = None

def fetch_data():
    global last_temp, last_time, rise_start

    url = f"https://api.thingspeak.com/channels/{CHANNEL_ID}/feeds/last.json?api_key={READ_API_KEY}"
    d = requests.get(url).json()

    temp = float(d["field1"])
    co = int(float(d["field2"]))
    smoke = int(float(d["field3"]))
    relay = "ON" if d["field4"] == "1" else "OFF"

    now = time.time()
    status = "NORMAL"

    if last_temp is not None:
        dt = now - last_time
        dT = temp - last_temp

        if dt > 0:
            rate = dT / dt

            if rate >= RATE_THRESHOLD:
                if rise_start is None:
                    rise_start = now

                elapsed = now - rise_start
                if elapsed >= RUNAWAY_TIME:
                    status = "THERMAL RUNAWAY DETECTED"
                else:
                    status = f"VEHICLE AUTO-CUTOFF's IN {int(RUNAWAY_TIME - elapsed)}s"
            else:
                rise_start = None
    else:
        rise_start = None

    last_temp = temp
    last_time = now

    if co >= GAS_THRESHOLD or smoke >= SMOKE_THRESHOLD:
        status = "GAS DETECTED"

    return {
        "temp": round(temp, 2),
        "co": co,
        "smoke": smoke,
        "relay": relay,
        "status": status
    }

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/data")
def data():
    return jsonify(fetch_data())

if __name__ == "__main__":
    app.run(debug=True)
