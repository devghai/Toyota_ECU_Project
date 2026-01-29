#include <WiFi.h>
#include <WebServer.h>

const char* ssid = "CoolantGuage";
const char* password = "coolant123";

WebServer server(80);

struct TempMetric {
  float c; // celsius
  float f; // fahrenheit
  bool valid; // do we have real data?
};

struct AllTemps {
  TempMetric coolant;
  TempMetric iat;
  TempMetric cat; 
};

AllTemps gTemps;

void handleRoot() {
  String html = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <meta name="viewport" content="width=device-width, initial-scale=1">
      <title>Engine Temps</title>
      <style>
        body {
          margin: 0;
          background: #000;
          color: #fff;
          font-family: -apple-system, BlinkMacSystemFont, Arial, sans-serif;
          display: flex;
          flex-direction: column;
          gap: 12px;
          padding: 12px;
        }
        .card {
          border-radius: 12px;
          padding: 16px;
          text-align: center;
          background: #222;
          transition: background 0.3s ease;
        }
        .title {
          font-size: 18px;
          margin-bottom: 8px;
          opacity: 0.8;
        }
        .value {
          font-size: 42px;
          font-weight: bold;
          margin-bottom: 4px;
        }
        .subtitle {
          font-size: 14px;
          opacity: 0.8;
        }
      </style>
    </head>
    <body>

      <div id="coolant" class="card">
        <div class="title">Coolant Temperature</div>
        <div class="value" id="coolantVal">--.- F</div>
        <div class="subtitle" id="coolantSub">Waiting for data...</div>
      </div>

      <div id="iat" class="card">
        <div class="title">Intake Air Temperature</div>
        <div class="value" id="iatVal">--.- F</div>
        <div class="subtitle" id="iatSub">Waiting for data...</div>
      </div>

      <div id="cat" class="card">
        <div class="title">Catalyst Temperature</div>
        <div class="value" id="catVal">---- F</div>
        <div class="subtitle" id="catSub">Waiting for data...</div>
      </div>

      <script>
        function setCardColor(elem, tempF, ranges) {
          if (tempF === null) {
            elem.style.background = "#550000"; // no data
            return;
          }
          const goodMin = ranges[0];
          const goodMax = ranges[1];
          const warnMax = ranges[2];

          if (tempF < goodMin || tempF > warnMax) {
            elem.style.background = "#8B0000"; // red
          } else if (tempF > goodMax && tempF <= warnMax) {
            elem.style.background = "#b8860b"; // yellow
          } else {
            elem.style.background = "#006400"; // green
          }
        }

        async function updateTemps() {
          try {
            const res = await fetch('/api/temps');
            const data = await res.json();

            // Coolant
            const coolCard = document.getElementById('coolant');
            const coolValEl = document.getElementById('coolantVal');
            const coolSub = document.getElementById('coolantSub');
            if (!data.coolant || !data.coolant.valid) {
              coolValEl.textContent = "--.- F";
              coolSub.textContent = "No coolant data";
              setCardColor(coolCard, null);
            } else {
              const tF = data.coolant.f;
              coolValEl.textContent = tF.toFixed(1) + " F";
              coolSub.textContent = data.coolant.c.toFixed(1) + " C";
              setCardColor(coolCard, tF, [150, 220, 235]);
            }

            // IAT
            const iatCard = document.getElementById('iat');
            const iatValEl = document.getElementById('iatVal');
            const iatSub = document.getElementById('iatSub');
            if (!data.iat || !data.iat.valid) {
              iatValEl.textContent = "--.- F";
              iatSub.textContent = "No intake data";
              setCardColor(iatCard, null);
            } else {
              const tF = data.iat.f;
              iatValEl.textContent = tF.toFixed(1) + " F";
              iatSub.textContent = data.iat.c.toFixed(1) + " C";
              setCardColor(iatCard, tF, [50, 110, 140]);
            }

            // CAT
            const catCard = document.getElementById('cat');
            const catValEl = document.getElementById('catVal');
            const catSub = document.getElementById('catSub');
            if (!data.cat || !data.cat.valid) {
              catValEl.textContent = "---- F";
              catSub.textContent = "No catalyst data";
              setCardColor(catCard, null);
            } else {
              const tF = data.cat.f;
              catValEl.textContent = Math.round(tF) + "F";
              catSub.textContent = data.cat.c.toFixed(1) + "C";
              setCardColor(catCard, tF, [600, 1500, 1700]);
            }

          } catch (e) {
            console.log(e);
          }
        }

        setInterval(updateTemps, 1000);
        updateTemps();
      </script>

    </body>
    </html>
  )rawliteral";

  server.send(200, "text/html", html);
}

void handleTemps() {
  gTemps.coolant = {90.0f, 194.0f, true};
  gTemps.iat = {35.0f, 95.0f, true};
  gTemps.cat = {650.0f, 1202.0f, true};

  String json = "{";

    json += "\"coolant\":{";
  json += "\"valid\":" + String(gTemps.coolant.valid ? "true" : "false") + ",";
  json += "\"c\":" + String(gTemps.coolant.c, 1) + ",";
  json += "\"f\":" + String(gTemps.coolant.f, 1);
  json += "},";

  json += "\"iat\":{";
  json += "\"valid\":" + String(gTemps.iat.valid ? "true" : "false") + ",";
  json += "\"c\":" + String(gTemps.iat.c, 1) + ",";
  json += "\"f\":" + String(gTemps.iat.f, 1);
  json += "},";

  json += "\"cat\":{";
  json += "\"valid\":" + String(gTemps.cat.valid ? "true" : "false") + ",";
  json += "\"c\":" + String(gTemps.cat.c, 1) + ",";
  json += "\"f\":" + String(gTemps.cat.f, 1);
  json += "}";

  json += "}";

  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  delay(1000);                 // give time for Serial to attach
  Serial.println("Starting WiFi Access Point...");

  bool ok = WiFi.softAP(ssid, password);

  if (ok) {
    Serial.println("AP started successfully!");
  } else {
    Serial.println("AP start FAILED!");
  }
  
  Serial.print("AP IP adress: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/api/temps", handleTemps);

  server.begin();
  Serial.println("HTTP server started"); 
}

void loop() {
  server.handleClient();
}
