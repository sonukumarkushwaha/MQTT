#include "Provisioning.h"
#include "Settings.h"
#include "Config.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>

Provisioning provisioning;

static WebServer  server(80);
static DNSServer  dns;
static IPAddress  apIP(192, 168, 4, 1);

// HTML-escape for values placed in attributes / textareas.
static String esc(const String& in) {
    String o; o.reserve(in.length() + 8);
    for (char c : in) {
        switch (c) {
            case '&': o += F("&amp;");  break;
            case '<': o += F("&lt;");   break;
            case '>': o += F("&gt;");   break;
            case '"': o += F("&quot;"); break;
            default:  o += c;           break;
        }
    }
    return o;
}

// JSON-escape for SSID strings returned by /scan.
static String jsonEsc(const String& in) {
    String o; o.reserve(in.length() + 8);
    for (char c : in) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c >= 32)          { o += c; }
    }
    return o;
}

// ---------------------------------------------------------------------------
//  GET /scan -> JSON list of nearby networks (sorted client-side).
// ---------------------------------------------------------------------------
static void handleScan() {
    int n = WiFi.scanNetworks();
    String j = "[";
    for (int i = 0; i < n; ++i) {
        if (i) j += ",";
        j += "{\"ssid\":\"";  j += jsonEsc(WiFi.SSID(i));
        j += "\",\"rssi\":";  j += WiFi.RSSI(i);
        j += ",\"lock\":";    j += (WiFi.encryptionType(i) != WIFI_AUTH_OPEN) ? "true" : "false";
        j += "}";
    }
    j += "]";
    WiFi.scanDelete();
    server.send(200, "application/json", j);
}

// ---------------------------------------------------------------------------
//  GET /  -> the styled setup form, pre-filled with current settings.
// ---------------------------------------------------------------------------
static void handleRoot() {
    String p; p.reserve(9000);

    p += F(R"P(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content='width=device-width,initial-scale=1'>
<title>Funtoo Game Setup</title><style>
*{box-sizing:border-box}
body{font-family:-apple-system,Segoe UI,Roboto,Arial,sans-serif;margin:0;
background:linear-gradient(135deg,#1e3c72,#2a5298);min-height:100vh;padding:18px;color:#222}
.card{max-width:560px;margin:0 auto;background:#fff;border-radius:18px;
box-shadow:0 12px 40px rgba(0,0,0,.35);overflow:hidden}
.hd{background:linear-gradient(135deg,#ff6a00,#ee0979);color:#fff;padding:26px 20px;text-align:center}
.hd h1{margin:0;font-size:23px;letter-spacing:.5px}
.hd p{margin:6px 0 0;opacity:.92;font-size:13px}
.bd{padding:20px}
label{display:block;font-weight:600;font-size:13px;margin:14px 0 5px;color:#475467}
input,select,textarea{width:100%;padding:11px 12px;border:1px solid #d0d5dd;border-radius:10px;
font-size:15px;outline:none;background:#fff}
input:focus,select:focus,textarea:focus{border-color:#2a5298;box-shadow:0 0 0 3px rgba(42,82,152,.15)}
textarea{height:110px;font-family:monospace;font-size:11px}
.row{display:flex;gap:8px;align-items:flex-end}
.row .grow{flex:1}
.btn{border:0;border-radius:10px;padding:12px 16px;font-size:15px;font-weight:600;cursor:pointer}
.btn-scan{background:#eef2ff;color:#2a5298;white-space:nowrap}
.btn-mqtt{background:#f3f4f6;color:#344054;width:100%;margin-top:16px}
.btn-save{background:linear-gradient(135deg,#11998e,#38ef7d);color:#fff;width:100%;
margin-top:18px;font-size:17px;padding:15px}
.mqtt{display:none;margin-top:10px;border-top:1px dashed #e0e0e0;padding-top:6px}
small{color:#98a2b3}
</style></head><body onload=scan()>
<div class=card>
<div class=hd><h1>Funtoo Game Setup</h1><p>WiFi &middot; Mode &middot; MQTT</p></div>
<div class=bd><form method=POST action=/save>
<label>Nearby networks</label>
<div class=row>
<select class=grow id=netlist onchange=pick()></select>
<button type=button class='btn btn-scan' onclick=scan()>&#128269; Scan</button>
</div>
<label>WiFi SSID</label><input id=ssid name=ssid value=")P");
    p += esc(settings.ssid);
    p += F(R"P("><label>WiFi Password</label><input name=pass type=text value=")P");
    p += esc(settings.pass);
    p += F(R"P("><label>Mode</label><select name=mode><option value=online)P");
    if (settings.online)  p += F(" selected");
    p += F(R"P(>Online (MQTT)</option><option value=offline)P");
    if (!settings.online) p += F(" selected");
    p += F(R"P(>Offline (buttons)</option></select>
<button type=button class='btn btn-mqtt' onclick=toggle()>&#9881; MQTT Settings</button>
<div class=mqtt id=m>
<label>AWS_IOT_ENDPOINT</label><input name=endpoint value=")P");
    p += esc(settings.endpoint);
    p += F(R"P("><label>AWS_IOT_PUBLISH_TOPIC</label><input name=pub value=")P");
    p += esc(settings.pubTopic);
    p += F(R"P("><label>AWS_IOT_SUBSCRIBE_TOPIC</label><input name=sub value=")P");
    p += esc(settings.subTopic);
    p += F(R"P("><label>THINGNAME</label><input name=thing value=")P");
    p += esc(settings.thingName);
    p += F(R"P("><label>DEVICE_ID</label><input name=dev value=")P");
    p += esc(settings.deviceId);
    p += F(R"P("><label>AWS_CERT_CA</label><textarea name=ca>)P");
    p += esc(settings.certCA);
    p += F(R"P(</textarea><label>AWS_CERT_CRT</label><textarea name=crt>)P");
    p += esc(settings.certCRT);
    p += F(R"P(</textarea><label>AWS_CERT_PRIVATE</label><textarea name=key>)P");
    p += esc(settings.certKey);
    p += F(R"P(</textarea></div>
<button type=submit class='btn btn-save'>Save &amp; Reboot</button>
</form></div></div>
<script>
function pick(){var v=document.getElementById('netlist').value;if(v)document.getElementById('ssid').value=v;}
function toggle(){var m=document.getElementById('m');m.style.display=(m.style.display=='block')?'none':'block';}
function scan(){var s=document.getElementById('netlist');s.innerHTML='<option>scanning...</option>';
fetch('/scan').then(r=>r.json()).then(d=>{s.innerHTML='<option value="">-- select a network --</option>';
d.sort((a,b)=>b.rssi-a.rssi);d.forEach(function(n){var o=document.createElement('option');
o.value=n.ssid;o.textContent=n.ssid+(n.lock?' \u{1F512}':'')+'  ('+n.rssi+'dBm)';s.appendChild(o);});})
.catch(function(e){s.innerHTML='<option>scan failed - retry</option>';});}
</script></body></html>)P");

    server.send(200, "text/html", p);
}

// ---------------------------------------------------------------------------
//  POST /save -> persist everything, then reboot into normal operation.
// ---------------------------------------------------------------------------
static void handleSave() {
    settings.ssid      = server.arg("ssid");
    settings.pass      = server.arg("pass");
    settings.online    = (server.arg("mode") == "online");
    settings.endpoint  = server.arg("endpoint");
    settings.pubTopic  = server.arg("pub");
    settings.subTopic  = server.arg("sub");
    settings.thingName = server.arg("thing");
    settings.deviceId  = server.arg("dev");
    settings.certCA    = server.arg("ca");
    settings.certCRT   = server.arg("crt");
    settings.certKey   = server.arg("key");
    settings.save();

    server.send(200, "text/html",
                F("<!doctype html><html><head><meta name=viewport "
                  "content='width=device-width,initial-scale=1'><style>"
                  "body{font-family:sans-serif;background:#1e3c72;color:#fff;"
                  "text-align:center;padding-top:80px}</style></head><body>"
                  "<h2>&#9989; Saved</h2><p>Rebooting…</p></body></html>"));
    delay(800);
    ESP.restart();
}

// ---------------------------------------------------------------------------
void Provisioning::start() {
    // AP_STA so we can scan for networks while still serving the portal.
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(Config::SETUP_AP_SSID, Config::SETUP_AP_PASS);

    dns.start(53, "*", apIP);   // captive portal: send every host to us

    server.on("/", handleRoot);
    server.on("/scan", handleScan);
    server.on("/save", HTTP_POST, handleSave);
    server.onNotFound(handleRoot);
    server.begin();

    Serial.printf("\n=== SETUP MODE ===\nAP: %s  pass: %s\nOpen http://192.168.4.1\n",
                  Config::SETUP_AP_SSID, Config::SETUP_AP_PASS);
}

void Provisioning::loop() {
    dns.processNextRequest();
    server.handleClient();
}
