# Stazione Temperatura IoT con ESP32-C3

Progetto di laboratorio di Telecomunicazioni realizzato con microcontrollore **ESP32-C3** e sensore di temperatura digitale **DS18B20**. Il sistema acquisisce la temperatura ambientale e la rende consultabile tramite un'interfaccia web ospitata direttamente dal microcontrollore, affiancando al dato termico il riferimento temporale sincronizzato via rete.

---

## Obiettivo del progetto

Realizzare una stazione di monitoraggio termico autonoma e modulare capace di:
* Leggere la temperatura tramite protocollo **1-Wire**.
* Operare sia collegata a una rete Wi-Fi esistente (**Modalità Client / STA**), sia generando una propria rete locale (**Modalità Access Point / AP**).
* Sincronizzare data e ora tramite server **NTP** con gestione automatica del fuso orario italiano (ora solare/legale).
* Esporre i dati in tempo reale attraverso un **Web Server** integrato sull'ESP32-C3 senza bloccare l'esecuzione del programma.

---

## Hardware e Librerie

### Componenti principali
* **Microcontrollore:** ESP32-C3
* **Sensore di temperatura:** DS18B20 (collegato sul bus 1-Wire al **GPIO 21**)
* **Segnalazione stato/errore:** LED di stato integrato/collegato alla scheda (nella versione definitiva)

### Librerie utilizzate
* `OneWire.h` e `DallasTemperature.h` — gestione del bus 1-Wire e lettura del sensore DS18B20.
* `WiFi.h` — configurazione della connettività Wi-Fi (modalità `WIFI_STA` e `WIFI_AP`).
* `WebServer.h` — gestione delle richieste HTTP e distribuzione dell'interfaccia web (versione definitiva).
* `time.h` — sincronizzazione dell'orologio di sistema tramite protocollo NTP e formattazione data/ora.

---

## Sviluppo Incrementale: i 4 Test Preliminari

Prima di assemblare il firmware completo, il progetto è stato suddiviso in **quattro fasi di test** per isolare e verificare singolarmente ogni sottosistema hardware e software:

### 1. `01_ds18b20_test.ino` — Test del sensore di temperatura
* **Scopo:** Verificare la corretta comunicazione fisica e logica tra il sensore DS18B20 e l'ESP32-C3 sul **GPIO 21**, senza l'interferenza di rete o server web.
* **Funzionamento:** Inizializza il bus 1-Wire, rileva il numero di dispositivi collegati (`getDeviceCount()`), interroga il sensore ogni 2 secondi e stampa la temperatura in gradi Celsius sul Monitor Seriale, gestendo eventuali disconnessioni tramite la costante `DEVICE_DISCONNECTED_C`.

### 2. `02_wifi_unito_test.ino` — Test della connettività Wi-Fi (Client e Access Point)
* **Scopo:** Isolare la gestione della rete e testare entrambe le modalità operative del modulo Wi-Fi.
* **Funzionamento:** Utilizza la compilazione condizionale (`#ifdef MODALITA_CLIENT`) per selezionare in fase di compilazione tra:
  * **Modalità Client (`WIFI_STA`):** connessione a un router/hotspot esistente (fino a 30 tentativi da 500 ms) con stampa dell'IP assegnato e monitoraggio dello stato.
  * **Modalità Access Point (`WIFI_AP`):** creazione di una rete Wi-Fi generata direttamente dall'ESP32-C3 con monitoraggio del numero di dispositivi client collegati (`softAPgetStationNum()`).

### 3. `03_ntp_test.ino` — Test sincronizzazione orario NTP
* **Scopo:** Verificare l'acquisizione di data e ora reali tramite rete, compensando l'assenza di un modulo RTC hardware dedicato sull'ESP32-C3.
* **Funzionamento:** Connette la scheda in modalità Client, interroga il server `pool.ntp.org` tramite `configTzTime()` applicando la stringa POSIX per il fuso orario italiano (`CET-1CEST,M3.5.0,M10.5.0/3`) e formatta data e ora (`GG/MM/AAAA HH:MM:SS`) con `getLocalTime()` e `strftime()`.

### 4. `04_unione_test_integrato.ino` — Test di integrazione e logging CSV
* **Scopo:** Verificare l'interazione simultanea tra Wi-Fi, NTP e sensore DS18B20 prima dell'aggiunta dell'interfaccia web.
* **Funzionamento:** Sostituisce i ritardi bloccanti (`delay`) con una temporizzazione non bloccante basata su `millis()` (intervallo di 60 secondi), applica controlli con `return` in caso di mancata risposta del sensore o dell'orario e stampa i campioni sul Monitor Seriale in formato tabellare **CSV** (`Data,Ora,Temperatura_C`).

---

## Versione Definitiva della Stazione

Il codice finale unisce tutti i moduli testati nelle fasi precedenti e aggiunge lo strato di presentazione web:

* **Acquisizione non bloccante:** La lettura del sensore e l'aggiornamento temporale vengono gestiti tramite `millis()`, permettendo al microcontrollore di servire le richieste HTTP in qualsiasi momento senza rallentamenti.
* **Doppia modalità di rete:** Mantiene la selezione tramite `#ifdef MODALITA_CLIENT` per adattare la stazione sia a reti domestiche/scolastiche (con sincronizzazione NTP attiva) sia a contesti isolati privi di router (modalità Access Point).
* **Web Server e Interfaccia Web:** L'ESP32-C3 espone una pagina web accessibile da browser tramite l'indirizzo IP della scheda, mostrando temperatura attuale, orario aggiornato e stato del sistema.
* **Diagnostica visiva:** Integra la gestione degli errori di connessione o di lettura del sensore tramite segnalazione su LED e messaggi su seriale.

---

## Possibili Sviluppi Futuri

* **Separazione modulare dell'interfaccia Web:** Spostare il codice HTML/CSS/JavaScript dalla stringa nel firmware C++ a un file dedicato (`index.html`) caricato nella memoria Flash tramite file system (es. **LittleFS**), migliorando la leggibilità e la manutenibilità del codice.
* **Uscita locale su display:** Affiancare o sostituire l'interfaccia web con uno schermo OLED/LCD (es. via bus I2C) per la lettura diretta a bordo stazione.
* **Salvataggio storico locale:** Memorizzare i dati CSV su file interno o scheda SD per l'esportazione differita.
