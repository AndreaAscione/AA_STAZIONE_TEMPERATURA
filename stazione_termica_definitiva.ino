#include <WiFi.h>
#include <WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "time.h"

// Scelta modalità: attiva (#define) per Wi-Fi + NTP, commentata (//) per Access Point
#define MODALITA_CLIENT

// --- CREDENZIALI WI-FI ---
const char* ssid_client = "motog24_9712"; // Nome hotspot/router
const char* pass_client = "Wotan257";         // <-- Inserisci qui la password
const char* ssid_ap = "Stazione_Termica_ESP32";
const char* pass_ap = "Password123";

// --- CONFIGURAZIONE NTP (Fuso orario Italia) ---
const char* ntpServer = "pool.ntp.org";
const char* timeZone = "CET-1CEST,M3.5.0,M10.5.0/3";

// --- CONFIGURAZIONE HARDWARE ESP32-C3 ---
#define ONE_WIRE_BUS 21      // Pin TX -> Sensore DS18B20
#define LED_ERRORE_PIN 1     // Pin 1 -> LED di controllo (ACCESO se NON connesso)

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
WebServer server(80);

// Variabili per lettura sensore asincrona (non bloccante) e stato Wi-Fi
float ultimaTemperatura = DEVICE_DISCONNECTED_C;
unsigned long ultimoAggiornamentoSensore = 0;
const unsigned long intervalloLettura = 1000;
bool eraConnesso = false;

// Restituisce data e ora sincronizzate via NTP
String ottieniDataOra() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "In attesa di sincronizzazione NTP...";
  }
  char buffer[30];
  strftime(buffer, sizeof(buffer), "%d/%m/%Y - %H:%M:%S", &timeinfo);
  return String(buffer);
}

// Endpoint /dati: invia temperatura e ora in formato JSON al browser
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

// Pagina HTML salvata in memoria Flash (PROGMEM) per risparmiare RAM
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
    // Richiede i dati JSON ogni secondo; AbortController rileva la perdita di rete entro 1.5s
    function aggiornaDati() {
      const controller = new AbortController();
      const timeoutId = setTimeout(() => controller.abort(), 1500);

      fetch('/dati', { signal: controller.signal })
        .then(response => response.json())
        .then(data => {
          clearTimeout(timeoutId);
          document.getElementById('temperatura').textContent = data.temp;
          document.getElementById('orario').textContent = data.ora;
          document.getElementById('rete').textContent = '%RETE%';
          document.getElementById('rete').style.color = 'green';
        })
        .catch(err => {
          // Segnala visivamente sul browser che la connessione con l'ESP32 è caduta
          document.getElementById('temperatura').textContent = '--.- °C';
          document.getElementById('orario').textContent = 'Connessione persa';
          document.getElementById('rete').textContent = 'Disconnesso (Offline)';
          document.getElementById('rete').style.color = 'red';
        });
    }
    setInterval(aggiornaDati, 1000);
    aggiornaDati();
  </script>
</body>
</html>
)rawliteral";

// Serve la pagina web principale sostituendo lo stato rete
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
  
  // LED di controllo su Pin 1: parte ACCESO finché il Wi-Fi non si connette
  pinMode(LED_ERRORE_PIN, OUTPUT);
  digitalWrite(LED_ERRORE_PIN, HIGH);
  delay(1000);

  // Avvia sensore DS18B20 in modalità non bloccante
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
      digitalWrite(LED_ERRORE_PIN, LOW);
      eraConnesso = true;
      Serial.println("\n[OK] Wi-Fi connesso!");
      Serial.print("Apri nel browser: http://");
      Serial.println(WiFi.localIP());

      configTzTime(timeZone, ntpServer);
      Serial.println("Sincronizzazione ora NTP avviata...");
    } else {
      digitalWrite(LED_ERRORE_PIN, HIGH);
      eraConnesso = false;
      Serial.println("\n[AVVISO] Connessione Wi-Fi non ancora riuscita! LED ACCESO.");
    }
  #else
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid_ap, pass_ap);
    digitalWrite(LED_ERRORE_PIN, LOW);
    Serial.println("Access Point avviato!");
    Serial.print("Collegati alla rete: ");
    Serial.println(ssid_ap);
    Serial.print("Apri nel browser: http://");
    Serial.println(WiFi.softAPIP());
  #endif

  server.on("/", mostraPaginaWeb);
  server.on("/dati", inviaDati);
  server.begin();
  Serial.println("Server Web attivo!");
}

void loop() {
  server.handleClient();

  // Controllo continuo Wi-Fi: gestisce LED, messaggi seriali e avvio NTP
  #ifdef MODALITA_CLIENT
    bool connessoOra = (WiFi.status() == WL_CONNECTED);

    if (!connessoOra) {
      digitalWrite(LED_ERRORE_PIN, HIGH);
      if (eraConnesso) {
        Serial.println("[AVVISO] Connessione Wi-Fi persa! LED di segnalazione ACCESO.");
        eraConnesso = false;
      }
    } else {
      digitalWrite(LED_ERRORE_PIN, LOW);
      if (!eraConnesso) {
        Serial.print("[OK] Connessione Wi-Fi attiva! IP: http://");
        Serial.println(WiFi.localIP());
        configTzTime(timeZone, ntpServer);
        Serial.println("Sincronizzazione ora NTP avviata...");
        eraConnesso = true;
      }
    }
  #else
    digitalWrite(LED_ERRORE_PIN, LOW);
  #endif

  // Lettura temperatura ogni 1000 ms senza bloccare il server
  if (millis() - ultimoAggiornamentoSensore >= intervalloLettura) {
    ultimoAggiornamentoSensore = millis();
    ultimaTemperatura = sensors.getTempCByIndex(0);
    sensors.requestTemperatures();
  }
}

