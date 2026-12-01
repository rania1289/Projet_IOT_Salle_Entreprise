
# Gestion intelligente de la climatisation et de la consommation énergétique d'une entreprise

## 1- Description du projet
Ce projet consiste à réaliser un système IoT permettant de gérer intelligemment la climatisation et la consommation énergétique d'une salle d'entreprise en mode simulation.

Le projet est réalisé en simulation avec Wokwi.

## 2- Objectifs du projet

Améliorer le confort des occupants.
Réduire le gaspillage énergétique.
Automatiser la climatisation et l'éclairage.
Surveiller la consommation électrique.
Centraliser les données dans une base de données cloud.
Permettre la consultation à distance à travers une interface web.

## 3- Technologies et outils utilisés
- ESP32
- Capteur DHT22
- Capteur de présence PIR
- Capteur de luminosité LDR
- Wokwi
- C++ / Arduino
- Firebase Realtime Database
- Firebase Authentication
- Firebase Hosting
- HTML, CSS et JavaScript

## 4- Architecture IoT en quatre couches

Le système repose sur une architecture IoT organisée en quatre couches :
- Couche Perception : acquisition des informations grâce aux capteurs DHT22, PIR et LDR.
- Couche Passerelle : ESP32 assurant la collecte des données et leur transmission via Wi-Fi.
- Couche Traitement : traitement des données, application des règles de gestion et stockage dans Firebase.
- Couche Application : tableau de bord web permettant de visualiser les mesures, la consommation énergétique et les alertes.

## 5- Fonctionnalités
- Mesure de la température et de l'humidité.
- Détection de présence.
- Détection de luminosité.
- Commande automatique de la climatisation.
- Commande automatique de l'éclairage.
- Suivi de la consommation énergétique.
- Affichage des données sur un tableau de bord web.
- Gestion des alertes de consommation.

## 6-Accès à la simulation ESP32

La simulation électronique du projet est réalisée sur Wokwi.

Lien vers la simulation :
https://wokwi.com/projects/481108318057927681

## 7- Accès au tableau de bord

URL du dashboard : https://gestion-energie-5c418.web.app 

L'accès au tableau de bord nécessite une authentification.
Chaque utilisateur doit utiliser un compte autorisé pour consulter les données.
Aucun identifiant ni mot de passe n'est publié dans ce dépôt GitHub.


## 8- Structure du projet
Projet_IOT_Salle_Entreprise/ : dashboard-energie/ : public/     :  index.html
                                                                :  style.css
                                                                :  script.js
                                                                :   salle_entreprise.png
                                                  : firebase.json
                                                  : .firebaserc
                                                  :  README.md
                                                    
                             : firmware/   :        sketch.ino
                                           :        secrets.exemple.h
                                           :        diagram.json
                                           :        libraries.txt
                                           :        autres fichiers de simulation
                             : .gitignore
                             : README.md

Remarque : le fichier secrets.h contient les informations confidentielles et n'est pas destiné à être publié sur GitHub.

# 9- Installation et utilisation
- Étape 1 : Simulation électronique
            Ouvrir le projet dans Wokwi.
            Charger le programme ESP32.
            Lancer la simulation.
            Observer les mesures et le comportement des équipements.

- Étape 2 : Configuration Firebase
            Configurer le projet Firebase.
            Configurer Firebase Realtime Database.
            Configurer Firebase Authentication.
            Renseigner les informations de connexion dans le fichier de configuration local secrets.h.

- Étape 3 : Tableau de bord web
            Accéder au tableau de bord à travers l'URL fournie.
            Se connecter avec un compte autorisé.
            Consulter les mesures, la consommation énergétique et les alertes.

# 10- Sécurité
Les informations sensibles, notamment les identifiants de connexion et les clés de configuration, sont séparées du code principal.
Le fichier secrets.h est exclu du dépôt GitHub grâce au fichier .gitignore.
L'accès aux données est protégé par Firebase Authentication et les règles de sécurité de Firebase Realtime Database.

# 11- Contexte académique
Projet de fin de module IoT réalisé dans le cadre de la formation.
Thème : Gestion intelligente de la climatisation et de la consommation énergétique d'une entreprise.
