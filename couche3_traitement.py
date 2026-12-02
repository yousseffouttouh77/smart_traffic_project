import json
import time
import paho.mqtt.client as mqtt
import mysql.connector

# ================= CONFIGURATION =================
MQTT_BROKER = "broker.hivemq.com"
MQTT_PORT = 1883
TOPIC_TEL = "smartcity/intersection01/telemetry"
TOPIC_CMD = "smartcity/intersection01/cmd"

DB_CONFIG = {
    "host": "127.0.0.1",
    "user": "root",
    "password": "",           # beddelha ila 3ndek mot de passe MySQL
    "database": "smart_traffic"
}

CMD_COOLDOWN_S = 6            # anti-spam côté serveur (> 5 s)

# ================= ÉTAT DU MOTEUR DE DÉCISION =================
backend_forced_group = None   # None, 0 (NS), ou 1 (EW)
last_cmd_time = 0
last_wet_state = False
last_fault_str = "...."

# ================= CONNEXION BASE DE DONNÉES =================
db = mysql.connector.connect(**DB_CONFIG)
cursor = db.cursor()

def ensure_db():
    global db, cursor
    if not db.is_connected():
        db.reconnect(attempts=3, delay=2)
        cursor = db.cursor()

def save_telemetry(data):
    ensure_db()
    grp_name = lambda g: "NS" if g == 0 else ("EW" if g == 1 else "--")
    fault_str = "".join("!" if f else "." for f in data.get("faulty", [False]*4))

    # Estimation indicative d'indice pollution (ou None si pas de capteur MQ-135)
    total_cars = data["sensorsActive"][0] + data["sensorsActive"][1]
    pollution_est = round(400.0 + total_cars * 45.0, 1)  # ppm CO2 estimé selon congestion

    sql = """
        INSERT INTO traffic_history
        (level_ns, level_ew, sensors_ns, sensors_ew, active_group, next_group,
         green_ms, mode, faulty_roads, temperature, humidity, env_wet, pollution_ppm)
        VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)
    """
    vals = (
        data["groupLevels"][0], data["groupLevels"][1],
        data["sensorsActive"][0], data["sensorsActive"][1],
        grp_name(data["activeGroup"]), grp_name(data["nextGroup"]),
        data["greenMs"], data["mode"], fault_str,
        data.get("temp"), data.get("humidity"),
        bool(data.get("envWet", False)), pollution_est
    )
    cursor.execute(sql, vals)
    db.commit()
    return fault_str

def log_event(event_type, cmd, reason):
    ensure_db()
    cursor.execute(
        "INSERT INTO decision_logs (event_type, command_sent, reason) VALUES (%s, %s, %s)",
        (event_type, cmd, reason)
    )
    db.commit()
    print(f"[{event_type}] cmd={cmd} | {reason}")

def send_command(client, cmd, reason):
    global last_cmd_time
    now = time.time()
    if now - last_cmd_time < CMD_COOLDOWN_S:
        return False
    client.publish(TOPIC_CMD, cmd)
    last_cmd_time = now
    log_event("DECISION", cmd, reason)
    return True

# ================= RÈGLES DE DÉCISION =================
def apply_decision_rules(client, data, fault_str):
    global backend_forced_group, last_wet_state, last_fault_str

    lvl_ns, lvl_ew = data["groupLevels"]
    active = data["activeGroup"]
    mode = data["mode"]
    wet = bool(data.get("envWet", False))

    # Alertes environnement & pannes (enregistrées uniquement lors d'un changement)
    if wet and not last_wet_state:
        log_event("ALERT", None, f"Chaussee humide/verglas (T={data.get('temp')}C, H={data.get('humidity')}%)")
    last_wet_state = wet

    if fault_str != last_fault_str and "!" in fault_str:
        log_event("ALERT", None, f"Panne capteur detectee ({fault_str})")
    last_fault_str = fault_str

    # Ne jamais perturber une urgence active
    if mode == "emergency":
        backend_forced_group = None
        return

    # Règle 1 : Axe NS encombré (>= 2) et Axe EW vide (0) -> Forcer vert sur NS (M0)
    if lvl_ns >= 2 and lvl_ew == 0:
        if backend_forced_group != 0 and (active != 0 or mode == "auto"):
            if send_command(client, "M0", f"Axe NS encombre (niv {lvl_ns}) et EW vide -> Vert force NS"):
                backend_forced_group = 0

    # Règle 2 : Axe EW encombré (>= 2) et Axe NS vide (0) -> Forcer vert sur EW (M1)
    elif lvl_ew >= 2 and lvl_ns == 0:
        if backend_forced_group != 1 and (active != 1 or mode == "auto"):
            if send_command(client, "M1", f"Axe EW encombre (niv {lvl_ew}) et NS vide -> Vert force EW"):
                backend_forced_group = 1

    # Règle 3 : Retour automatique dès que le déséquilibre disparaît
    elif backend_forced_group is not None:
        ns_done = (backend_forced_group == 0) and (lvl_ns == 0 or lvl_ew >= 1)
        ew_done = (backend_forced_group == 1) and (lvl_ew == 0 or lvl_ns >= 1)
        if ns_done or ew_done:
            if send_command(client, "A", f"Equilibrage trafic (NS={lvl_ns}, EW={lvl_ew}) -> Retour mode auto"):
                backend_forced_group = None

# ================= CALLBACKS MQTT =================
def on_connect(client, userdata, flags, reason_code, properties=None):
    print(f"[MQTT] Connecte ({reason_code}) -> Abonnement a {TOPIC_TEL}")
    client.subscribe(TOPIC_TEL)

def on_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode())
    except Exception as e:
        print("[ERR] JSON invalide:", e)
        return

    fault_str = save_telemetry(data)
    print(f"[DB] Archive OK | actif={'NS' if data['activeGroup']==0 else 'EW'} "
          f"niv={data['groupLevels']} mode={data['mode']} T={data.get('temp')}C H={data.get('humidity')}%")

    apply_decision_rules(client, data, fault_str)

client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2) if hasattr(mqtt, "CallbackAPIVersion") else mqtt.Client()
client.on_connect = on_connect
client.on_message = on_message
client.connect(MQTT_BROKER, MQTT_PORT, 60)

print("Moteur de decision + archivage demarre (Ctrl+C pour arreter)...")
try:
    client.loop_forever()
except KeyboardInterrupt:
    print("\nArret propre.")
finally:
    client.disconnect()
    cursor.close()
    db.close()