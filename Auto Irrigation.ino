#include <WiFi.h>

#define SOIL_MOISTURE_PIN 34
#define RELAY_PIN 26

// LEDs
#define RED_LED_PIN 12
#define GREEN_LED_PIN 14
#define BLUE_LED_PIN 27

const char* ssid = "Jamesoneea";
const char* password = "james@123";

const char* loginUsername = "admin";
const char* loginPassword = "1234";

int dryThreshold = 200;
int wetThreshold = 300;

WiFiServer server(80);
String header;
bool isAuthenticated = false;
bool pumpOn = false;
bool autoMode = false;

String logs = "";

void addLog(String message) {
  String timeStamp = "[" + String(millis() / 1000) + "s] ";
  logs += timeStamp + message + "<br>";
  if (logs.length() > 2000) logs = logs.substring(logs.length() - 2000);
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(BLUE_LED_PIN, OUTPUT);
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(BLUE_LED_PIN, LOW);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println("Connected: " + WiFi.localIP().toString());
  server.begin();
  addLog("System started. WiFi connected.");
}

void updateLEDs(int moisture) {
  digitalWrite(RED_LED_PIN, moisture < dryThreshold);
  digitalWrite(GREEN_LED_PIN, moisture >= dryThreshold && moisture <= wetThreshold);
  digitalWrite(BLUE_LED_PIN, moisture > wetThreshold);
}

void loop() {
  WiFiClient client = server.available();
  if (!client) return;

  header = "";
  String currentLine = "";

  while (client.connected()) {
    if (client.available()) {
      char c = client.read();
      header += c;

      if (c == '\n') {
        if (currentLine.length() == 0) {
          // Handle AJAX moisture reading
          if (header.indexOf("GET /moisture") >= 0) {
            int moisture = analogRead(SOIL_MOISTURE_PIN);
            updateLEDs(moisture);
            String status = (moisture < dryThreshold) ? "DRY" : (moisture > wetThreshold ? "WET" : "OK");

            client.println("HTTP/1.1 200 OK");
            client.println("Content-Type: application/json\n");
            client.print("{\"moisture\":");
            client.print(moisture);
            client.print(",\"status\":\"");
            client.print(status);
            client.println("\"}");
            client.stop();
            return;
          }

          // Basic Auth
          if (!isAuthenticated && header.indexOf("Authorization: Basic") >= 0) {
            int idx = header.indexOf("Basic") + 6;
            String encoded = header.substring(idx, header.indexOf('\n', idx));
            encoded.trim();
            if (encoded == "YWRtaW46MTIzNA==") { // "admin:1234"
              isAuthenticated = true;
              addLog("Login successful.");
            }
          }

          if (!isAuthenticated) {
            client.println("HTTP/1.1 401 Unauthorized");
            client.println("WWW-Authenticate: Basic realm=\"Login\"");
            client.println("Content-Type: text/html\n");
            client.println(R"rawliteral(
<!DOCTYPE html><html><head>
<style>
:root {
  --danger-bg: #f8d7da;
  --danger-text: #721c24;
  --danger-border: #f5c6cb;
}

body {
  font-family: 'Segoe UI', Roboto, sans-serif;
  background: linear-gradient(135deg, #f5f7fa 0%, #e2e6ea 100%);
  display: flex;
  justify-content: center;
  align-items: center;
  height: 100vh;
  margin: 0;
  padding: 20px;
}

.auth-container {
  background: white;
  border-radius: 10px;
  box-shadow: 0 4px 20px rgba(0,0,0,0.1);
  padding: 30px;
  max-width: 400px;
  width: 100%;
  text-align: center;
}

.auth-alert {
  background: var(--danger-bg);
  color: var(--danger-text);
  border: 1px solid var(--danger-border);
  border-radius: 8px;
  padding: 20px;
  margin-bottom: 20px;
}

h2 {
  color: var(--danger-text);
  margin-bottom: 15px;
}

p {
  margin-bottom: 0;
}
</style>
</head>
<body>
  <div class="auth-container">
    <div class="auth-alert">
      <h2>Access Denied</h2>
      <p>Authentication required to access this system</p>
    </div>
  </div>
</body></html>
)rawliteral");
            break;
          }

          // Read sensor and update
          int moisture = analogRead(SOIL_MOISTURE_PIN);
          updateLEDs(moisture);

          if (autoMode) {
            if (moisture < dryThreshold && !pumpOn) {
              pumpOn = true;
              digitalWrite(RELAY_PIN, HIGH);
              addLog("AUTO: Soil dry. Pump turned ON.");
            } else if (moisture > wetThreshold && pumpOn) {
              pumpOn = false;
              digitalWrite(RELAY_PIN, LOW);
              addLog("AUTO: Soil wet. Pump turned OFF.");
            }
          }

          String alertClass = "info", statusText = "Soil moisture is OK.";
          if (moisture < dryThreshold) { alertClass = "danger"; statusText = "Soil is DRY!"; }
          else if (moisture > wetThreshold) { alertClass = "success"; statusText = "Soil is WET!"; }

          String modeText = autoMode ? "Auto (Soil Based)" : "Manual (User Controlled)";
          String pumpState = pumpOn ? "ON" : "OFF";

          client.println("HTTP/1.1 200 OK");
          client.println("Content-type:text/html\n");
          client.println(R"rawliteral(
<!DOCTYPE html><html><head>
<title>Smart Irrigation</title>
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<style>
:root {
  --primary: #4a6fa5;
  --primary-dark: #3a5a8a;
  --secondary: #6c757d;
  --success: #28a745;
  --danger: #dc3545;
  --warning: #ffc107;
  --info: #17a2b8;
  --light: #f8f9fa;
  --dark: #343a40;
  --white: #ffffff;
  --gray: #e9ecef;
  --border-radius: 8px;
  --box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1);
  --transition: all 0.3s ease;
}

* {
  box-sizing: border-box;
  margin: 0;
  padding: 0;
}

body {
  font-family: 'Segoe UI', Roboto, 'Helvetica Neue', sans-serif;
  background: linear-gradient(135deg, #f5f7fa 0%, #c3cfe2 100%);
  color: #212529;
  line-height: 1.6;
  padding: 20px;
  min-height: 100vh;
}

.container {
  background: var(--white);
  border-radius: var(--border-radius);
  padding: 30px;
  box-shadow: var(--box-shadow);
  max-width: 800px;
  width: 100%;
  margin: 20px auto;
}

.header {
  text-align: center;
  margin-bottom: 25px;
}

h1 {
  color: var(--primary-dark);
  margin-bottom: 10px;
  font-weight: 600;
}

.status {
  padding: 15px;
  border-radius: var(--border-radius);
  margin-bottom: 20px;
  font-weight: 500;
  text-align: center;
  box-shadow: var(--box-shadow);
  transition: var(--transition);
}

.danger {
  background: #ffebee;
  color: var(--danger);
  border-left: 5px solid var(--danger);
}

.success {
  background: #e8f5e9;
  color: var(--success);
  border-left: 5px solid var(--success);
}

.info {
  background: #e3f2fd;
  color: var(--info);
  border-left: 5px solid var(--info);
}

.data-panel {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
  gap: 20px;
  margin-bottom: 25px;
}

.data-card {
  background: var(--white);
  border-radius: var(--border-radius);
  padding: 15px;
  box-shadow: var(--box-shadow);
  text-align: center;
}

.data-card h3 {
  color: var(--secondary);
  font-size: 1rem;
  margin-bottom: 10px;
}

.data-card p {
  font-size: 1.5rem;
  font-weight: 600;
  color: var(--primary-dark);
}

.control-panel {
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  gap: 10px;
  margin-bottom: 25px;
}

.btn {
  padding: 10px 20px;
  border: none;
  border-radius: var(--border-radius);
  font-weight: 500;
  cursor: pointer;
  transition: var(--transition);
  text-decoration: none;
  display: inline-block;
  text-align: center;
}

.btn-primary {
  background: var(--primary);
  color: var(--white);
}

.btn-primary:hover {
  background: var(--primary-dark);
  transform: translateY(-2px);
}

.btn-success {
  background: var(--success);
  color: var(--white);
}

.btn-success:hover {
  background: #218838;
  transform: translateY(-2px);
}

.btn-danger {
  background: var(--danger);
  color: var(--white);
}

.btn-danger:hover {
  background: #c82333;
  transform: translateY(-2px);
}

.btn-secondary {
  background: var(--secondary);
  color: var(--white);
}

.btn-secondary:hover {
  background: #5a6268;
  transform: translateY(-2px);
}

.settings-panel {
  background: var(--light);
  border-radius: var(--border-radius);
  padding: 20px;
  margin-bottom: 25px;
  box-shadow: var(--box-shadow);
}

.settings-form {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: center;
  gap: 15px;
}

.form-group {
  display: flex;
  align-items: center;
  gap: 10px;
}

input[type='number'] {
  width: 80px;
  padding: 8px;
  border: 1px solid #ced4da;
  border-radius: var(--border-radius);
  text-align: center;
  font-size: 1rem;
}

.log-panel {
  background: var(--white);
  border-radius: var(--border-radius);
  padding: 15px;
  box-shadow: var(--box-shadow);
}

.log-box {
  background: var(--light);
  border: 1px solid #dee2e6;
  border-radius: var(--border-radius);
  padding: 15px;
  height: 200px;
  overflow-y: auto;
  font-family: 'Courier New', monospace;
  font-size: 0.9rem;
  line-height: 1.5;
}

.log-entry {
  margin-bottom: 5px;
  padding-bottom: 5px;
  border-bottom: 1px solid #eee;
}

.log-entry:last-child {
  border-bottom: none;
}

@media (max-width: 600px) {
  .container {
    padding: 20px;
  }
  
  .data-panel {
    grid-template-columns: 1fr;
  }
  
  .control-panel {
    flex-direction: column;
  }
  
  .btn {
    width: 100%;
  }
}
</style>
<script>
function fetchMoisture() {
  fetch("/moisture")
    .then(res => res.json())
    .then(data => {
      document.getElementById("moistureValue").innerText = data.moisture;
      document.getElementById("statusText").innerText = 
        data.status == "DRY" ? "Soil is DRY!" : 
        (data.status == "WET" ? "Soil is WET!" : "Soil moisture is OK.");
      document.getElementById("statusText").className = "status " + 
        (data.status == "DRY" ? "danger" : 
        (data.status == "WET" ? "success" : "info"));
    });
}
setInterval(fetchMoisture, 2000);
window.onload = fetchMoisture;
</script>
</head>
<body>
<div class="container">
  <div class="header">
    <h1>Smart Irrigation System</h1>
  </div>
  
  <div id="statusText" class="status )rawliteral" + alertClass + R"rawliteral(">)rawliteral" + statusText + R"rawliteral(</div>
  
  <div class="data-panel">
    <div class="data-card">
      <h3>Soil Moisture</h3>
      <p id="moistureValue">)rawliteral" + String(moisture) + R"rawliteral(</p>
    </div>
    <div class="data-card">
      <h3>Operation Mode</h3>
      <p>)rawliteral" + modeText + R"rawliteral(</p>
    </div>
    <div class="data-card">
      <h3>Pump Status</h3>
      <p>)rawliteral" + pumpState + R"rawliteral(</p>
    </div>
  </div>
  
  <div class="control-panel">
    <a class="btn )rawliteral" + (autoMode ? "btn-success" : "btn-secondary") + R"rawliteral(" href="/auto">Auto Mode</a>
    <a class="btn )rawliteral" + (!autoMode ? "btn-primary" : "btn-secondary") + R"rawliteral(" href="/manual">Manual Mode</a>
    <a class="btn )rawliteral" + (pumpOn ? "btn-danger" : "btn-primary") + R"rawliteral(" href="/)rawliteral" + (pumpOn ? "pumpOff" : "pumpOn") + R"rawliteral(">)rawliteral" + (pumpOn ? "Turn Pump OFF" : "Turn Pump ON") + R"rawliteral(</a>
  </div>
  
  <div class="settings-panel">
    <h3>Threshold Settings</h3>
    <form class="settings-form" action="/setThreshold" method="get">
      <div class="form-group">
        <label>Dry Threshold &lt;</label>
        <input type="number" name="dry" value=")rawliteral" + String(dryThreshold) + R"rawliteral(">
      </div>
      <div class="form-group">
        <label>Wet Threshold &gt;</label>
        <input type="number" name="wet" value=")rawliteral" + String(wetThreshold) + R"rawliteral(">
      </div>
      <button class="btn btn-primary" type="submit">Update Thresholds</button>
    </form>
  </div>
  
  <div class="log-panel">
    <h3>System Logs</h3>
    <div class="log-box">)rawliteral" + logs + R"rawliteral(</div>
  </div>
</div>
</body>
</html>
)rawliteral");

          break;
        } else currentLine = "";
      } else if (c != '\r') currentLine += c;
    }
  }

  if (header.indexOf("GET /pumpOn") >= 0) {
    pumpOn = true;
    digitalWrite(RELAY_PIN, HIGH);
    addLog("Manual: Pump turned ON.");
  } else if (header.indexOf("GET /pumpOff") >= 0) {
    pumpOn = false;
    digitalWrite(RELAY_PIN, LOW);
    addLog("Manual: Pump turned OFF.");
  } else if (header.indexOf("GET /auto") >= 0) {
    autoMode = true;
    addLog("Switched to AUTO mode.");
  } else if (header.indexOf("GET /manual") >= 0) {
    autoMode = false;
    addLog("Switched to MANUAL mode.");
  } else if (header.indexOf("GET /setThreshold") >= 0) {
    int dryIdx = header.indexOf("dry=");
    int wetIdx = header.indexOf("&wet=");
    if (dryIdx >= 0 && wetIdx > dryIdx) {
      dryThreshold = header.substring(dryIdx + 4, wetIdx).toInt();
      int amp = header.indexOf(" ", wetIdx);
      wetThreshold = header.substring(wetIdx + 5, amp).toInt();
      addLog("Thresholds updated: Dry<" + String(dryThreshold) + ", Wet>" + String(wetThreshold));
    }
  }

  delay(1);
  client.stop();
}