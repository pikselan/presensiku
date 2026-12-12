// =====================================================================
//  provisioning_server_esp32.cpp
// =====================================================================
#include "platform/esp32/provisioning_server_esp32.h"

#include <Arduino.h>
#include <WiFi.h>

#include <cstring>

#include "config.h"
#include "core/log.h"
#include "core/url.h"

namespace psk {

namespace {

// ---------------------------------------------------------------------
//  Configuration page (single-file, no external assets)
// ---------------------------------------------------------------------
const char kPageHeader[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="id"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Presensiku - Konfigurasi Perangkat</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--ink:#e2e8f0;--muted:#94a3b8;--accent:#38bdf8;--ok:#34d399;--bad:#f87171}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;
background:radial-gradient(circle at 20% 0%,#1e3a8a 0%,var(--bg) 55%);color:var(--ink);
font:15px/1.5 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;padding:16px}
.card{width:100%;max-width:460px;background:var(--card);border:1px solid #334155;
border-radius:16px;padding:22px;box-shadow:0 20px 50px rgba(0,0,0,.35)}
h1{font-size:1.2rem;margin:0 0 4px}
.sub{color:var(--muted);font-size:.85rem;margin:0 0 18px}
label{display:block;font-size:.8rem;font-weight:600;letter-spacing:.02em;
text-transform:uppercase;color:var(--muted);margin:14px 0 6px}
input{width:100%;padding:11px 12px;border-radius:10px;border:1px solid #475569;
background:#0f172a;color:var(--ink);font:inherit;font-size:.95rem}
input:focus{outline:2px solid var(--accent);outline-offset:1px;border-color:var(--accent)}
button{margin-top:20px;width:100%;padding:13px;border:0;border-radius:10px;
background:var(--accent);color:#04263a;font:inherit;font-weight:700;font-size:1rem;cursor:pointer}
button:disabled{opacity:.6;cursor:progress}
.msg{margin-top:16px;padding:12px;border-radius:10px;font-size:.9rem;display:none}
.msg.show{display:block}
.msg.ok{background:rgba(52,211,153,.12);border:1px solid var(--ok);color:var(--ok)}
.msg.bad{background:rgba(248,113,113,.12);border:1px solid var(--bad);color:var(--bad)}
.msg.wait{background:rgba(56,189,248,.12);border:1px solid var(--accent);color:var(--accent)}
.hint{color:var(--muted);font-size:.78rem;margin-top:6px;line-height:1.4}
footer{margin-top:18px;color:var(--muted);font-size:.75rem;text-align:center}
</style></head><body>
<div class="card">
<h1>Konfigurasi Presensiku</h1>
<p class="sub">Hubungkan perangkat absensi ke Wi-Fi sekolah dan server presensi.</p>
<form id="f" method="POST" action="/save" novalidate>
<label for="ssid">SSID Wi-Fi</label>
<input id="ssid" name="ssid" maxlength="32" required autocomplete="off" placeholder="Mis. WiFi-Sekolah">
<label for="pass">Password Wi-Fi</label>
<input id="pass" name="pass" type="password" maxlength="64" autocomplete="new-password" placeholder="Biarkan kosong bila terbuka">
<label for="url">URL Server</label>
<input id="url" name="url" maxlength="128" required inputmode="url" placeholder="https://presensi.sekolah.id">
<div class="hint">Gunakan HTTPS. Sertifikat server wajib valid (<code>https://</code>).</div>
<label for="devid">Device ID</label>
<input id="devid" name="device_id" maxlength="40" required autocomplete="off" placeholder="Mis. DEV-GERBANG-01">
<label for="token">Device Token</label>
<input id="token" name="token" type="password" maxlength="96" required autocomplete="new-password" placeholder="Token dari admin">
<button id="btn" type="submit">Simpan &amp; Verifikasi</button>
</form>
<div id="msg" class="msg"></div>
<footer>Presensiku ESP32 &middot; firmware )HTML";

const char kPageFooter[] PROGMEM = R"HTML(</footer>
</div>
<script>
const f=document.getElementById('f'),btn=document.getElementById('btn'),msg=document.getElementById('msg');
let poll=null;
function show(cls,text){msg.className='msg show '+cls;msg.textContent=text;}
f.addEventListener('submit',async e=>{
  e.preventDefault();
  const data=new FormData(f);
  if(!data.get('ssid')||!data.get('url')||!data.get('device_id')||!data.get('token')){
    show('bad','Semua kolom wajib diisi kecuali password Wi-Fi.');return;
  }
  btn.disabled=true;show('wait','Mengirim konfigurasi...');
  try{
    const r=await fetch('/save',{method:'POST',body:data});
    if(!r.ok)throw new Error('HTTP '+r.status);
    show('wait','Memverifikasi koneksi ke server... (maks. 30 detik)');
    poll=setInterval(status,1500);
  }catch(err){btn.disabled=false;show('bad','Gagal mengirim: '+err.message);}
});
async function status(){
  try{
    const r=await fetch('/status',{cache:'no-store'});
    const j=await r.json();
    if(j.state===1){clearInterval(poll);btn.disabled=false;
      show('ok',j.message||'Berhasil. Perangkat siap digunakan.');
      setTimeout(()=>{location.reload()},4000);}
    else if(j.state===2){clearInterval(poll);btn.disabled=false;
      show('bad',j.message||'Verifikasi gagal.');}
  }catch(e){}
}
</script></body></html>)HTML";

}  // namespace

ProvisioningServerEsp32::ProvisioningServerEsp32() {
  server_ = WebServer(80);
}

bool ProvisioningServerEsp32::begin(const char *apSsid, const char *apPassword) {
  (void)apPassword;
  if (active_) return true;

  strncpy(apSsid_, apSsid ? apSsid : "", sizeof(apSsid_) - 1);
  const String ip = WiFi.softAPIP().toString();
  if (ip.length() > 0 && ip != "0.0.0.0") {
    strncpy(apIp_, ip.c_str(), sizeof(apIp_) - 1);
  }

  // Captive portal: resolve every hostname to our own IP.
  dns_.setErrorReplyCode(DNSReplyCode::NoError);
  dns_.start(53, "*", WiFi.softAPIP());

  server_.on("/", HTTP_GET, [this] { handleRoot(); });
  server_.on("/save", HTTP_POST, [this] { handleSave(); });
  server_.on("/status", HTTP_GET, [this] { handleStatus(); });
  server_.onNotFound([this] { handleNotFound(); });
  server_.begin();
  active_ = true;
  PSK_LOG_INFO("Portal konfigurasi siap di http://%s", apIp_);
  return true;
}

void ProvisioningServerEsp32::end() {
  if (!active_) return;
  server_.stop();
  dns_.stop();
  active_ = false;
  PSK_LOG_INFO("Portal konfigurasi dihentikan");
}

bool ProvisioningServerEsp32::active() const { return active_; }

void ProvisioningServerEsp32::handle() {
  if (!active_) return;
  dns_.processNextRequest();
  server_.handleClient();
}

bool ProvisioningServerEsp32::takePendingSubmission(Settings &out) {
  if (!hasPending_) return false;
  hasPending_ = false;
  out = pending_;
  resultState_ = 0;
  resultMessage_[0] = '\0';
  return true;
}

void ProvisioningServerEsp32::setVerificationResult(bool ok, const char *message) {
  resultState_ = ok ? 1 : 2;
  strncpy(resultMessage_, message ? message : "", sizeof(resultMessage_) - 1);
}

bool ProvisioningServerEsp32::lockedOut() const {
  return badAttempts_ >= AP_AUTH_MAX_ATTEMPTS &&
         (int32_t)(millis() - lockoutUntil_) < 0;
}

const char *ProvisioningServerEsp32::apIp() const { return apIp_; }

// ---------------------------------------------------------------------
//  Handlers
// ---------------------------------------------------------------------
void ProvisioningServerEsp32::handleRoot() {
  if (!clientAllowed()) return;
  String page;
  page.reserve(3200);
  page += FPSTR(kPageHeader);
  page += FW_VERSION;
  page += FPSTR(kPageFooter);
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "text/html; charset=utf-8", page);
}

bool ProvisioningServerEsp32::validSsid(const String &s) {
  if (s.length() == 0 || s.length() > 32) return false;
  for (char c : s) {
    if ((uint8_t)c < 32) return false;  // control characters
  }
  return true;
}

bool ProvisioningServerEsp32::validUrl(const String &s) {
  return s.length() > 0 && s.length() < 128 && isHttpUrl(s.c_str());
}

bool ProvisioningServerEsp32::clientAllowed() {
  if (lockedOut()) {
    server_.send(429, "text/plain", "Terlalu banyak percobaan. Tunggu 1 menit.");
    return false;
  }
  // Requests must come through the AP interface (no LAN/WAN exposure).
  const IPAddress remote = server_.client().remoteIP();
  if (remote != WiFi.softAPIP()) {
    const uint32_t apNet = (uint32_t)WiFi.softAPIP();
    const uint32_t mask = (uint32_t)IPAddress(255, 255, 255, 0);
    if (((uint32_t)remote & mask) != (apNet & mask)) {
      server_.send(403, "text/plain", "Hanya dari jaringan konfigurasi perangkat.");
      return false;
    }
  }
  return true;
}

void ProvisioningServerEsp32::handleSave() {
  if (!clientAllowed()) return;

  const String ssid = server_.arg("ssid");
  const String pass = server_.arg("pass");
  const String url = server_.arg("url");
  const String devId = server_.arg("device_id");
  const String token = server_.arg("token");

  String problem;
  if (!validSsid(ssid)) problem = "SSID tidak valid (1-32 karakter).";
  else if (pass.length() > 64) problem = "Password Wi-Fi terlalu panjang.";
  else if (!validUrl(url)) problem = "URL harus diawali http:// atau https:// dan valid.";
  else if (devId.length() == 0 || devId.length() > 40) problem = "Device ID wajib diisi (maks. 40).";
  else if (token.length() == 0 || token.length() > 96) problem = "Device Token wajib diisi (maks. 96).";

  if (!problem.isEmpty()) {
    if (badAttempts_ < 250) badAttempts_++;
    if (badAttempts_ >= AP_AUTH_MAX_ATTEMPTS) lockoutUntil_ = millis() + AP_AUTH_LOCKOUT_MS;
    server_.sendHeader("Cache-Control", "no-store");
    server_.send(400, "text/plain; charset=utf-8", problem);
    return;
  }

  // Copy into the pending submission; apPassword is preserved so the AP
  // keeps its generated WPA2 password after reconfiguration.
  pending_ = Settings();
  strncpy(pending_.ssid, ssid.c_str(), sizeof(pending_.ssid) - 1);
  strncpy(pending_.password, pass.c_str(), sizeof(pending_.password) - 1);
  String normalized = url;
  normalized.trim();
  strncpy(pending_.serverUrl, normalized.c_str(), sizeof(pending_.serverUrl) - 1);
  trimTrailingSlash(pending_.serverUrl);
  strncpy(pending_.deviceId, devId.c_str(), sizeof(pending_.deviceId) - 1);
  strncpy(pending_.deviceToken, token.c_str(), sizeof(pending_.deviceToken) - 1);
  hasPending_ = true;
  resultState_ = 0;
  resultMessage_[0] = '\0';
  badAttempts_ = 0;

  // Secrets are never echoed back.
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", "{\"success\":true}");
  PSK_LOG_INFO("Konfigurasi diterima dari %s", server_.client().remoteIP().toString().c_str());
}

namespace {
// Escapes a string for inclusion inside a JSON string literal. Messages
// are currently fixed text, but escaping keeps this correct if a message
// ever contains a quote, backslash, or control character.
void jsonEscape(const char *in, char *out, size_t outLen) {
  if (outLen == 0) return;
  size_t j = 0;
  for (const char *p = in; p != nullptr && *p != '\0' && j + 1 < outLen; ++p) {
    const unsigned char c = (unsigned char)*p;
    const char *escaped = nullptr;
    char buf[8];
    switch (c) {
      case '\"': escaped = "\\\""; break;
      case '\\': escaped = "\\\\"; break;
      case '\n': escaped = "\\n"; break;
      case '\r': escaped = "\\r"; break;
      case '\t': escaped = "\\t"; break;
      default:
        if (c < 0x20) {
          snprintf(buf, sizeof(buf), "\\u%04x", c);
          escaped = buf;
        }
        break;
    }
    if (escaped != nullptr) {
      for (const char *e = escaped; *e != '\0' && j + 1 < outLen; ++e) out[j++] = *e;
    } else {
      out[j++] = (char)c;
    }
  }
  out[j] = '\0';
}
}  // namespace

void ProvisioningServerEsp32::handleStatus() {
  if (!clientAllowed()) return;
  char msg[200];
  char ssid[100];
  jsonEscape(resultMessage_, msg, sizeof(msg));
  jsonEscape(apSsid_, ssid, sizeof(ssid));
  char json[320];
  snprintf(json, sizeof(json),
           "{\"state\":%u,\"message\":\"%s\",\"device\":\"%s\",\"fw\":\"%s\"}",
           (unsigned)resultState_, msg, ssid, FW_VERSION);
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", json);
}

void ProvisioningServerEsp32::handleNotFound() {
  if (!clientAllowed()) return;
  // Captive portal behaviour: anything else points at the config page.
  server_.sendHeader("Location", String("http://") + apIp_ + "/", true);
  server_.send(302, "text/html", "<a href=\"/\">Konfigurasi</a>");
}

}  // namespace psk
