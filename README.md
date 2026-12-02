# 🚦 Smart Traffic Light — Système IoT de Régulation Adaptative du Trafic

Projet de Fin de Module (PFM) — **Internet des Objets (IoT)**  
Faculté des Sciences Semlalia (FSSM) — Université Cadi Ayyad, Marrakech

---

## 🔗 Liens du projet

* **Simulation interactive Wokwi :** [https://wokwi.com/projects/482167790119164929](https://wokwi.com/projects/482167790119164929)
* **Dépôt GitHub :** `https://github.com/<utilisateur>/smart_traffic_project`

---

## 🏗️ Architecture système en 4 couches

Le système repose sur une architecture IoT modulaire en **quatre couches** permettant une régulation locale temps réel, une communication réseau légère et une supervision à distance :

1. **Couche 1 — Perception et actionnement (`ESP32` / Simulation `Wokwi`) :**
   * Firmware C++ structuré en **Programmation Orientée Objet (POO)** réparti sur 8 fichiers.
   * **12 capteurs ultrasoniques `HC-SR04`** (3 par voie : Nord, Est, Sud, Ouest), regroupés en deux axes (**Groupe 0 : NS** et **Groupe 1 : EW**), avec filtrage anti-rebond et isolation automatique après `5` échecs consécutifs.
   * **Capteur `DHT22`** (température et humidité) pour adapter la durée du feu orange (`3 s` en temps normal, `4 s` si chaussée humide $H \ge 80\,\%$ ou risque de verglas $T \le 3\,^\circ\text{C}$).
   * **3 registres à décalage `74HC595`** pilotant **20 LEDs** (feux véhicules, feux piétons et indicateurs d'état).
   * Régulation adaptative (`15 s`, `30 s`, `60 s`, `90 s`), coupure anticipée (*Early Clear* après `5 s` sans détection sur l'axe actif), marge de sécurité piétons (`+2 s` après passage au rouge, extinction anticipée `-3 s` et *anti-starvation* à `150 s`), phase **Tout-Rouge (`1 s`)** et autonomie complète en cas de coupure réseau.

2. **Couche 2 — Réseau et passerelle (`Wi-Fi` / `MQTT`) :**
   * Connexion non bloquante de l'ESP32 au réseau Wi-Fi et au broker MQTT (**HiveMQ**).
   * Publication périodique de la télémétrie au format **JSON** sur le topic :
     `smartcity/intersection01/telemetry`
   * Écoute des commandes distantes sur le topic :
     `smartcity/intersection01/cmd`

3. **Couche 3 — Traitement, logique métier et stockage (`Python` / `MySQL`) :**
   * Service backend `couche3_traitement.py` abonné au flux de télémétrie MQTT.
   * Estimation des émissions de **$\text{CO}_2$** selon les véhicules arrêtés et les niveaux de congestion.
   * Évaluation de règles automatiques / alertes et enregistrement sécurisé (requêtes paramétrées) dans **MySQL** (`traffic_history`, `decision_logs`).

4. **Couche 4 — Application et supervision (`Node-RED Dashboard`) :**
   * Interface de supervision temps réel accessible sur `http://127.0.0.1:1880/ui`.
   * Visualisation du carrefour, des niveaux de congestion, des données météo (`DHT22`), de l'estimation $\text{CO}_2$, de l'état des capteurs et des données archivées dans MySQL.
   * Pilotage distant avec **hiérarchie stricte des priorités** :
     **Manuel (`M0`–`M3`, `M-`) > Urgence (`E0`–`E3`, `E-`) > Automatique (`A`)**, avec anti-spam (`1 s`) et expiration automatique des modes forcés (`300 s`).

---

## 📁 Organisation du dépôt

```text
smart_traffic_project/
├── esp32_wokwi/
│   ├── sketch.ino               # Point d'entrée et boucle principale non bloquante
│   ├── Config.h                 # Constantes, broches et temporisations
│   ├── UltrasonicSensor.h       # Mesure HC-SR04, filtrage et détection de panne
│   ├── Road.h                   # Gestion d'une voie (3 capteurs et niveau de trafic)
│   ├── EnvironmentMonitor.h     # Lecture DHT22 et détection chaussée humide/verglas
│   ├── ShiftRegisterChain.h     # Pilotage série des 3× 74HC595
│   ├── TrafficController.h      # Machine à états, durées adaptatives et sécurité
│   ├── MqttConnectivity.h       # Gestion Wi-Fi/MQTT et réception des commandes
│   ├── diagram.json             # Schéma du circuit dans Wokwi
│   ├── libraries.txt            # Dépendances logicielles ESP32/Wokwi
│   └── wokwi-project.txt        # Référence du projet Wokwi
├── couche3_traitement.py        # Script Python (MQTT, CO2, règles et MySQL)
├── smart_traffic.sql            # Script SQL de création des tables MySQL
├── flows.json                   # Export des flux Node-RED Dashboard
└── README.md                    # Documentation générale du projet
```

---

## ⚙️ Installation et exécution

### 1. Base de données MySQL
* Créer la base de données dans MySQL puis importer `smart_traffic.sql` afin d'initialiser les tables (`traffic_history`, `decision_logs`).

### 2. Simulation matérielle (Wokwi)
* Ouvrir le lien Wokwi : [https://wokwi.com/projects/482167790119164929](https://wokwi.com/projects/482167790119164929).
* Cliquer sur **Start the simulation** pour démarrer la télémétrie MQTT.

### 3. Service de traitement Python
Installer les dépendances nécessaires puis lancer le script depuis le dossier du projet :

```powershell
pip install paho-mqtt mysql-connector-python
python couche3_traitement.py
```

### 4. Tableau de bord Node-RED
1. Ouvrir l'éditeur Node-RED sur `http://127.0.0.1:1880`.
2. Importer `flows.json` (`Menu ☰ -> Import`) et cliquer sur **Deploy**.
3. Accéder au tableau de bord sur `http://127.0.0.1:1880/ui`.

---

## 👨‍🎓 Répartition de l'équipe

* **Zin-eddine YAHYA** — Couche Perception & Couche Réseau (ESP32, Wokwi, Wi-Fi / MQTT).
* **Youssef FOUTTOUH** — Couche Traitement & Stockage (Python, règles/$\text{CO}_2$, MySQL).
* **Walid AIT GHALM** — Couche Application (Tableau de bord Node-RED).
