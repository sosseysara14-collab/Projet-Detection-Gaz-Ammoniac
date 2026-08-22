import streamlit as st
import serial
import time
import pandas as pd
import os
from datetime import datetime

# --- CONFIGURATION DU CHEMIN DE SAUVEGARDE SUR LE BUREAU ---
# Indique le dossier 'dashboard.py' situé sur le Bureau
bureau_path = os.path.join(os.path.expanduser("~"), "Desktop", "dashboard.py")

# Crée le dossier s'il n'existe pas encore
os.makedirs(bureau_path, exist_ok=True)

# Fichier CSV final dans ce dossier
csv_filepath = os.path.join(bureau_path, "historique_fuites.csv")

# --- CONFIGURATION DU PORT SERIE ---
PORT_SERIE = 'COM7' 
BAUD_RATE = 9600

st.set_page_config(page_title="Supervision Fuite Ammoniac", layout="wide")

st.title(" Tableau de Bord de Supervision - Fuite d'Ammoniac")
st.markdown(f" *Fichier d'historique sauvegardé dans : `{csv_filepath}`*")
st.markdown("---")

# Initialisation de la connexion série
@st.cache_resource
def init_serial():
    try:
        ser = serial.Serial(PORT_SERIE, BAUD_RATE, timeout=0.1)
        time.sleep(2)
        return ser
    except Exception as e:
        return None

ser = init_serial()

if ser is None or not ser.is_open:
    st.error(f" Impossible de se connecter sur le port {PORT_SERIE}. Assurez-vous que l'Arduino IDE ou son moniteur série est bien FERMÉ !")
    st.stop()

# Emplacement des indicateurs visuels (Metrics)
col1, col2, col3, col4 = st.columns(4)
metric_gaz = col1.empty()
metric_temp = col2.empty()
metric_hum = col3.empty()
metric_state = col4.empty()

st.markdown("---")
st.subheader("⚙️ État des Actionneurs")
col_rel, col_serv = st.columns(2)
status_relais = col_rel.empty()
status_servo = col_serv.empty()

st.markdown("---")
st.subheader(" Historique des Détections et Alertes")
table_historique = st.empty()

# Charger l'historique existant s'il existe déjà sur le disque
if 'historique' not in st.session_state:
    if os.path.exists(csv_filepath):
        try:
            df_existing = pd.read_csv(csv_filepath)
            st.session_state.historique = df_existing.to_dict('records')
        except:
            st.session_state.historique = []
    else:
        st.session_state.historique = []

# Stockage des dernières valeurs en mémoire globale
if 'last_data' not in st.session_state:
    st.session_state.last_data = {
        "gaz": 0, "temp": "25.0 °C", "hum": "50.0 %", 
        "state": "NORMAL", "relais": "OFF", "servo": "FERME"
    }

# --- LECTURE EN TEMPS RÉEL (FLUIDE & SANS DECALAGE) ---
if ser.in_waiting > 0:
    lines = ser.read_all().decode('utf-8', errors='ignore').split('\n')
    
    for ligne in lines:
        ligne = ligne.strip()
        
        if "Valeur Gaz" in ligne or "Gaz Value" in ligne:
            try:
                st.session_state.last_data["gaz"] = int(ligne.split(":")[-1].strip())
            except: pass

        elif "Temperature" in ligne:
            try:
                st.session_state.last_data["temp"] = ligne.split(":")[-1].strip()
            except: pass

        elif "Humidite" in ligne:
            try:
                st.session_state.last_data["hum"] = ligne.split(":")[-1].strip()
            except: pass

        elif "Etat Syst" in ligne or "Etat Systeme" in ligne:
            st.session_state.last_data["state"] = ligne.split(":")[-1].strip()

        elif "Relais" in ligne:
            st.session_state.last_data["relais"] = ligne.split(":")[-1].strip()

        elif "Servo" in ligne:
            st.session_state.last_data["servo"] = ligne.split(":")[-1].strip()

# --- MISE À JOUR VISUELLE ---
data = st.session_state.last_data

metric_gaz.metric("Concentration Gaz (ADC)", f"{data['gaz']}")
metric_temp.metric("Température", f"{data['temp']}")
metric_hum.metric("Humidité", f"{data['hum']}")

etat = data["state"]
if "DANGER" in etat:
    metric_state.error(f"État : {etat}")
elif "WARNING" in etat:
    metric_state.warning(f"État : {etat}")
else:
    metric_state.success(f"État : {etat}")

status_relais.info(f"Relais Ventilation : **{data['relais']}**")
status_servo.info(f"Vanne d'Urgence : **{data['servo']}**")

# --- SAUVEGARDE DANS LE DOSSIER DU BUREAU ---
if ("DANGER" in etat or "WARNING" in etat) and (len(st.session_state.historique) == 0 or st.session_state.historique[-1]["État"] != etat):
    horodatage = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    nouvel_event = {
        "Horodatage": horodatage,
        "État": etat,
        "Valeur Gaz": data["gaz"],
        "Température": data["temp"]
    }
    st.session_state.historique.append(nouvel_event)
    
    # Enregistrement explicite dans C:\Users\...\Desktop\dashboard.py\historique_fuites.csv
    pd.DataFrame(st.session_state.historique).to_csv(csv_filepath, index=False)

if len(st.session_state.historique) > 0:
    table_historique.dataframe(pd.DataFrame(st.session_state.historique), use_container_width=True)

time.sleep(0.2)
st.rerun()
