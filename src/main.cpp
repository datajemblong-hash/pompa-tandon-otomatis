#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <WebSocketsServer.h>

// ==========================================
// KONFIGURASI WI-FI & Halaman Web
// ==========================================
const char* WIFI_SSID_HOME = "SSID_WIFI_RUMAH"; // Ubah sesuai SSID Wi-Fi rumah Anda
const char* WIFI_PASS_HOME = "PASSWORD_WIFI_RUMAH"; // Ubah sesuai Password Wi-Fi rumah Anda

const char* AP_SSID = "Pompa-Tandon-Otomatis";
const char* AP_PASS = "12345678";

// ==========================================
// PIN DEFINITION (Sesuai 2_Arsitektur.md & AGENTS.md)
// ==========================================
#define PIN_RELAY D1        // GPIO 5 (Output, Active LOW)
#define PIN_FLOW D2         // GPIO 4 (Input, Interrupt, YF-S201)
#define PIN_FLOAT_SW D5     // GPIO 14 (Input, Pull-up, Pelampung)

// ==========================================
// PARAMETER KALIBRASI & LOGIKA
// ==========================================
// YF-S201: F = 7.5 * Q (Q = L/min, F = Hz/pulsa per detik)
// Jadi, Volume per pulsa = 1 / (7.5 * 60) = 1 / 450 Liter
const float PULSE_FACTOR = 450.0; 

const uint32_t PUMP_STABILIZATION_TIME = 30000; // 30 detik pengecekan lost prime awal
const uint32_t DRY_RUN_DEBOUNCE_TIME = 10000;   // 10 detik proteksi sumur kering
const uint32_t COOLDOWN_DURATION = 900000;      // 15 menit cooldown sumur (900.000 ms)
const uint32_t PREVENTATIVE_CYCLE_INTERVAL = 3600000; // 1 jam interval pancingan (3.600.000 ms)
const float PREVENTATIVE_VOLUME_TARGET = 10.0;   // Target 10 Liter untuk preventative cycle
const float DRY_RUN_FLOW_THRESHOLD = 2.0;       // Ambang batas dry-run (2 L/min)

// ==========================================
// STATE MACHINE ENUM
// ==========================================
enum PumpState {
    STATE_IDLE,
    STATE_PUMPING,
    STATE_COOLDOWN,
    STATE_ERROR
};

// ==========================================
// VARIABEL GLOBAL (Non-Blocking & volatile)
// ==========================================
PumpState currentState = STATE_IDLE;
volatile uint32_t pulseCount = 0;
uint32_t lastPulseCount = 0;

float currentFlowRate = 0.0;    // L/min
float sessionVolume = 0.0;     // Liter
float dailyVolume = 0.0;       // Liter
uint32_t dailyRunTime = 0;     // Detik

// Waktu / Timers
uint32_t lastStateChangeMs = 0;
uint32_t lastFlowCalcMs = 0;
uint32_t lastSecondTickMs = 0;
uint32_t lastDailyResetMs = 0;
uint32_t lastPulseTimeMs = 0;
uint32_t idleStartMs = 0;
uint32_t pumpStartMs = 0;
uint32_t lowFlowStartMs = 0;

bool isPreventativeCycle = false;
bool manualOverride = false;
String lastErrorMsg = "";

// Web Server, WebSocket & OTA Update
ESP8266WebServer server(80);
ESP8266HTTPUpdateServer httpUpdater;
WebSocketsServer webSocket = WebSocketsServer(81);

// ==========================================
// INTERRUPT SERVICE ROUTINE (ISR) - RAM ATTR
// ==========================================
void IRAM_ATTR pulseCounter() {
    pulseCount++;
}

// Helper untuk konversi State ke String
String stateToString(PumpState state) {
    switch (state) {
        case STATE_IDLE: return "IDLE";
        case STATE_PUMPING: return "PUMPING";
        case STATE_COOLDOWN: return "COOLDOWN";
        case STATE_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

// ==========================================
// BROADCAST STATUS VIA WEBSOCKET
// ==========================================
void broadcastStatus() {
    uint32_t currentMs = millis();
    uint32_t cooldownRemaining = 0;
    if (currentState == STATE_COOLDOWN) {
        uint32_t elapsed = currentMs - lastStateChangeMs;
        if (elapsed < COOLDOWN_DURATION) {
            cooldownRemaining = (COOLDOWN_DURATION - elapsed) / 1000;
        }
    }

    // Buat JSON String secara manual (hemat memori & tanpa library eksternal)
    String json = "{";
    json += "\"state\":\"" + stateToString(currentState) + "\",";
    json += "\"flowRate\":" + String(currentFlowRate, 2) + ",";
    json += "\"sessionVolume\":" + String(sessionVolume, 2) + ",";
    json += "\"dailyVolume\":" + String(dailyVolume, 2) + ",";
    json += "\"dailyRunTime\":" + String(dailyRunTime) + ",";
    json += "\"cooldownTimeRemaining\":" + String(cooldownRemaining) + ",";
    json += "\"isPreventative\":" + String(isPreventativeCycle ? "true" : "false") + ",";
    json += "\"manualOverride\":" + String(manualOverride ? "true" : "false") + ",";
    json += "\"floatSwitch\":" + String(digitalRead(PIN_FLOAT_SW) == LOW ? "\"BUTUH AIR\"" : "\"PENUH\"") + ",";
    json += "\"error\":\"" + lastErrorMsg + "\"";
    json += "}";

    webSocket.broadcastTXT(json);
}

// ==========================================
// TRANSISI STATE MACHINE
// ==========================================
void transitionTo(PumpState newState, String reason = "") {
    Serial.printf("[STATE] Transisi dari %s ke %s. Alasan: %s\n", 
                  stateToString(currentState).c_str(), 
                  stateToString(newState).c_str(), 
                  reason.c_str());
                  
    currentState = newState;
    lastStateChangeMs = millis();

    switch (newState) {
        case STATE_IDLE:
            digitalWrite(PIN_RELAY, HIGH); // MATIKAN (Active LOW)
            isPreventativeCycle = false;
            sessionVolume = 0.0;
            idleStartMs = millis();
            break;

        case STATE_PUMPING:
            digitalWrite(PIN_RELAY, LOW); // NYALAKAN (Active LOW)
            sessionVolume = 0.0;
            pumpStartMs = millis();
            lowFlowStartMs = 0;
            noInterrupts();
            pulseCount = 0;
            interrupts();
            break;

        case STATE_COOLDOWN:
            digitalWrite(PIN_RELAY, HIGH); // MATIKAN (Active LOW)
            // Tambahkan volume sesi ini ke akumulasi harian saat pompa berhenti
            dailyVolume += sessionVolume;
            isPreventativeCycle = false;
            break;

        case STATE_ERROR:
            digitalWrite(PIN_RELAY, HIGH); // MATIKAN (Active LOW)
            dailyVolume += sessionVolume;
            lastErrorMsg = reason;
            isPreventativeCycle = false;
            break;
    }

    broadcastStatus();
}

// ==========================================
// WEBSOCKET EVENT HANDLER
// ==========================================
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    if (type == WStype_TEXT) {
        String msg = String((char*)payload);
        Serial.printf("[WebSocket] Menerima pesan: %s\n", msg.c_str());

        if (msg == "manual_on") {
            if (currentState == STATE_IDLE) {
                manualOverride = true;
                transitionTo(STATE_PUMPING, "Manual ON dari Web UI");
            }
        } 
        else if (msg == "manual_off") {
            if (currentState == STATE_PUMPING) {
                manualOverride = false;
                transitionTo(STATE_IDLE, "Manual OFF dari Web UI");
            }
        } 
        else if (msg == "reset_error") {
            if (currentState == STATE_ERROR) {
                lastErrorMsg = "";
                transitionTo(STATE_IDLE, "Reset Error dari Web UI");
            }
        }
    }
}

// ==========================================
// DASHBOARD WEB UI HTML/CSS/JS (String PROGMEM)
// ==========================================
const char DASHBOARD_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="id">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Dashboard Kontrol Pompa Air Otomatis</title>
    <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;600;700&display=swap" rel="stylesheet">
    <style>
        :root {
            --bg-color: #0b0f19;
            --card-bg: rgba(255, 255, 255, 0.03);
            --card-border: rgba(255, 255, 255, 0.08);
            --primary: #4f46e5;
            --primary-hover: #4338ca;
            --success: #10b981;
            --warning: #f59e0b;
            --danger: #ef4444;
            --text-main: #f3f4f6;
            --text-muted: #9ca3af;
        }

        * {
            box-sizing: border-box;
            margin: 0;
            padding: 0;
            font-family: 'Outfit', sans-serif;
            -webkit-tap-highlight-color: transparent;
        }

        body {
            background-color: var(--bg-color);
            color: var(--text-main);
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            align-items: center;
            padding: 20px;
            overflow-x: hidden;
        }

        /* Glassmorphism Wrapper */
        .container {
            width: 100%;
            max-width: 600px;
            background: linear-gradient(135deg, rgba(255, 255, 255, 0.05), rgba(255, 255, 255, 0.01));
            backdrop-filter: blur(10px);
            border: 1px solid var(--card-border);
            border-radius: 24px;
            padding: 25px;
            box-shadow: 0 20px 50px rgba(0, 0, 0, 0.4);
            margin-top: 20px;
            position: relative;
        }

        /* Header */
        header {
            text-align: center;
            margin-bottom: 25px;
        }

        header h1 {
            font-size: 24px;
            font-weight: 700;
            background: linear-gradient(to right, #a5b4fc, #6366f1);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
            margin-bottom: 5px;
        }

        header p {
            font-size: 14px;
            color: var(--text-muted);
        }

        /* Error Banner */
        .error-banner {
            background: rgba(239, 68, 68, 0.15);
            border: 1px solid var(--danger);
            color: #fca5a5;
            padding: 15px;
            border-radius: 16px;
            margin-bottom: 20px;
            display: none;
            align-items: center;
            gap: 12px;
            animation: shake 0.5s ease;
        }

        @keyframes shake {
            0%, 100% { transform: translateX(0); }
            25% { transform: translateX(-5px); }
            75% { transform: translateX(5px); }
        }

        /* Status Badge */
        .status-section {
            display: flex;
            flex-direction: column;
            align-items: center;
            margin-bottom: 25px;
        }

        .status-badge {
            font-size: 18px;
            font-weight: 700;
            padding: 10px 24px;
            border-radius: 50px;
            display: inline-flex;
            align-items: center;
            gap: 8px;
            letter-spacing: 1px;
            text-transform: uppercase;
            box-shadow: 0 10px 20px rgba(0, 0, 0, 0.2);
            transition: all 0.5s ease;
        }

        /* State colors */
        .state-idle { background: rgba(156, 163, 175, 0.15); border: 1px solid var(--text-muted); color: var(--text-muted); }
        .state-pumping { background: rgba(16, 185, 129, 0.15); border: 1px solid var(--success); color: var(--success); box-shadow: 0 0 15px rgba(16, 185, 129, 0.3); }
        .state-cooldown { background: rgba(245, 158, 11, 0.15); border: 1px solid var(--warning); color: var(--warning); }
        .state-error { background: rgba(239, 68, 68, 0.2); border: 1px solid var(--danger); color: var(--danger); box-shadow: 0 0 15px rgba(239, 68, 68, 0.3); }

        .pulse-dot {
            width: 10px;
            height: 10px;
            border-radius: 50%;
            background-color: currentColor;
            display: inline-block;
        }
        .state-pumping .pulse-dot {
            animation: pulse-glow 1.5s infinite;
        }
        @keyframes pulse-glow {
            0% { transform: scale(0.8); opacity: 0.5; }
            50% { transform: scale(1.2); opacity: 1; }
            100% { transform: scale(0.8); opacity: 0.5; }
        }

        /* Grid Data */
        .grid-stats {
            display: grid;
            grid-template-columns: repeat(2, 1fr);
            gap: 15px;
            margin-bottom: 25px;
        }

        .card {
            background: var(--card-bg);
            border: 1px solid var(--card-border);
            border-radius: 18px;
            padding: 18px;
            display: flex;
            flex-direction: column;
            gap: 8px;
            transition: transform 0.3s ease, border-color 0.3s ease;
        }

        .card:hover {
            transform: translateY(-2px);
            border-color: rgba(255, 255, 255, 0.15);
        }

        .card-title {
            font-size: 12px;
            text-transform: uppercase;
            letter-spacing: 0.5px;
            color: var(--text-muted);
            font-weight: 600;
        }

        .card-value {
            font-size: 24px;
            font-weight: 700;
            color: var(--text-main);
        }

        .card-unit {
            font-size: 14px;
            color: var(--text-muted);
            font-weight: 400;
            margin-left: 4px;
        }

        /* Full Width Card (Cooldown / Info) */
        .full-card {
            grid-column: span 2;
        }

        /* Controls */
        .control-section {
            display: flex;
            flex-direction: column;
            gap: 12px;
            margin-top: 10px;
        }

        .btn {
            width: 100%;
            padding: 16px;
            border-radius: 16px;
            border: none;
            font-size: 16px;
            font-weight: 700;
            cursor: pointer;
            transition: all 0.3s ease;
            display: flex;
            justify-content: center;
            align-items: center;
            gap: 10px;
        }

        .btn-primary {
            background: var(--primary);
            color: white;
            box-shadow: 0 8px 20px rgba(79, 70, 229, 0.3);
        }
        .btn-primary:hover {
            background: var(--primary-hover);
        }
        .btn-danger {
            background: var(--danger);
            color: white;
            box-shadow: 0 8px 20px rgba(239, 68, 68, 0.3);
        }
        .btn-danger:hover {
            background: #dc2626;
        }
        .btn-disabled {
            background: #1f2937;
            color: #4b5563;
            cursor: not-allowed;
            box-shadow: none;
        }

        /* Connection status bar */
        .conn-status {
            display: flex;
            align-items: center;
            justify-content: center;
            gap: 8px;
            margin-top: 20px;
            font-size: 12px;
            color: var(--text-muted);
        }

        .conn-dot {
            width: 8px;
            height: 8px;
            border-radius: 50%;
            background-color: var(--danger);
        }
        .conn-connected {
            background-color: var(--success);
            box-shadow: 0 0 8px var(--success);
        }

        /* Responsive */
        @media (max-width: 480px) {
            .grid-stats {
                grid-template-columns: 1fr;
            }
            .full-card {
                grid-column: span 1;
            }
        }
    </style>
</head>
<body>

    <div class="container">
        <header>
            <h1>Kontrol Pompa Tandon</h1>
            <p>Sistem Proteksi Otomatis Dry-Running</p>
        </header>

        <!-- Error Banner -->
        <div id="errorBanner" class="error-banner">
            <svg style="width:24px;height:24px;fill:currentColor" viewBox="0 0 24 24">
                <path d="M12,2L1,21H23M12,6L19.8,20H4.2M11,16H13V18H11M11,10H13V14H11V10Z"/>
            </svg>
            <div>
                <strong>ALARM ERROR:</strong>
                <div id="errorText" style="font-size: 13px; margin-top: 2px;">Tusen Klep Bocor / Lost Prime</div>
            </div>
        </div>

        <!-- Status Badge -->
        <div class="status-section">
            <div id="statusBadge" class="status-badge state-idle">
                <span class="pulse-dot"></span>
                <span id="statusText">MEMUAT...</span>
            </div>
        </div>

        <!-- Stats Grid -->
        <div class="grid-stats">
            <div class="card">
                <div class="card-title">Debit Aliran</div>
                <div class="card-value"><span id="flowRate">0.0</span><span class="card-unit">L/min</span></div>
            </div>
            <div class="card">
                <div class="card-title">Sesi Aktif</div>
                <div class="card-value"><span id="sessionVolume">0.0</span><span class="card-unit">L</span></div>
            </div>
            <div class="card">
                <div class="card-title">Volume Hari Ini</div>
                <div class="card-value"><span id="dailyVolume">0.0</span><span class="card-unit">L</span></div>
            </div>
            <div class="card">
                <div class="card-title">Waktu Aktif Harian</div>
                <div class="card-value" id="dailyRunTime" style="font-size: 20px;">00:00:00</div>
            </div>

            <!-- Float Switch & Cycle Type Status -->
            <div class="card full-card">
                <div class="card-title">Status Pelampung & Operasi</div>
                <div style="display:flex; justify-content:space-between; align-items:center; margin-top:5px;">
                    <div>Pelampung: <strong id="floatSwitch" style="color:var(--primary);">MEMUAT...</strong></div>
                    <div>Tipe: <strong id="operationType" style="color:var(--text-main);">Normal</strong></div>
                </div>
            </div>

            <!-- Cooldown Card (Hanya muncul saat Cooldown) -->
            <div class="card full-card" id="cooldownCard" style="display: none; background: rgba(245, 158, 11, 0.08); border-color: rgba(245, 158, 11, 0.2);">
                <div class="card-title" style="color: var(--warning);">Masa Cooldown (Pemulihan Sumur)</div>
                <div class="card-value" style="color: var(--warning);"><span id="cooldownTimer">15:00</span> <span class="card-unit" style="color: var(--warning);">Mundur</span></div>
            </div>
        </div>

        <!-- Controls -->
        <div class="control-section">
            <button id="btnAction" class="btn btn-primary" onclick="togglePump()">
                NYALAKAN MANUAL
            </button>
            <button id="btnReset" class="btn btn-danger" style="display: none;" onclick="resetError()">
                RESET ERROR / ALARM
            </button>
        </div>

        <!-- Connection status -->
        <div class="conn-status">
            <span id="connDot" class="conn-dot"></span>
            <span id="connText">Terputus dari Controller</span>
        </div>
    </div>

    <script>
        let ws;
        let pState = "";

        function connectWS() {
            const host = window.location.hostname || "192.168.4.1";
            ws = new WebSocket('ws://' + host + ':81/');
            
            ws.onopen = () => {
                document.getElementById('connDot').className = 'conn-dot conn-connected';
                document.getElementById('connText').innerText = 'Tersambung ke Controller';
            };

            ws.onclose = () => {
                document.getElementById('connDot').className = 'conn-dot';
                document.getElementById('connText').innerText = 'Terputus, mencoba menyambung kembali...';
                setTimeout(connectWS, 2000);
            };

            ws.onmessage = (evt) => {
                const data = JSON.parse(evt.data);
                
                // Update State Badge
                const badge = document.getElementById('statusBadge');
                const text = document.getElementById('statusText');
                badge.className = 'status-badge';
                pState = data.state;
                
                if (data.state === "IDLE") {
                    badge.classList.add('state-idle');
                    text.innerText = "STANDBY (OFF)";
                    document.getElementById('btnAction').className = 'btn btn-primary';
                    document.getElementById('btnAction').innerText = 'NYALAKAN MANUAL';
                    document.getElementById('btnAction').disabled = false;
                    document.getElementById('btnReset').style.display = 'none';
                    document.getElementById('cooldownCard').style.display = 'none';
                    document.getElementById('errorBanner').style.display = 'none';
                } else if (data.state === "PUMPING") {
                    badge.classList.add('state-pumping');
                    text.innerText = "POMPA MENYALA";
                    document.getElementById('btnAction').className = 'btn btn-danger';
                    document.getElementById('btnAction').innerText = 'MATIKAN MANUAL';
                    document.getElementById('btnAction').disabled = false;
                    document.getElementById('btnReset').style.display = 'none';
                    document.getElementById('cooldownCard').style.display = 'none';
                    document.getElementById('errorBanner').style.display = 'none';
                } else if (data.state === "COOLDOWN") {
                    badge.classList.add('state-cooldown');
                    text.innerText = "COOLDOWN";
                    document.getElementById('btnAction').className = 'btn btn-disabled';
                    document.getElementById('btnAction').innerText = 'COOLDOWN POMPA';
                    document.getElementById('btnAction').disabled = true;
                    document.getElementById('btnReset').style.display = 'none';
                    document.getElementById('cooldownCard').style.display = 'block';
                    document.getElementById('errorBanner').style.display = 'none';
                    
                    // Format cooldown timer
                    let min = Math.floor(data.cooldownTimeRemaining / 60);
                    let sec = data.cooldownTimeRemaining % 60;
                    document.getElementById('cooldownTimer').innerText = `${min}:${sec < 10 ? '0' : ''}${sec}`;
                } else if (data.state === "ERROR") {
                    badge.classList.add('state-error');
                    text.innerText = "ALARM SYSTEM";
                    document.getElementById('btnAction').className = 'btn btn-disabled';
                    document.getElementById('btnAction').innerText = 'ERROR SYSTEM';
                    document.getElementById('btnAction').disabled = true;
                    document.getElementById('btnReset').style.display = 'block';
                    document.getElementById('cooldownCard').style.display = 'none';
                    document.getElementById('errorBanner').style.display = 'flex';
                    document.getElementById('errorText').innerText = data.error || "Tusen Klep Bocor / Lost Prime";
                }

                // Update Stats
                document.getElementById('flowRate').innerText = data.flowRate.toFixed(1);
                document.getElementById('sessionVolume').innerText = data.sessionVolume.toFixed(1);
                document.getElementById('dailyVolume').innerText = data.dailyVolume.toFixed(1);
                
                // Format Run Time (HH:MM:SS)
                let hours = Math.floor(data.dailyRunTime / 3600);
                let minutes = Math.floor((data.dailyRunTime % 3600) / 60);
                let seconds = data.dailyRunTime % 60;
                document.getElementById('dailyRunTime').innerText = 
                    `${hours < 10 ? '0' : ''}${hours}:${minutes < 10 ? '0' : ''}${minutes}:${seconds < 10 ? '0' : ''}${seconds}`;

                // Float switch status
                document.getElementById('floatSwitch').innerText = data.floatSwitch;
                if (data.floatSwitch === "BUTUH AIR") {
                    document.getElementById('floatSwitch').style.color = 'var(--warning)';
                } else {
                    document.getElementById('floatSwitch').style.color = 'var(--success)';
                }

                // Operation Type
                if (data.isPreventative) {
                    document.getElementById('operationType').innerText = "Siklus Pancingan (10L)";
                    document.getElementById('operationType').style.color = 'var(--warning)';
                } else if (data.manualOverride) {
                    document.getElementById('operationType').innerText = "Manual Override";
                    document.getElementById('operationType').style.color = 'var(--primary)';
                } else {
                    document.getElementById('operationType').innerText = "Otomatis";
                    document.getElementById('operationType').style.color = 'var(--success)';
                }
            };
        }

        function togglePump() {
            if (pState === "IDLE") {
                ws.send("manual_on");
            } else if (pState === "PUMPING") {
                ws.send("manual_off");
            }
        }

        function resetError() {
            ws.send("reset_error");
        }

        window.onload = connectWS;
    </script>
</body>
</html>
)rawhtml";

// ==========================================
// SETUP & INIALISASI KONTROLLER
// ==========================================
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=============================================");
    Serial.println("KONTROLER POMPA AIR OTOMATIS ESP8266 BERJALAN");
    Serial.println("=============================================");

    // 1. Inisialisasi Relay (Wajib HIGH agar langsung mati pada Active LOW)
    pinMode(PIN_RELAY, OUTPUT);
    digitalWrite(PIN_RELAY, HIGH);
    Serial.println("[Setup] Pin Relay D1 diatur ke OUTPUT - HIGH (OFF)");

    // 2. Inisialisasi Sensor & Switch Pelampung
    pinMode(PIN_FLOAT_SW, INPUT_PULLUP);
    pinMode(PIN_FLOW, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_FLOW), pulseCounter, RISING);
    Serial.println("[Setup] Pin Pelampung D5 & Sensor Flow D2 terkonfigurasi");

    // 3. Konfigurasi Mode Wi-Fi AP + STA (keduanya aktif)
    WiFi.mode(WIFI_AP_STA);
    
    // Konfigurasi SoftAP
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.printf("[Wi-Fi] Access Point aktif. SSID: %s | IP AP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

    // Konfigurasi STA (mencoba koneksi ke Wi-Fi rumah)
    WiFi.begin(WIFI_SSID_HOME, WIFI_PASS_HOME);
    Serial.printf("[Wi-Fi] Mencoba terhubung ke router: %s\n", WIFI_SSID_HOME);
    
    // Jangan menghalangi booting (non-blocking wait untuk Wi-Fi router)
    // ESP8266 akan terus berjalan meskipun tidak langsung terhubung ke router.
    
    // 4. Setup Web Server Route
    server.on("/", HTTP_GET, []() {
        server.send_P(200, "text/html", DASHBOARD_HTML);
    });

    // Setup OTA Update Server
    // Menggunakan user "admin" dan password dari AP_PASS
    httpUpdater.setup(&server, "/update", "admin", AP_PASS);
    
    // Start Servers
    server.begin();
    webSocket.begin();
    webSocket.onEvent(webSocketEvent);

    Serial.println("[Setup] Web Server & WebSocket Server dimulai");
    
    // Inisialisasi status waktu awal
    uint32_t currentMs = millis();
    lastStateChangeMs = currentMs;
    lastFlowCalcMs = currentMs;
    lastSecondTickMs = currentMs;
    lastDailyResetMs = currentMs;
    idleStartMs = currentMs;
}

// ==========================================
// LOOP UTAMA & STATE MACHINE LOGIC
// ==========================================
void loop() {
    // Jalankan service web server dan websocket
    server.handleClient();
    webSocket.loop();

    uint32_t currentMs = millis();

    // 1. Penanganan Overflow millis()
    if (currentMs < lastFlowCalcMs) {
        lastFlowCalcMs = currentMs;
        lastSecondTickMs = currentMs;
        lastStateChangeMs = currentMs;
        lastDailyResetMs = currentMs;
        if (idleStartMs > currentMs) idleStartMs = currentMs;
        if (pumpStartMs > currentMs) pumpStartMs = currentMs;
        if (lowFlowStartMs > currentMs) lowFlowStartMs = currentMs;
    }

    // 2. Penghitungan Flow Rate & Volume (Setiap 1 detik)
    if (currentMs - lastFlowCalcMs >= 1000) {
        uint32_t elapsedMs = currentMs - lastFlowCalcMs;
        lastFlowCalcMs = currentMs;

        // Baca pulsa secara aman dari ISR (non-blocking & proteksi race condition)
        noInterrupts();
        uint32_t currentPulses = pulseCount;
        pulseCount = 0;
        interrupts();

        // Q = (pulsa / detik) / 7.5
        float pulsesPerSecond = (float)currentPulses / (elapsedMs / 1000.0);
        currentFlowRate = pulsesPerSecond / 7.5; // L/min

        // Akumulasi volume sesi aktif
        if (currentState == STATE_PUMPING) {
            float addedVolume = (float)currentPulses / PULSE_FACTOR;
            sessionVolume += addedVolume;
        }

        // Tampilkan logger di Serial Monitor setiap 5 detik
        static uint8_t serialLogCount = 0;
        if (++serialLogCount >= 5) {
            serialLogCount = 0;
            Serial.printf("[Status] State: %s | Flow: %.2f L/min | Sesi: %.2f L | Hari: %.2f L | Pelampung: %s\n",
                          stateToString(currentState).c_str(),
                          currentFlowRate,
                          sessionVolume,
                          dailyVolume,
                          digitalRead(PIN_FLOAT_SW) == LOW ? "BUTUH AIR" : "PENUH");
        }
    }

    // 3. Tick Per Detik (Timer & Statistik Harian)
    if (currentMs - lastSecondTickMs >= 1000) {
        lastSecondTickMs = currentMs;

        // Broadcast status terkini ke seluruh client WebSocket
        broadcastStatus();

        // Akumulasi durasi aktif pompa harian
        if (currentState == STATE_PUMPING) {
            dailyRunTime++;
        }

        // Tampilkan info koneksi jika Wi-Fi berhasil tersambung
        static bool wasConnected = false;
        if (WiFi.status() == WL_CONNECTED && !wasConnected) {
            wasConnected = true;
            Serial.printf("[Wi-Fi] Tersambung ke Router. IP Lokal: %s\n", WiFi.localIP().toString().c_str());
        } else if (WiFi.status() != WL_CONNECTED && wasConnected) {
            wasConnected = false;
            Serial.println("[Wi-Fi] Koneksi ke Router terputus!");
        }
    }

    // 4. Reset Statistik Harian 24 Jam (86.400.000 ms)
    if (currentMs - lastDailyResetMs >= 86400000) {
        lastDailyResetMs = currentMs;
        dailyVolume = 0.0;
        dailyRunTime = 0;
        Serial.println("[Daily Reset] Statistik Volume Harian dan Waktu Aktif direset!");
    }

    // ==========================================
    // LOGIKA TRANSISI STATE MACHINE UTAMA
    // ==========================================
    switch (currentState) {
        case STATE_IDLE: {
            bool tandonNeedsWater = (digitalRead(PIN_FLOAT_SW) == LOW);
            uint32_t idleDuration = currentMs - idleStartMs;

            // Transisi ke PUMPING jika pelampung mendeteksi kosong OR mencapai interval preventative
            if (tandonNeedsWater) {
                isPreventativeCycle = false;
                transitionTo(STATE_PUMPING, "Pelampung mendeteksi tandon kosong");
            } 
            else if (idleDuration >= PREVENTATIVE_CYCLE_INTERVAL) {
                // Hanya jalankan preventative cycle jika tandon tidak penuh total
                // (misal, switch pelampung sedang dalam status HIGH tapi pipa hisap dikhawatirkan kosong)
                isPreventativeCycle = true;
                transitionTo(STATE_PUMPING, "Siklus Pencegahan Kehilangan Pancingan (1 Jam)");
            }
            break;
        }

        case STATE_PUMPING: {
            uint32_t pumpDuration = currentMs - pumpStartMs;
            bool tandonIsFull = (digitalRead(PIN_FLOAT_SW) == HIGH);

            // A. Pengecekan Proteksi Lost Prime (30 detik pertama)
            if (pumpDuration <= PUMP_STABILIZATION_TIME) {
                // Jika sudah menyala lebih dari 15 detik dan total volume masih 0 Liter
                // (Kita asumsikan setelah 30 detik pompa benar-benar lost prime jika tidak ada air terdeteksi)
                if (pumpDuration >= PUMP_STABILIZATION_TIME && sessionVolume <= 0.01) {
                    transitionTo(STATE_ERROR, "LOST PRIME / TUSEN KLEP BOCOR (Volume Sesi 0 Liter)");
                    break;
                }
            } 
            else {
                // B. Pengecekan Proteksi Dry-Running (Sumur Kering / Laju Aliran < 2 L/min)
                if (currentFlowRate < DRY_RUN_FLOW_THRESHOLD) {
                    if (lowFlowStartMs == 0) {
                        lowFlowStartMs = currentMs; // Mulai hitung mundur debounce 10 detik
                        Serial.println("[Warning] Laju aliran rendah terdeteksi. Memulai proteksi sumur kering...");
                    } 
                    else if (currentMs - lowFlowStartMs >= DRY_RUN_DEBOUNCE_TIME) {
                        transitionTo(STATE_COOLDOWN, "Sumur Kering (Debit < 2 L/min selama 10 detik)");
                        break;
                    }
                } else {
                    lowFlowStartMs = 0; // Reset jika debit air kembali normal
                }
            }

            // C. Kondisi Stop Pompa Normal
            if (isPreventativeCycle) {
                // Jika merupakan siklus pencegahan pancingan, pompa hanya memompa sampai 10 Liter
                if (sessionVolume >= PREVENTATIVE_VOLUME_TARGET) {
                    transitionTo(STATE_IDLE, "Siklus pancingan berhasil menyuplai 10 Liter");
                }
            } else {
                // Kondisi normal: matikan pompa jika tandon terdeteksi penuh oleh pelampung
                if (tandonIsFull) {
                    dailyVolume += sessionVolume; // Akumulasi ke harian
                    transitionTo(STATE_IDLE, "Pelampung mendeteksi tandon penuh");
                }
            }
            break;
        }

        case STATE_COOLDOWN: {
            uint32_t cooldownElapsed = currentMs - lastStateChangeMs;

            // Kembali ke IDLE setelah masa cooldown 15 menit selesai
            if (cooldownElapsed >= COOLDOWN_DURATION) {
                transitionTo(STATE_IDLE, "Masa Cooldown 15 menit selesai. Auto-retry...");
            }
            break;
        }

        case STATE_ERROR: {
            // State error bersifat permanen dan membutuhkan reset manual via Web UI atau tombol reset ESP8266
            break;
        }
    }
}
