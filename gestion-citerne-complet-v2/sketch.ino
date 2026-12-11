#include <WiFi.h>                 // Connexion Wi-Fi de l'ESP32
#include <WebServer.h>            // Serveur HTTP embarqué (port 80)
#include <Wire.h>                 // Bus série I2C (SDA = 21, SCL = 22)
#include <LiquidCrystal_I2C.h>    // Écran LCD 16x2 I2C

// Identifiants Wi-Fi de test (aucun mot de passe personnel exposé)
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";

// Broches des détecteurs de niveau (INPUT_PULLUP -> contact fermé vers GND = LOW)
const int PIN_N1 = 4;             // Détecteur niveau 1 (bas)
const int PIN_N2 = 27;            // Détecteur niveau 2 (intermédiaire)
const int PIN_N3 = 14;            // Détecteur niveau 3 (critique)

// Broches des sorties (actif à HIGH = 3,3 V)
const int PIN_P1  = 25;           // Commande Pompe 1 (LED verte 1 + Relais 1)
const int PIN_V1  = 19;           // Voyant rouge d'alarme critique
const int PIN_P2  = 18;           // Commande Pompe 2 (LED verte 2 + Relais 2)
const int PIN_BZ1 = 5;            // Buzzer / sirène d'alerte

LiquidCrystal_I2C lcd(0x27, 16, 2);
WebServer server(80);

// Variables d'état fonctionnel partagées entre l'automatisme, le LCD et la page Web
bool n1Atteint = false;
bool n2Atteint = false;
bool n3Atteint = false;

bool pompe1Marche = false;
bool pompe2Marche = false;
bool voyantAllume = false;
bool sireneActive = false;

String etatCiterne = "NIVEAU 0";
bool alerteCritique = false;
bool defautCapteur = false;

// Page Web consultative hébergée par l'ESP32 (aucune commande manuelle des pompes)
const char PAGE_WEB[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="fr">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Supervision Citerne - ESP32</title>
  <style>
    body { font-family: Arial, sans-serif; background: #f0f4f8; color: #1e293b; text-align: center; padding: 20px; }
    .conteneur { background: #fff; max-width: 480px; margin: auto; padding: 20px; border-radius: 8px; box-shadow: 0 2px 6px rgba(0,0,0,0.1); }
    .etat { font-size: 1.2em; font-weight: bold; padding: 12px; border-radius: 6px; background: #e2e8f0; margin: 12px 0; }
    .alerte { background: #fee2e2; color: #b91c1c; border: 2px solid #ef4444; }
    table { width: 100%; border-collapse: collapse; margin-top: 10px; }
    th, td { padding: 8px; border-bottom: 1px solid #cbd5e1; text-align: left; }
    th { background: #f8fafc; }
  </style>
</head>
<body>
  <div class="conteneur">
    <h2>Supervision de la Citerne</h2>
    <p><em>Mode consultation uniquement – Actualisation : 1 s</em></p>
    <div id="niveau" class="etat">Chargement...</div>
    <div id="bandeauAlerte" class="etat alerte" style="display:none;">ALERTE : NIVEAU CRITIQUE OU ANOMALIE</div>
    <table>
      <tr><th>Équipement</th><th>État</th></tr>
      <tr><td>Pompe 1 (P1)</td><td id="p1">-</td></tr>
      <tr><td>Pompe 2 (P2)</td><td id="p2">-</td></tr>
      <tr><td>Voyant rouge (V1)</td><td id="v1">-</td></tr>
      <tr><td>Sirène (BZ1)</td><td id="bz1">-</td></tr>
    </table>
  </div>
  <script>
    function actualiser() {
      fetch('/api/status')
        .then(r => r.json())
        .then(d => {
          document.getElementById('niveau').innerText = d.niveau;
          document.getElementById('p1').innerText = d.p1 ? 'MARCHE' : 'ARRÊT';
          document.getElementById('p2').innerText = d.p2 ? 'MARCHE' : 'ARRÊT';
          document.getElementById('v1').innerText = d.v1 ? 'ALLUMÉ' : 'ÉTEINT';
          document.getElementById('bz1').innerText = d.bz1 ? 'ACTIVÉE' : 'ARRÊT';
          document.getElementById('bandeauAlerte').style.display = (d.critique || d.erreur) ? 'block' : 'none';
        })
        .catch(() => {});
    }
    setInterval(actualiser, 1000);
    actualiser();
  </script>
</body>
</html>
)rawliteral";

// Lecture des capteurs : conversion de l'état électrique (LOW) en état logique (true)
void lireDetecteurs() {
  n1Atteint = (digitalRead(PIN_N1) == LOW);
  n2Atteint = (digitalRead(PIN_N2) == LOW);
  n3Atteint = (digitalRead(PIN_N3) == LOW);
}

// Traitement de la logique de niveau et détection des combinaisons incohérentes
void evaluerLogique() {
  alerteCritique = false;
  defautCapteur = false;

  if (!n1Atteint && !n2Atteint && !n3Atteint) {
    // 000 : Niveau 0 - bas
    etatCiterne = "NIVEAU 0";
    pompe1Marche = false;
    pompe2Marche = false;
    voyantAllume = false;
    sireneActive = false;
  } else if (n1Atteint && !n2Atteint && !n3Atteint) {
    // 100 : Niveau 1
    etatCiterne = "NIVEAU 1";
    pompe1Marche = true;
    pompe2Marche = false;
    voyantAllume = false;
    sireneActive = false;
  } else if (n1Atteint && n2Atteint && !n3Atteint) {
    // 110 : Niveau 2
    etatCiterne = "NIVEAU 2";
    pompe1Marche = true;
    pompe2Marche = true;
    voyantAllume = false;
    sireneActive = false;
  } else if (n1Atteint && n2Atteint && n3Atteint) {
    // 111 : Niveau 3 - critique
    etatCiterne = "NIVEAU CRITIQUE";
    alerteCritique = true;
    pompe1Marche = true;
    pompe2Marche = true;
    voyantAllume = true;
    sireneActive = true;
  } else {
    // Combinaison incohérente (ex. 010) -> État sûr : vidange maximale + alarme
    etatCiterne = "ERREUR NIVEAU";
    defautCapteur = true;
    pompe1Marche = true;
    pompe2Marche = true;
    voyantAllume = true;
    sireneActive = true;
  }
}

// Application des commandes sur les sorties physiques
void piloterSorties() {
  digitalWrite(PIN_P1,  pompe1Marche ? HIGH : LOW);
  digitalWrite(PIN_P2,  pompe2Marche ? HIGH : LOW);
  digitalWrite(PIN_V1,  voyantAllume ? HIGH : LOW);
  digitalWrite(PIN_BZ1, sireneActive ? HIGH : LOW);
}

// Mise à jour anti-scintillement de l'afficheur LCD I2C 16x2
void actualiserLCD() {
  static String dernierAffichage = "";
  String l1 = defautCapteur ? "ERREUR NIVEAU   " : (alerteCritique ? "ALERTE CRITIQUE!" : "CITERNE:" + etatCiterne);
  String l2 = defautCapteur ? "DEFAUT CAPTEUR  " : (alerteCritique ? "P1:ON P2:ON ALM!" : String("P1:") + (pompe1Marche ? "ON " : "OFF") + " P2:" + (pompe2Marche ? "ON " : "OFF"));

  while (l1.length() < 16) l1 += " ";
  while (l2.length() < 16) l2 += " ";

  String actuel = l1.substring(0, 16) + l2.substring(0, 16);
  if (actuel != dernierAffichage) {
    lcd.setCursor(0, 0);
    lcd.print(l1.substring(0, 16));
    lcd.setCursor(0, 1);
    lcd.print(l2.substring(0, 16));
    dernierAffichage = actuel;
  }
}

// Routes HTTP du serveur Web
void envoyerPageWeb() {
  server.send(200, "text/html", PAGE_WEB);
}

void envoyerApiStatus() {
  String json = "{";
  json += "\"niveau\":\"" + etatCiterne + "\",";
  json += "\"p1\":" + String(pompe1Marche ? "true" : "false") + ",";
  json += "\"p2\":" + String(pompe2Marche ? "true" : "false") + ",";
  json += "\"v1\":" + String(voyantAllume ? "true" : "false") + ",";
  json += "\"bz1\":" + String(sireneActive ? "true" : "false") + ",";
  json += "\"critique\":" + String(alerteCritique ? "true" : "false") + ",";
  json += "\"erreur\":" + String(defautCapteur ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_N1, INPUT_PULLUP);
  pinMode(PIN_N2, INPUT_PULLUP);
  pinMode(PIN_N3, INPUT_PULLUP);

  pinMode(PIN_P1, OUTPUT);
  pinMode(PIN_P2, OUTPUT);
  pinMode(PIN_V1, OUTPUT);
  pinMode(PIN_BZ1, OUTPUT);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Connexion WiFi..");

  // Connexion Wi-Fi non bloquante (3 s max) pour fonctionnement hors-ligne sous Mokxi
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int essais = 0;
  while (WiFi.status() != WL_CONNECTED && essais < 10) {
    delay(300);
    essais++;
  }

  server.on("/", envoyerPageWeb);
  server.on("/api/status", envoyerApiStatus);
  server.begin();
}

void loop() {
  lireDetecteurs();
  evaluerLogique();
  piloterSorties();
  actualiserLCD();
  server.handleClient();
  delay(50);
}
