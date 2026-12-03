#include <WiFi.h>
#include <WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "time.h"

// =========================================================================
// SCELTA MODALITÀ WI-FI:
// - Attiva (#define)   -> Si collega al Wi-Fi esistente + scarica ora NTP
// - Commentata (//)    -> Crea rete Wi-Fi autonoma (Access Point)
// =========================================================================
#define MODALITA_CLIENT

// --- CREDENZIALI MODALITÀ 1: CLIENT (collegamento a router/hotspot) ---
const char* ssid_client = "Name"; // <-- Inserisci qui il nome del tuo Wi-Fi
const char* pass_client = "Pass"; // <-- Inserisci qui la password

// --- CREDENZIALI MODALITÀ 2: ACCESS POINT (rete creata dall'ESP32) ---
const char* ssid_ap = "Stazione_Termica_ESP32";
const char* pass_ap = "Password123";

// --- CONFIGURAZIONE ORARIO NTP (Fuso orario Italia) ---
const char* ntpServer = "pool.ntp.org";
const char* timeZone = "CET-1CEST,M3.5.0,M10.5.0/3";

// --- CONFIGURAZIONE PIN HARDWARE (ESP32-C3) ---
#define ONE_WIRE_BUS 21      // Pin TX sulla scheda -> Dati sensore DS18B20
#define LED_ERRORE_PIN 1     // Pin 1 sulla scheda -> LED di controllo (acceso se NON connesso)

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
WebServer server(80);

// Variabili globali per lettura sensore non bloccante
float ultimaTemperatura = DEVICE_DISCONNECTED_C;
unsigned long ultimoAggiornamentoSensore = 0;
const unsigned long intervalloLettura = 1000;

// Funzione per ottenere data e ora dall'orologio interno dell'ESP32
String ottieniDataOra() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "In attesa di sincronizzazione NTP...";
  }
  char buffer[30];
  strftime(buffer, sizeof(buffer), "%d/%m/%Y - %H:%M:%S", &timeinfo);
  return String(buffer);
}

// Funzione che invia i dati in formato JSON (risposta istantanea)
void inviaDati() {
  String tempStr = (ultimaTemperatura == DEVICE_DISCONNECTED_C) 
                   ? "Errore sensore!" 
                   : String(ultimaTemperatura, 2) + " °C";

  #ifdef MODALITA_CLIENT
    String oraStr = ottieniDataOra();
  #else
    String oraStr = "Modalità offline (Access Point)";
  #endif

  String json = "{\"temp\":\"" + tempStr + "\",\"ora\":\"" + oraStr + "\"}";
  server.send(200, "application/json", json);
}

// Pagina HTML salvata in memoria Flash (PROGMEM) per non sprecare RAM
const char paginaHTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="it">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Stazione Termica ESP32-C3</title>
  <style>
    body { font-family: Arial, sans-serif; text-align: center; background-color: #eef2f5; margin-top: 40px; }
    .card { background: white; padding: 30px; border-radius: 15px; box-shadow: 0 4px 10px rgba(0,0,0,0.1); display: inline-block; max-width: 400px; width: 90%; }
    .temp { font-size: 56px; font-weight: bold; color: #007bff; margin: 15px 0; }
    .info { background: #f8f9fa; padding: 12px; border-radius: 8px; margin-top: 15px; font-size: 15px; color: #333; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Stazione Termica ESP32-C3</h2>
    <div class="temp" id="temperatura">Caricamento...</div>
    <div class="info">
      <p><b>Data e Ora:</b><br><span id="orario">--/--/----</span></p>
      <p><b>Rete:</b> <span id="rete">%RETE%</span></p>
    </div>
    <p style="color: #888; font-size: 12px; margin-top: 20px;">Aggiornamento in tempo reale (1 sec)</p>
  </div>

  <script>
    function aggiornaDati() {
      fetch('/dati')
        .then(response => response.json())
        .then(data => {
          document.getElementById('temperatura').textContent = data.temp;
          document.getElementById('orario').textContent = data.ora;
        })
        .catch(err => console.error('Errore connessione:', err));
    }
    setInterval(aggiornaDati, 1000);
    aggiornaDati();
  </script>
</body>
</html>
)rawliteral";

// Funzione che serve la pagina web principale
void mostraPaginaWeb() {
  String html = FPSTR(paginaHTML);
  #ifdef MODALITA_CLIENT
    html.replace("%RETE%", "Wi-Fi Client (Connesso)");
  #else
    html.replace("%RETE%", "Access Point Locale");
  #endif
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);
  
  // Configurazione LED di controllo su Pin 1: parte ACCESO finché non c'è connessione
  pinMode(LED_ERRORE_PIN, OUTPUT);
  digitalWrite(LED_ERRORE_PIN, HIGH);
  
  delay(1000);

  // Inizializzazione sensore DS18B20 su TX (GPIO 21) in modalità non bloccante
  sensors.begin();
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();

  Serial.println("\n=== AVVIO STAZIONE TERMICA COMPLETA ===");

  #ifdef MODALITA_CLIENT
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid_client, pass_client);
    Serial.print("Connessione a: ");
    Serial.println(ssid_client);

    int tentativi = 0;
    while (WiFi.status() != WL_CONNECTED && tentativi < 30) {
      delay(500);
      Serial.print(".");
      tentativi++;
    }

    if (WiFi.status() == WL_CONNECTED) {
      digitalWrite(LED_ERRORE_PIN, LOW); // Connesso -> spegne il LED di errore
      Serial.println("\nWi-Fi connesso!");
      Serial.print("Apri nel browser: http://");
      Serial.println(WiFi.localIP());

      configTzTime(timeZone, ntpServer);
      Serial.println("Sincronizzazione ora NTP avviata...");
    } else {
      digitalWrite(LED_ERRORE_PIN, HIGH); // Errore -> mantiene il LED acceso
      Serial.println("\nErrore connessione Wi-Fi! LED di segnalazione attivo.");
    }

  #else
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid_ap, pass_ap);
    digitalWrite(LED_ERRORE_PIN, LOW); // Access Point attivo -> LED spento
    Serial.println("Access Point avviato!");
    Serial.print("Collegati alla rete: ");
    Serial.println(ssid_ap);
    Serial.print("Apri nel browser: http://");
    Serial.println(WiFi.softAPIP());
  #endif

  // Configurazione rotte del Web Server
  server.on("/", mostraPaginaWeb);
  server.on("/dati", inviaDati);
  server.begin();
  Serial.println("Server Web attivo!");
}

void loop() {
  // Gestisce le richieste HTTP dei client
  server.handleClient();

  // Monitoraggio continuo stato Wi-Fi per il LED su Pin 1
  #ifdef MODALITA_CLIENT
    if (WiFi.status() != WL_CONNECTED) {
      digitalWrite(LED_ERRORE_PIN, HIGH); // NON connesso -> LED ACCESO
    } else {
      digitalWrite(LED_ERRORE_PIN, LOW);  // Connesso -> LED SPENTO
    }
  #else
    digitalWrite(LED_ERRORE_PIN, LOW);
  #endif

  // Lettura periodica della temperatura (ogni 1000 ms) senza bloccare il codice
  if (millis() - ultimoAggiornamentoSensore >= intervalloLettura) {
    ultimoAggiornamentoSensore = millis();
    ultimaTemperatura = sensors.getTempCByIndex(0);
    sensors.requestTemperatures(); // Prepara la lettura per il secondo successivo
  }
}
