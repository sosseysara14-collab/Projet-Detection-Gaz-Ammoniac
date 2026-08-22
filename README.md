# Système Intelligent de Détection de Fuite d'Ammoniac (IoT & SCADA)

Ce projet présente un prototype complet de détection et de prévention contre les fuites de gaz ammoniac. Il combine une architecture matérielle Arduino, un système d'alarme de sécurité verrouillée, des actionneurs d'urgence et un tableau de bord de supervision en temps réel développé sous Python avec Streamlit.

---

## Structure du Projet

* `arduino/` : Code C++ compilé dans l'Arduino IDE pour la gestion matérielle en local.
* `dashboard/` : Application Python / Streamlit pour la supervision SCADA et l'archivage CSV.
* `wokwi/` : Fichiers de simulation virtuelle (`sketch.ino`, `diagram.json`).

---

## Fonctionnalités Clés

- **Surveillance Multi-capteurs :** Détection continue de la concentration de gaz (MQ-2) et des conditions ambiantes (DHT22).
- **Alarme Industrielle Verrouillée :** Une fois le seuil de **DANGER** atteint, l'alarme reste active jusqu'à une réinitialisation manuelle via le bouton **RESET**.
- **Actionneurs d'Urgence :** Activation automatique de la ventilation (Relais) et fermeture/ouverture de la vanne de sécurité (Servomoteur).
- **Supervision & Historique :** Interface graphique Streamlit synchronisée via liaison série USB/RS-232 avec exportation automatique des événements au format CSV.



---

## Simulation en Ligne

Vous pouvez tester et modifier le circuit interactif directement sur Wokwi.
