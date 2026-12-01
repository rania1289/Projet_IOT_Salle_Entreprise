// =====================================================================
//  Projet de Fin de Module IoT - 
//      Gestion intelligente de la climatisation et de la
//      consommation énergétique d'une entreprise (ESP32)
//
//
//------------Code ESP32---------------------------------
//
//
// =====================================================================

// ----------------------------------------------------------------------------
// Réglage de départ : on met l'adresse Internet où Le projet va envoyer les données
//                    + le projet travaille avec Internet
// -------------------------------------------------------------------------------
#define FIREBASE_HOST "https://gestion-energie-5c418-default-rtdb.europe-west1.firebasedatabase.app"
#define MODE_HORS_LIGNE false

// Projet est stimulation = on a choisi mode démo
#define MODE_DEMO 1

// La connexion sécurisée est activée
#define FIREBASE_AUTH 1


//--------0- Les fichiers/fonctions que j'ai besoin----------------
// Fichier qui inclue mes mots de passe
#include "secrets.h"
// Pour discussion entre les composants
#include <Wire.h>
// Pour écrire sur l'écran LCD
#include <LiquidCrystal_I2C.h>
// Pour lire la température et l'humidité
#include <DHT.h>
// Pour connecter au WiFi
#include <WiFi.h>
// Pour envoyer et recevoir des données sur Internet
#include <HTTPClient.h>
// Pour ajouter la prise en charge des connexions réseau
// chiffrées TLS/SSL (comme HTTPS ou MQTTS) aux cartes ESP32 
#include <WiFiClientSecure.h>
// Si il y a une coupure de courant les réglages sont gardé
#include <Preferences.h>
// Pour connaître l'heure et la date
#include "time.h"


// -------1-Où j'ai branché chaque composant dans la carte ESP32-----------
#define LD2410pin     12   // capteur de présence
#define relayLampePin  15   // commander la lampe de la salle
#define relayClimaPin   4    // commande la climatiseur
#define PIN_LED_ORDINATEUR  2    // led jaune présente l'ordinateur de l'employé qui travaille dans la salle 
#define DHTPIN        13   // capteur de température et d'humidité
#define DHTTYPE       DHT22 // modéle de capteur utilisé dans ce projet
#define PIN_LDR       34    // capteur de lumière ambiante
#define PIN_POT_LAMPE 32   // pour la simulation de la puissance de la lampe
#define PIN_POT_CLIM  33   // pour la simulation de la puissance de la clim
#define PIN_POT_ORDINATEUR  35   // pour la simulation de la puissance de l'ordinateur


// -------2-Paramètres de la salle et son équimements------------
const char* NOM_SALLE = "Salle Entreprise";// le nom de ma salle 
#define TEMP_MAX 26.0 // limite max de °C
#define TEMP_MIN 25.0 // limite min de °C
const int SEUIL_OBSCURITE = 2500; // < 2500 = salle sombre
const float PUISSANCE_MAX_LAMPE = 100.0; // puissance max de lampe en W
const float PUISSANCE_MAX_CLIM  = 1800.0; // puissance max du clima en W
const float PUISSANCE_MAX_ORDINATEUR  = 300.0;   // puissance max du ordinateur 0 a 300 W
const float SEUIL_ORDINATEUR_ON     = 5.0;   // > 5 W = l'ordinateur est allume
const float SEUIL_PUISSANCE_CLIM  = 1500.0; // limite de puissance de la clim en W
const float SEUIL_PUISSANCE_TOTAL = 2000.0; // limite de puissance totale pour la salle en W
const float SEUIL_GASPILLAGE      = 5.0; // > 5 W = gaspillage, pour détecter le gapillage
// Definir horaire de travail 8:30 à 16 :30 pour que ordinateur consomme pendant
// hors l'heure de travail = envoyer une alerte
const int DEBUT_TRAVAIL = 8 * 60 + 30;    // 08:30
const int FIN_TRAVAIL  = 16 * 60 + 30;   // 16:30
// ---- des délais concernant mode DEMO ou mode REELS --------
#if MODE_DEMO // dans ce mode on a choisi des délais courts pour tester rapidement -----------
const unsigned long DUREE_GASPILLAGE = 10000;   // il faut passer 10s de gaspillage avant de prendre en considération
const unsigned long DELAI_ARRET_CLIM = 20000;   // attendre 20 s apres que la salle est vide pour éteindre la clim
const unsigned long DELAI_MIN_ARRET_CLIM = 15000;   // attendre 15 s pour protèger le compresseur de la clim
const unsigned long DELAI_CONFIRMATION_HORS_HORAIRES = 5000;    // attendre 5 s apres hors l'heure de travail
#else // si on a mode reel on a des délais longs
const unsigned long DUREE_GASPILLAGE = 300000;  // 5 min
const unsigned long DELAI_ARRET_CLIM  = 600000;  // 10 min 
const unsigned long DELAI_MIN_ARRET_CLIM = 180000;  //  3 min
const unsigned long DELAI_CONFIRMATION_HORS_HORAIRES = 120000;  // 2 min
#endif

//-------3- Tarif d'électricité (DH par kWh)----------------
//--- Définir l'ensemble des tarifs qui excitent selon Autorité Nationale de Régulation de l'Électricité ----------- 
enum ProfilTarif {
  TARIF_PROFESSIONNEL_PATENTE,   // Pour les bureaux, commerces: 2 tranches
  TARIF_FORCE_MOTRICE,           // Pour des équipements ou des moteurs plus puissants : 3 tranches
  TARIF_DOMESTIQUE,              // Pour usage domestique 
  TARIF_MOYEN                    // Si on a plusieurs tranches donc un prix moyen unique
};

const ProfilTarif PROFIL_TARIF = TARIF_MOYEN;   // le tarif qu'on a choisi pour ce projet est TARIF MOYEN
const bool FACTURATION_SELECTIVE = false; // on a choisi de calculer chaque kWh selon sa propre tranche
const float FACTURE_TVA = 1.0f; // Pour ajuster le résultat afin d'ajouter TVA

// Les tarifs pour les bureaux, commerces: 2 tranches
const float PATENTE_T1 = 1.68418f;   // 0 à 150 kWh
const float PATENTE_T2 = 1.88840f;   // plus de 150 kWh
// Les tarifs pour des équipements ou des moteurs plus puissants : 3 tranches
const float FM_T1 = 1.52623f;   // 0 à 100 kWh
const float FM_T2 = 1.63398f;   // 101 à 500 kWh
const float FM_T3 = 1.85324f;  // plus de 500 kWh
// Les tarifs pour usage domestique 
const float DOM_T1 = 0.9010f, DOM_T2 = 1.0732f, DOM_T3 = 1.1676f, DOM_T4 = 1.3817f, DOM_T5 = 1.5958f;
// Les tarifs utilisé pour TARIF MOYEN
const float PRIX_KWH_MOYEN = 1.60f;  


//--------4-Réseau et l'heure NTP-------------------
const char* ssid  = "Wokwi-GUEST"; // nom de réseau virtuel standard du stimulateur Wokwi
const char* password = "";
const int   WIFI_CHANNEL = 6; // le canal Wi-Fi utilisé pour la connexion
const unsigned long WIFI_RETRY = 10000; // Nouvelle tentative Wi-Fi toutes les 10s
const unsigned long FIREBASE_SYNC = 5000; // Synchronisation Firebase toutes les 5s
const unsigned long HISTORIQUE_SYNC = 15000; // Sauvegarder historique toutes les 15s
const unsigned long VERIF_MOIS = 10000; // Vérification du mois toutes les 10s
const char* ntpServer = "pool.ntp.org"; // Serveur Internet pour récupérer l'heure exacte
const long  gmtOffset_sec = 3600; // Décalage horaire : +1 h
const int daylightOffset_sec = 0; // Pas décalage d'heure d'été : 0 s
bool ntpConfigure = false; // Pour indiquer si la configuration NTP a été déja lancée

//-------5-Créer Les composants et client SSL global qui permet à ESP32------
LiquidCrystal_I2C lcd(0x27, 16, 2); // controler ecran lcd relié en I2C à l'adresse 0x27
DHT dht(DHTPIN, DHTTYPE); // lire la température et humidité
Preferences prefs; // sauvegarder des données
WiFiClientSecure client; // communiquer en réseau sécurisé


//---------6- Variables stockent à l'état actuel des capteurs et de l'environnement-----------
float temperature = 24.0;
float humidity = 50.0;
bool presence = false;
bool capteurValide = false;
bool sombre = false;
bool lampeOn = false;      
bool climActive = false;     
bool demandeClim = false; // si température > 26°C = true
bool climProtection = false; // on attent quelque seconde avant le démarrage ou le redémarrage de la clim protection du compresseur
bool ordiOn = false;           
bool climAutorisee = true; // commander la clim d'aprés Firebase
int valeurLumiere = 0;
bool aEuPresence = false;
unsigned long dernierePresence = 0; // en ms
unsigned long dernierArretClim = 0; // en ms
bool climDejaArretee = false;
float puissanceLampeW = 0.0f; // Puissance instantanee de la lampe en W
float puissanceClimW = 0.0f; // Puissance instantanee du climatiseur en W
float puissanceOrdiW = 0.0f; // Puissance instantanee de l'ordinateur en W
float puissanceTotaleW = 0.0f; // Somme des puissances actives en W
// Energies cumulees en Wh et cout (DH)
float energieLampeWh = 0.0f;
float energieClimWh = 0.0f;
float energieOrdiWh = 0.0f;
float energieTotaleWh = 0.0f;
float coutCumuleDH = 0.0f;
float tarifActuelDhKwh = 0.0f;
unsigned long dernierCalculEnergie = 0;

String moisCompteurs = ""; // mémoriser le mois auquel appartiennent les valeurs enregistrées dans la mémoire NVD
bool nvsVideAuDemarrage = true; // true = la memoire flash ne contenait aucun données cumulée au démarrage
bool historiqueRestaure = false;  // true = les données cumulée déja rechargé depuis Firebase 

// les alertes
unsigned long debutGaspillage = 0;
bool alerteGaspillageEnvoyee = false;
bool alerteSurconsoEnvoyee = false;
unsigned long debutOrdiHorsHoraires = 0;
bool alerteOrdiEnvoyee = false;
bool ordiHorsHoraires = false;
bool horsHoraires = false;
int minutesJour = -1;
unsigned long derniereVerifHeure = 0;
String etatSupervision = "Normal";

// Créer une file d'attente de max 8 pour stocker temporarement les alterts à envoyer vers Firebase
const int MAX_ALERTES_ATTENTE = 8;
String fileType[MAX_ALERTES_ATTENTE];
String fileMessage[MAX_ALERTES_ATTENTE];
int nbAlertesAttente = 0;

// Authentification Firebase
String idToken = "";
unsigned long tokenExpireMs = 0;
unsigned long derniereTentativeAuth = 0;
//Chronomètres pour éviter les delay
unsigned long derniereLectureDHT = 0;
unsigned long dernierAffichage = 0;
unsigned long dernierChangementLigne2 = 0;
unsigned long dernierEnvoiFirebase = 0;
unsigned long dernierEnvoiHistorique = 0;
unsigned long derniereVerifMois = 0;
unsigned long derniereSauvegarde = 0;
unsigned long dernierEssaiWiFi = 0;
int pageLCD = 0;
//Pour détecter les changemets d'état
bool lampePrecedente = false, climPrecedente = false, ordiPrecedent = false, protectionPrecedente = false;


//-----7- Calculer le tarif actuel en DH/kWh TTC selon la consommation cumulée
float calculerTarifActuel(float kwhTotal) {
  float base = PRIX_KWH_MOYEN;
  switch (PROFIL_TARIF) {
    case TARIF_PROFESSIONNEL_PATENTE:
      base = (kwhTotal <= 150.0f) ? PATENTE_T1 : PATENTE_T2;
      break;
    case TARIF_FORCE_MOTRICE:
      base = (kwhTotal <= 100.0f) ? FM_T1 : (kwhTotal <= 500.0f) ? FM_T2 : FM_T3;
      break;
    case TARIF_DOMESTIQUE:
      base = (kwhTotal <= 100.0f) ? DOM_T1 : (kwhTotal <= 200.0f) ? DOM_T2 :
             (kwhTotal <= 300.0f) ? DOM_T3 : (kwhTotal <= 500.0f) ? DOM_T4 : DOM_T5;
      break;
    default:
      base = PRIX_KWH_MOYEN;
  }
  return base * FACTURE_TVA;
}
// Renvoie le nom lisible du profil tarif actif
String nomProfilTarif() {
  switch (PROFIL_TARIF) {
    case TARIF_PROFESSIONNEL_PATENTE: return "Professionnel (eclairage patente)";
    case TARIF_FORCE_MOTRICE: return "Force motrice";
    case TARIF_DOMESTIQUE:  return "Domestique";
    default:    return "Prix moyen";
  }
}
// Charger et enregistrer les compteurs d'énergie et de coût et le mois depuis la mémoire NVS
void chargerEnergies() {
  energieLampeWh = prefs.getFloat("lampe", 0.0f);
  energieClimWh  = prefs.getFloat("clim", 0.0f);
  energieOrdiWh  = prefs.getFloat("mat", 0.0f);
  coutCumuleDH   = prefs.getFloat("cout", 0.0f);
  energieTotaleWh = energieLampeWh + energieClimWh + energieOrdiWh;
  moisCompteurs  = prefs.getString("mois", "");
  tarifActuelDhKwh = calculerTarifActuel(energieTotaleWh / 1000.0f);
  nvsVideAuDemarrage = (energieTotaleWh <= 0.0f && coutCumuleDH <= 0.0f);
}
void sauvegarderEnergies() {
  prefs.putFloat("lampe", energieLampeWh);
  prefs.putFloat("clim", energieClimWh);
  prefs.putFloat("mat", energieOrdiWh);
  prefs.putFloat("cout", coutCumuleDH);
}
//Réinitialiser tous les compteurs d'énergie et le coût cumulé à zéro
void remettreCompteursAZero() {
  energieLampeWh = 0.0f;
  energieClimWh = 0.0f;
  energieOrdiWh = 0.0f;
  energieTotaleWh = 0.0f;
  coutCumuleDH = 0.0f;
  tarifActuelDhKwh = calculerTarifActuel(0.0f);
  prefs.clear();
  if (moisCompteurs != "") prefs.putString("mois", moisCompteurs);
  Serial.println(">>> Compteurs remis a zero");
}


// Firebase : Extrait la valeur texte d'un champ JSON au format "cle": "valeur"
String extraireChamp(const String &json, const String &cle) {
  int i = json.indexOf("\"" + cle + "\"");
  if (i < 0) return "";
  i = json.indexOf(":", i);
  int d = json.indexOf("\"", i + 1);
  int f = json.indexOf("\"", d + 1);
  if (d < 0 || f < 0) return "";
  return json.substring(d + 1, f);
}

// Authentifie l'ESP32 sur Firebase via e-mail/mot de passe et gère le renouvellement après 50 min du jeton d'acces.
bool connecterFirebase() {
  if (!FIREBASE_AUTH) return true;
  if (idToken != "" && (long)(tokenExpireMs - millis()) > 0) return true;
  if (derniereTentativeAuth != 0 && millis() - derniereTentativeAuth < 4000) return false;   // nouvelle tentative toutes les 4 s
  derniereTentativeAuth = millis();
  client.stop();
  WiFiClientSecure authClient;
  authClient.setInsecure();
  HTTPClient http;
  http.setReuse(false);
  http.setConnectTimeout(20000);
  http.setTimeout(20000);
  String url = "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=";
  url += FIREBASE_API_KEY;
  String body = "{\"email\":\"" + String(FIREBASE_EMAIL) + "\",\"password\":\"" + String(FIREBASE_MOT_DE_PASSE) + "\",\"returnSecureToken\":true}";
  if (!http.begin(authClient, url)) {
    Serial.println("[Auth] Impossible d'ouvrir la connexion (begin)");
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  String rep = (code > 0) ? http.getString() : "";
  http.end();
  authClient.stop();
  if (code == 200) {
    idToken = extraireChamp(rep, "idToken");
    tokenExpireMs = millis() + 50UL * 60UL * 1000UL;
    Serial.println("[Auth] Connecte a Firebase");
    return idToken != "";
  }
  idToken = "";
  String raison = (code > 0) ? extraireChamp(rep, "message") : HTTPClient::errorToString(code);
  Serial.println("[Auth] Echec connexion (HTTP " + String(code) + ") : " + raison + " | memoire libre " + String(ESP.getFreeHeap()) + " o");
  return false;
}
// Construit l'URL REST Firebase .json avec le jeton d'accès si l'authentification est activé
String urlFirebase(const String &chemin) {
  String u = String(FIREBASE_HOST) + chemin + ".json";
  if (FIREBASE_AUTH && idToken != "") u += "?auth=" + idToken;
  return u;
}
// En cas erreur HTTP 401 = Jeton refusé
void verifierCodeHttp(int code) {
  if (FIREBASE_AUTH && code == 401) {
    idToken = "";
    tokenExpireMs = 0;
  }
}
//Envoyer l'état complet de la salle, les mesures des capteurs, les puissances, l'énergie cumulée et le coût vers Firebase Realtime Database
void envoyerDonneesFirebase() {
  if (MODE_HORS_LIGNE || WiFi.status() != WL_CONNECTED) return;
  if (!connecterFirebase()) return;
  HTTPClient http;
  http.setReuse(true);
  String json = "{";
  json += "\"nom\":\"" + String(NOM_SALLE) + "\",";
  json += "\"maj\":{\".sv\":\"timestamp\"},";   // heure du serveur Firebase : permet de detecter un ESP32 hors ligne
  json += "\"temperature\":" + String(temperature, 1) + ",";
  json += "\"humidite\":" + String(humidity, 1) + ",";
  json += "\"presence\":" + String(presence ? "true" : "false") + ",";
  json += "\"climActive\":" + String(climActive ? "true" : "false") + ",";
  json += "\"climProtection\":" + String(climProtection ? "true" : "false") + ",";
  json += "\"climAutorisee\":" + String(climAutorisee ? "true" : "false") + ",";
  json += "\"lampeOn\":" + String(lampeOn ? "true" : "false") + ",";
  json += "\"ordiOn\":" + String(ordiOn ? "true" : "false") + ",";
  json += "\"ordiHorsHoraires\":" + String(ordiHorsHoraires ? "true" : "false") + ",";
  json += "\"puissanceLampeW\":" + String(puissanceLampeW, 1) + ",";
  json += "\"puissanceClimW\":" + String(puissanceClimW, 1) + ",";
  json += "\"puissanceOrdiW\":" + String(puissanceOrdiW, 1) + ",";
  json += "\"puissanceTotaleW\":" + String(puissanceTotaleW, 1) + ",";
  json += "\"energieTotaleKwh\":" + String(energieTotaleWh / 1000.0f, 4) + ",";
  json += "\"tarifDhKwh\":" + String(tarifActuelDhKwh, 4) + ",";
  json += "\"profilTarif\":\"" + nomProfilTarif() + "\",";
  json += "\"coutCumuleDH\":" + String(coutCumuleDH, 2) + ",";
  json += "\"modeDemo\":" + String(MODE_DEMO ? "true" : "false") + ",";
  json += "\"etatSupervision\":\"" + etatSupervision + "\"";
  json += "}";

  if (http.begin(client, urlFirebase("/salle"))) {
    http.addHeader("Content-Type", "application/json");
    int httpCode = http.PATCH(json);
    if (httpCode > 0) {
      Serial.println("[Firebase] Donnees envoyees (HTTP " + String(httpCode) + ")");
      verifierCodeHttp(httpCode);
    } else {
      Serial.println("[Firebase] Erreur envoi : " + http.errorToString(httpCode));
    }
    http.end();
  }
}
// ---- Ajouter une nouvelle alerte dans une file d'attente en mémoire ----
void ajouterAlerte(const String &type, const String &message) {
  Serial.println("ALERTE : " + type + " - " + message);
  if (nbAlertesAttente < MAX_ALERTES_ATTENTE) {
    fileType[nbAlertesAttente] = type;
    fileMessage[nbAlertesAttente] = message;
    nbAlertesAttente++;
  }
}

bool posterAlerte(const String &type, const String &message) {
  String json = "{";
  json += "\"type\":\"" + type + "\",";
  json += "\"message\":\"" + message + "\",";
  json += "\"salle\":\"" + String(NOM_SALLE) + "\",";
  json += "\"ts\":{\".sv\":\"timestamp\"}";   // heure fournie par le serveur Firebase
  json += "}";

  HTTPClient http;
  http.setReuse(true);
  bool ok = false;
  if (http.begin(client, urlFirebase("/alertes"))) {
    http.addHeader("Content-Type", "application/json");
    int code = http.POST(json);
    ok = (code == 200);
    Serial.println("[Alerte] " + type + " -> HTTP " + String(code));
    verifierCodeHttp(code);
    http.end();
  }
  return ok;
}
// vide la file d'attente des alertes vers Firebase
void envoyerAlertesEnAttente() {
  if (MODE_HORS_LIGNE || WiFi.status() != WL_CONNECTED || nbAlertesAttente == 0) return;
  if (!connecterFirebase()) return;

  while (nbAlertesAttente > 0) {
    if (!posterAlerte(fileType[0], fileMessage[0])) break;
    for (int i = 1; i < nbAlertesAttente; i++) {
      fileType[i - 1] = fileType[i];
      fileMessage[i - 1] = fileMessage[i];
    }
    nbAlertesAttente--;
  }
}
// ----- Récupèrer l'année et le mois courants sous forme de chaîne "AAAA-MM" ---
String cleMoisCourant() {
  struct tm t;
  if (!getLocalTime(&t, 200)) return "";
  char buf[8];
  strftime(buf, sizeof(buf), "%Y-%m", &t);
  return String(buf);
}

int minutesDansLaJournee() {  // Calculer le nombre de minutes écoulées depuis 00:00
  struct tm t;
  if (!getLocalTime(&t, 50)) return -1;
  return t.tm_hour * 60 + t.tm_min;
}

String heureTexte(int minutes) { // Convertir des minutes depuis minuit au format "HH:MM", ou "--:--" si invalide
  if (minutes < 0) return "--:--";
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", minutes / 60, minutes % 60);
  return String(buf);
}
// Extraire la valeur float associée à une cle donnée dans une chaîne JSON
float extraireNombre(const String &json, const String &cle) {
  int i = json.indexOf("\"" + cle + "\"");
  if (i < 0) return 0.0f;
  i = json.indexOf(":", i);
  if (i < 0) return 0.0f;
  return json.substring(i + 1).toFloat();
}


//Récupèrer le cumul mensuel enregistré sur Firebase et le fusionne avec les compteurs locaux de l'ESP32
bool restaurerDepuisFirebase(const String &mois) {
  if (!connecterFirebase()) return false;
  HTTPClient http;
  http.setReuse(true);
  if (!http.begin(client, urlFirebase("/historique/" + mois))) return false;
  int code = http.GET();
  if (code != 200) {
    verifierCodeHttp(code);
    http.end();
    return false;
  }
  String payload = http.getString();
  http.end();
  payload.trim();

  if (payload.length() > 4 && payload != "null") {
    float cl   = extraireNombre(payload, "energieClimKwh") * 1000.0f;
    float la   = extraireNombre(payload, "energieLampeKwh") * 1000.0f;
    float pc   = extraireNombre(payload, "energieOrdiKwh") * 1000.0f;
    float cout = extraireNombre(payload, "coutDH");

    if (nvsVideAuDemarrage) {
      energieClimWh  += cl;
      energieLampeWh += la;
      energieOrdiWh  += pc;
      coutCumuleDH   += cout;
    } else {
      energieClimWh  = fmaxf(energieClimWh, cl);
      energieLampeWh = fmaxf(energieLampeWh, la);
      energieOrdiWh  = fmaxf(energieOrdiWh, pc);
      coutCumuleDH   = fmaxf(coutCumuleDH, cout);
    }
    energieTotaleWh = energieLampeWh + energieClimWh + energieOrdiWh;
    tarifActuelDhKwh = calculerTarifActuel(energieTotaleWh / 1000.0f);
    Serial.println("[Historique] Cumul du mois restaure : " + String(energieTotaleWh / 1000.0f, 4) + " kWh");
  }
  return true;
}
// calcule la répartition mensuelle des énergies et des coûts par appareil puis l'envoie vers 
// Firebase Realtime Database via une requête HTTPS
void envoyerHistoriqueMois(const String &mois) {
  if (MODE_HORS_LIGNE || WiFi.status() != WL_CONNECTED) return;
  if (!connecterFirebase()) return;

  float eClim  = energieClimWh / 1000.0f;
  float eLampe = energieLampeWh / 1000.0f;
  float eOrdi  = energieOrdiWh / 1000.0f;
  float eTotal = energieTotaleWh / 1000.0f;

  float cClim = 0, cLampe = 0, cOrdi = 0;
  if (energieTotaleWh > 0.0f) {
    cClim  = coutCumuleDH * (energieClimWh / energieTotaleWh);
    cLampe = coutCumuleDH * (energieLampeWh / energieTotaleWh);
    cOrdi  = coutCumuleDH * (energieOrdiWh / energieTotaleWh);
  }

  String json = "{";
  json += "\"energieKwh\":" + String(eTotal, 5) + ",";
  json += "\"energieClimKwh\":" + String(eClim, 5) + ",";
  json += "\"energieLampeKwh\":" + String(eLampe, 5) + ",";
  json += "\"energieOrdiKwh\":" + String(eOrdi, 5) + ",";
  json += "\"coutDH\":" + String(coutCumuleDH, 3) + ",";
  json += "\"coutClimDH\":" + String(cClim, 3) + ",";
  json += "\"coutLampeDH\":" + String(cLampe, 3) + ",";
  json += "\"coutOrdiDH\":" + String(cOrdi, 3);
  json += "}";

  HTTPClient http;
  http.setReuse(true);
  if (http.begin(client, urlFirebase("/historique/" + mois))) {
    http.addHeader("Content-Type", "application/json");
    int code = http.PATCH(json);
    Serial.println("[Historique] " + mois + " -> HTTP " + String(code));
    verifierCodeHttp(code);
    http.end();
  }
}
// Synchroisation mensuelle avec Firebase
void envoyerHistoriqueMensuel() {
  if (MODE_HORS_LIGNE || WiFi.status() != WL_CONNECTED) return;
  if (!ntpConfigure) {
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    ntpConfigure = true;
  }

  String mois = cleMoisCourant();
  if (mois == "") {
    Serial.println("[Historique] Heure NTP pas encore disponible");
    return;
  }

  if (!historiqueRestaure) {
    if (!restaurerDepuisFirebase(mois)) return;   // on reessaiera au prochain cycle
    historiqueRestaure = true;
  }
  envoyerHistoriqueMois(mois);
}

//Quand le mois change, remise les compteurs à 0
void verifierChangementDeMois() {
  String mois = cleMoisCourant();
  if (mois == "") return;
  if (moisCompteurs == "") {
    moisCompteurs = mois;
    prefs.putString("mois", mois);
    return;
  }
  if (mois != moisCompteurs) {
    Serial.println(">>> Nouveau mois : " + moisCompteurs + " -> " + mois);
    envoyerHistoriqueMois(moisCompteurs);     
    remettreCompteursAZero();
    moisCompteurs = mois;
    prefs.putString("mois", mois);
    envoyerDonneesFirebase();
  }
}
//Commander Firebase Realtime Database pour synchroniser l'autorisation de la climatisation
// avec l'état local de l'ESP32
void lireCommandesFirebase() {
  if (MODE_HORS_LIGNE || WiFi.status() != WL_CONNECTED) return;
  if (!connecterFirebase()) return;

  HTTPClient http;
  http.setReuse(true);

  if (http.begin(client, urlFirebase("/commandes/climAutorisee"))) {
    int code = http.GET();
    if (code == 200) {
      String payload = http.getString();
      payload.trim();
      if (payload == "true" && !climAutorisee) {
        climAutorisee = true;
        Serial.println(">>> Firebase : Clim AUTORISEE");
      } else if (payload == "false" && climAutorisee) {
        climAutorisee = false;
        Serial.println(">>> Firebase : Clim BLOQUEE");
      }
    } else {
      verifierCodeHttp(code);
    }
    http.end();
  }
}


//------------------------- SETUP ---------------------------------------------

void setup() {
  Serial.begin(115200);
//Configuration des broches d'entrées et de sortie
  pinMode(LD2410pin, INPUT);
  pinMode(relayLampePin, OUTPUT);
  pinMode(relayClimaPin, OUTPUT);
  pinMode(PIN_LED_ORDINATEUR, OUTPUT);

  digitalWrite(relayLampePin, LOW);
  digitalWrite(relayClimaPin, LOW);
  digitalWrite(PIN_LED_ORDINATEUR, LOW);
//Initialisation de l'ecran LCD, capteur DHT, de la mémoire NVS et des cumuls sauvegardés, affichage du message de demarrage
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("PFM Energie IoT");
  lcd.setCursor(0, 1);
  lcd.print(MODE_DEMO ? "Mode DEMO" : "Demarrage...");
  dht.begin();
  prefs.begin("energie_pfm", false);
  chargerEnergies();
//Connexion Wi-Fi et synchronisation NTP uniquement en mode connecté
  if (!MODE_HORS_LIGNE) {
    client.setInsecure();
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    Serial.print("Connexion WiFi");
    unsigned long debutWifi = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - debutWifi < 10000) {
      delay(250);
      Serial.print(".");
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nWiFi connecte ! IP: " + WiFi.localIP().toString() + " | DNS: " + WiFi.dnsIP().toString());
      configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
      ntpConfigure = true;
    } else {
      Serial.println("\nWiFi non connecte (reessai en arriere-plan)");
    }
  }

  Serial.println(MODE_DEMO ? "[Config] MODE DEMO : delais courts" : "[Config] MODE REEL : delais reels");
  dernierCalculEnergie = millis();
  delay(800);
  lcd.clear();
}


//-------------------- LOOP PRINCIPAL -----------------------
void loop() {
  unsigned long maintenant = millis();

  if (!MODE_HORS_LIGNE && WiFi.status() != WL_CONNECTED && (maintenant - dernierEssaiWiFi >= WIFI_RETRY)) {
    dernierEssaiWiFi = maintenant;
    WiFi.disconnect();
    WiFi.begin(ssid, password);
  }

//Lecteure des capteurs
  if (maintenant - derniereLectureDHT >= 2000) {
    derniereLectureDHT = maintenant;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      temperature = t;
      humidity = h;
      capteurValide = true;
    }
  }

  presence = (digitalRead(LD2410pin) == HIGH);
  if (presence) {
    aEuPresence = true;
    dernierePresence = maintenant;
  }

  valeurLumiere = analogRead(PIN_LDR);
  sombre = (valeurLumiere > SEUIL_OBSCURITE);


//Lampe est allumée s'il y a un personné + obscurité
  lampeOn = (presence && sombre);
  digitalWrite(relayLampePin, lampeOn ? HIGH : LOW);

//Commande pour cima
  bool presenceRecenteClim = presence || (aEuPresence && (maintenant - dernierePresence < DELAI_ARRET_CLIM));

//Determine si la clim est demandée selon l'autorisation, la presence et la temperature
  if (!climAutorisee || !presenceRecenteClim) {
    demandeClim = false;
  } else if (capteurValide) {
    if (temperature > TEMP_MAX) {
      demandeClim = true;
    } else if (temperature <= TEMP_MIN) {
      demandeClim = false;
    }
  }

// Protection du compresseur de clima
  climProtection = false;
  if (demandeClim && !climActive) {
    if (climDejaArretee && (maintenant - dernierArretClim < DELAI_MIN_ARRET_CLIM)) {
      climProtection = true;                 // on attend la fin du delai
    } else {
      climActive = true;
    }
  } else if (!demandeClim && climActive) {
    climActive = false;
    dernierArretClim = maintenant;
    climDejaArretee = true;
  }
  digitalWrite(relayClimaPin, climActive ? HIGH : LOW);

// Calcule la puissance instantanée
  puissanceLampeW = lampeOn ? map(analogRead(PIN_POT_LAMPE), 0, 4095, 0, (long)PUISSANCE_MAX_LAMPE) : 0.0f;
  puissanceClimW  = climActive ? map(analogRead(PIN_POT_CLIM), 0, 4095, 0, (long)PUISSANCE_MAX_CLIM) : 0.0f;
  puissanceOrdiW = map(analogRead(PIN_POT_ORDINATEUR), 0, 4095, 0, (long)PUISSANCE_MAX_ORDINATEUR);
  ordiOn = (puissanceOrdiW > SEUIL_ORDINATEUR_ON);
  if (!ordiOn) puissanceOrdiW = 0.0f;
  digitalWrite(PIN_LED_ORDINATEUR, ordiOn ? HIGH : LOW);

  puissanceTotaleW = puissanceLampeW + puissanceClimW + puissanceOrdiW;

// Détecter les transitions d'état de chaque équipement
  if (lampeOn != lampePrecedente) {
    lampePrecedente = lampeOn;
    Serial.println(lampeOn ? "[Lampe] ALLUMEE (presence + obscurite)" : "[Lampe] ETEINTE");
  }
  if (climActive != climPrecedente) {
    climPrecedente = climActive;
    Serial.println(climActive ? "[Clim] ACTIVEE (T > 26 C)" : "[Clim] ARRETEE");
  }
  if (climProtection != protectionPrecedente) {
    protectionPrecedente = climProtection;
    if (climProtection) Serial.println("[Clim] EN ATTENTE : protection du compresseur");
  }
  if (ordiOn != ordiPrecedent) {
    ordiPrecedent = ordiOn;
    Serial.println(ordiOn ? "[Ordinateur] ACTIF (consommation detectee)" : "[Ordinateur] ETEINT");
  }

// Integration des energies et du cout au moins chaque seconde
  unsigned long dtMs = maintenant - dernierCalculEnergie;
  if (dtMs >= 1000) {
    dernierCalculEnergie = maintenant;
    float heures = dtMs / 3600000.0f;
    float dLampeWh = puissanceLampeW * heures;
    float dClimWh  = puissanceClimW * heures;
    float dOrdiWh  = puissanceOrdiW * heures;
    float dTotalWh = dLampeWh + dClimWh + dOrdiWh;

    energieLampeWh  += dLampeWh;
    energieClimWh   += dClimWh;
    energieOrdiWh   += dOrdiWh;
    energieTotaleWh += dTotalWh;

    float kwhTotal = energieTotaleWh / 1000.0f;
    tarifActuelDhKwh = calculerTarifActuel(kwhTotal);
    if (FACTURATION_SELECTIVE) {
      coutCumuleDH = kwhTotal * tarifActuelDhKwh;
    } else {
      coutCumuleDH += (dTotalWh / 1000.0f) * tarifActuelDhKwh;
    }
  }

//Vérifier horaires de travail toutes les 5 s
  if (maintenant - derniereVerifHeure >= 5000) {
    derniereVerifHeure = maintenant;
    minutesJour = minutesDansLaJournee();
    horsHoraires = (minutesJour >= 0) &&
                   (minutesJour < DEBUT_TRAVAIL || minutesJour >= FIN_TRAVAIL);
  }

// Détectation d'anomalies, chaque alerte est enregistree 1 fois par episode
  etatSupervision = "Normal";

//Surconsommation
  bool surconso = (puissanceTotaleW > SEUIL_PUISSANCE_TOTAL || puissanceClimW > SEUIL_PUISSANCE_CLIM);
  if (surconso) {
    etatSupervision = "Surconsommation";
    if (!alerteSurconsoEnvoyee) {
      alerteSurconsoEnvoyee = true;
      ajouterAlerte("Surconsommation", "Puissance totale " + String((int)puissanceTotaleW) + " W (clim " + String((int)puissanceClimW) + " W)");
    }
  } else {
    alerteSurconsoEnvoyee = false;
  }

// Gaspillage : clim ou lampe encore actives alors que la salle est vide
  float puissanceCommandee = puissanceLampeW + puissanceClimW;
  if (!presence && puissanceCommandee > SEUIL_GASPILLAGE) {
    if (debutGaspillage == 0) debutGaspillage = maintenant;
    if (maintenant - debutGaspillage >= DUREE_GASPILLAGE) {
      etatSupervision = "Gaspillage";
      if (!alerteGaspillageEnvoyee) {
        alerteGaspillageEnvoyee = true;
        String liste = "";
        if (climActive) liste += " clim";
        if (lampeOn)    liste += " lampe";
        ajouterAlerte("Gaspillage", "Salle vide, encore allume :" + liste);
      }
    }
  } else {
    debutGaspillage = 0;
    alerteGaspillageEnvoyee = false;
  }

//Ordinateur consomme hors des horaires de travail
  if (ordiOn && horsHoraires) {
    if (debutOrdiHorsHoraires == 0) debutOrdiHorsHoraires = maintenant;
    if (maintenant - debutOrdiHorsHoraires >= DELAI_CONFIRMATION_HORS_HORAIRES) {
      ordiHorsHoraires = true;
      if (etatSupervision == "Normal") etatSupervision = "PC hors horaires";
      if (!alerteOrdiEnvoyee) {
        alerteOrdiEnvoyee = true;
        ajouterAlerte("PC hors horaires", "Ordinateur a " + String(puissanceOrdiW, 0) + " W a " + heureTexte(minutesJour));
      }
    }
  } else {
    debutOrdiHorsHoraires = 0;
    alerteOrdiEnvoyee = false;
    ordiHorsHoraires = false;
  }

// Affichage LCD (2 lignes fixes) : ligne 1 : date jj/mm et heure, ligne 2 : temperature              
  if (maintenant - dernierAffichage >= 500) {
    dernierAffichage = maintenant;

    String l1;
    struct tm t;
    if (getLocalTime(&t, 5)) {
      char buf[20];
      snprintf(buf, sizeof(buf), "%02d/%02d %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_hour, t.tm_min);
      l1 = String(buf);
    } else {
      l1 = "--/-- --:--";    // si heure n'a pas encore recue
    }
    String l2 = "Temp: " + String(temperature, 1) + " C";

    while (l1.length() < 16) l1 += " ";         // effacer les anciens caracteres
    while (l2.length() < 16) l2 += " ";
    lcd.setCursor(0, 0);
    lcd.print(l1.substring(0, 16));
    lcd.setCursor(0, 1);
    lcd.print(l2.substring(0, 16));
  }

//Sauvegarder NVS toutes les 30 s
  if (maintenant - derniereSauvegarde >= 30000) {
    derniereSauvegarde = maintenant;
    sauvegarderEnergies();
  }

// Synchronisation Cloud Firebase 
  if (maintenant - dernierEnvoiFirebase >= FIREBASE_SYNC) {
    dernierEnvoiFirebase = maintenant;
    envoyerDonneesFirebase();
    envoyerAlertesEnAttente();
    lireCommandesFirebase();
  }

//Historique mensuel toutes les 15 s
  if (maintenant - dernierEnvoiHistorique >= HISTORIQUE_SYNC) {
    dernierEnvoiHistorique = maintenant;
    envoyerHistoriqueMensuel();
  }

// Changement de mois : remise à 0 automatique (verification toutes les 10 s)
  if (maintenant - derniereVerifMois >= VERIF_MOIS) {
    derniereVerifMois = maintenant;
    verifierChangementDeMois();
  }
}