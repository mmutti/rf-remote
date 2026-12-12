#include "portal.h"

#include <DNSServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

#include "codes.h"
#include "config.h"
#include "audio/sounds_file.h"
#include "learn/save.h"
#include "signal/sub_file.h"
#include "sound.h"
#include "web_page.h"

namespace {

constexpr const char* kPrefsNamespace = "rfremote";
constexpr const char* kPasswordKey = "appass";
constexpr const char* kPasswordAlphabet = "abcdefghjkmnpqrstuvwxyz23456789";
constexpr size_t kPasswordLength = 10;
constexpr const char* kUploadTempName = ".upload.tmp";
constexpr const char* kSoundsTempPath = "/.sounds.tmp";

const char* const kCaptiveProbes[] = {
    "/generate_204", "/gen_204",  "/hotspot-detect.html", "/library/test/success.html",
    "/ncsi.txt",     "/connecttest.txt", "/canonical.html", "/success.txt",
};

WebServer server(80);
DNSServer dns;
bool routesRegistered = false;
bool running = false;
uint32_t lastActivity = 0;
String ssid;
String password;
std::function<bool(const String&, String&)> sendHandler;

File uploadFile;
String uploadName;
String uploadError;
size_t uploadSize = 0;

File soundsUploadFile;
String soundsUploadError;
size_t soundsUploadSize = 0;
bool soundsUploadStarted = false;

void touch() { lastActivity = millis(); }

String jsonEscape(const String& text) {
  String out;
  for (size_t i = 0; i < text.length(); ++i) {
    char c = text[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      char buffer[8];
      snprintf(buffer, sizeof(buffer), "\\u%04x", c);
      out += buffer;
    } else {
      out += c;
    }
  }
  return out;
}

void sendResult(bool ok, const String& error) {
  String body = String("{\"ok\":") + (ok ? "true" : "false") + ",\"error\":\"" + jsonEscape(error) + "\"}";
  server.send(ok ? 200 : 400, "application/json", body);
}

String loadOrCreatePassword() {
  Preferences prefs;
  prefs.begin(kPrefsNamespace, false);
  String value = prefs.getString(kPasswordKey, "");
  if (value.length() != kPasswordLength) {
    value = "";
    size_t alphabetSize = strlen(kPasswordAlphabet);
    for (size_t i = 0; i < kPasswordLength; ++i) value += kPasswordAlphabet[esp_random() % alphabetSize];
    prefs.putString(kPasswordKey, value);
  }
  prefs.end();
  return value;
}

void redirectToPortal() {
  server.sendHeader("Location", portalUrl(), true);
  server.send(302, "text/plain", "");
}

void handleRoot() {
  touch();
  server.send(200, "text/html", WEB_PAGE_HTML);
}

void handleFiles() {
  touch();
  String body = "[";
  bool first = true;
  for (const String& name : codesList()) {
    std::string text;
    String protocol;
    String error;
    double freqMhz = 0;
    if (!codesRead(name, text)) {
      error = "Cannot read file";
    } else {
      sig::ParseResult parsed = sig::parseSubFile(text);
      if (parsed.ok) {
        protocol = parsed.file.protocol_name.c_str();
        freqMhz = parsed.file.frequency_hz / 1e6;
      } else {
        error = parsed.error.c_str();
      }
    }
    if (!first) body += ",";
    first = false;
    body += "{\"name\":\"" + jsonEscape(name) + "\",\"size\":" + String(static_cast<unsigned>(text.size())) +
            ",\"protocol\":\"" + jsonEscape(protocol) + "\",\"freq_mhz\":" + String(freqMhz, 2) +
            ",\"error\":\"" + jsonEscape(error) + "\"}";
  }
  body += "]";
  server.send(200, "application/json", body);
}

void discardUpload() {
  if (uploadFile) uploadFile.close();
  LittleFS.remove(codesPath(kUploadTempName));
}

void handleUploadChunk() {
  touch();
  HTTPUpload& upload = server.upload();
  switch (upload.status) {
    case UPLOAD_FILE_START: {
      uploadName = upload.filename;
      uploadError = sig::checkFileName(uploadName.c_str()).c_str();
      uploadSize = 0;
      if (uploadError.isEmpty()) {
        uploadFile = LittleFS.open(codesPath(kUploadTempName), FILE_WRITE);
        if (!uploadFile) uploadError = "Cannot write file";
      }
      break;
    }
    case UPLOAD_FILE_WRITE:
      if (!uploadError.isEmpty()) break;
      uploadSize += upload.currentSize;
      if (uploadSize > MAX_UPLOAD_BYTES) {
        uploadError = "File too large";
        discardUpload();
        break;
      }
      if (uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
        uploadError = "Storage full";
        discardUpload();
      }
      break;
    case UPLOAD_FILE_END: {
      if (!uploadError.isEmpty()) break;
      uploadFile.close();
      std::string text;
      if (!codesRead(kUploadTempName, text)) {
        uploadError = "Cannot read file";
      } else {
        sig::ParseResult parsed = sig::parseSubFile(text);
        if (!parsed.ok) uploadError = parsed.error.c_str();
      }
      if (!uploadError.isEmpty()) {
        discardUpload();
        break;
      }
      LittleFS.remove(codesPath(uploadName));
      if (!LittleFS.rename(codesPath(kUploadTempName), codesPath(uploadName))) {
        uploadError = "Cannot save file";
        discardUpload();
      }
      break;
    }
    case UPLOAD_FILE_ABORTED:
      uploadError = "Upload aborted";
      discardUpload();
      break;
  }
}

void handleUploadDone() {
  touch();
  if (uploadName.isEmpty() && uploadError.isEmpty()) uploadError = "No file";
  Serial.printf("Upload %s: %s\n", uploadName.c_str(), uploadError.isEmpty() ? "OK" : uploadError.c_str());
  sendResult(uploadError.isEmpty(), uploadError);
  uploadName = "";
  uploadError = "";
}

// Validates the "name" argument; replies with an error and returns false if invalid.
bool requireExistingCode(String& name) {
  name = server.arg("name");
  String error = sig::checkFileName(name.c_str()).c_str();
  if (error.isEmpty() && !LittleFS.exists(codesPath(name))) error = "File not found";
  if (!error.isEmpty()) {
    sendResult(false, error);
    return false;
  }
  return true;
}

void handleDelete() {
  touch();
  String name;
  if (!requireExistingCode(name)) return;
  bool ok = codesRemove(name);
  sendResult(ok, ok ? "" : "Cannot delete file");
}

// POST /api/rename?name=<file>&to=<typed name>; ".sub" is added when missing.
void handleRename() {
  touch();
  String name;
  if (!requireExistingCode(name)) return;
  String target = learn::renameTarget(server.arg("to").c_str()).c_str();
  String error = sig::checkFileName(target.c_str()).c_str();
  if (error.isEmpty() && !target.equalsIgnoreCase(name)) {
    for (const String& existing : codesList()) {
      if (existing.equalsIgnoreCase(target)) error = "Name already used";
    }
  }
  if (error.isEmpty() && target != name && !codesRename(name, target)) error = "Cannot rename file";
  Serial.printf("Rename %s -> %s: %s\n", name.c_str(), target.c_str(), error.isEmpty() ? "OK" : error.c_str());
  sendResult(error.isEmpty(), error);
}

void handleSend() {
  touch();
  String name;
  if (!requireExistingCode(name)) return;
  String error = "Sending not available";
  bool ok = sendHandler && sendHandler(name, error);
  sendResult(ok, ok ? "" : error);
  touch();
}

// GET /api/sounds: which cues come from the sounds file, and how long each lasts.
void handleSounds() {
  touch();
  const SoundsFile& sounds = soundsActive();
  String body = String("{\"file\":") + (soundsFilePresent() ? "true" : "false") +
                ",\"fit\":" + (sounds.fit ? "true" : "false") + ",\"cues\":[";
  for (int i = 0; i < kCueCount; ++i) {
    Cue cue = static_cast<Cue>(i);
    if (i > 0) body += ",";
    body += String("{\"name\":\"") + cueName(cue) + "\",\"custom\":" + (sounds.isCustom(cue) ? "true" : "false") +
            ",\"ms\":" + String(static_cast<unsigned>(notesDurationMs(sounds.notes(cue)))) + "}";
  }
  body += "]}";
  server.send(200, "application/json", body);
}

void handleSoundsFile() {
  touch();
  File file = soundsFilePresent() ? LittleFS.open(SOUNDS_PATH, FILE_READ) : File();
  if (!file) {
    server.send(404, "application/json", "{\"ok\":false,\"error\":\"No sounds file\"}");
    return;
  }
  server.sendHeader("Content-Disposition", "attachment; filename=\"sounds.txt\"");
  server.streamFile(file, "text/plain");
  file.close();
}

void discardSoundsUpload() {
  if (soundsUploadFile) soundsUploadFile.close();
  LittleFS.remove(kSoundsTempPath);
}

// The new file replaces SOUNDS_PATH only once it parses; otherwise the old one stays.
void handleSoundsUploadChunk() {
  touch();
  HTTPUpload& upload = server.upload();
  switch (upload.status) {
    case UPLOAD_FILE_START:
      soundsUploadStarted = true;
      soundsUploadError = "";
      soundsUploadSize = 0;
      soundsUploadFile = LittleFS.open(kSoundsTempPath, FILE_WRITE);
      if (!soundsUploadFile) soundsUploadError = "Cannot write file";
      break;
    case UPLOAD_FILE_WRITE:
      if (!soundsUploadError.isEmpty()) break;
      soundsUploadSize += upload.currentSize;
      if (soundsUploadSize > MAX_SOUNDS_BYTES) {
        soundsUploadError = "File too large";
        discardSoundsUpload();
        break;
      }
      if (soundsUploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
        soundsUploadError = "Storage full";
        discardSoundsUpload();
      }
      break;
    case UPLOAD_FILE_END: {
      if (!soundsUploadError.isEmpty()) break;
      soundsUploadFile.close();
      std::string text;
      if (!fsReadText(kSoundsTempPath, text)) {
        soundsUploadError = "Cannot read file";
      } else {
        SoundsParse parsed = parseSoundsFile(text);
        if (!parsed.ok) soundsUploadError = parsed.error.c_str();
      }
      if (!soundsUploadError.isEmpty()) {
        discardSoundsUpload();
        break;
      }
      LittleFS.remove(SOUNDS_PATH);
      if (!LittleFS.rename(kSoundsTempPath, SOUNDS_PATH)) {
        soundsUploadError = "Cannot save file";
        discardSoundsUpload();
      }
      break;
    }
    case UPLOAD_FILE_ABORTED:
      soundsUploadError = "Upload aborted";
      discardSoundsUpload();
      break;
  }
}

void handleSoundsUploadDone() {
  touch();
  if (!soundsUploadStarted && soundsUploadError.isEmpty()) soundsUploadError = "No file";
  bool ok = soundsUploadError.isEmpty();
  if (ok) soundsLoad();
  Serial.printf("Sounds upload: %s\n", ok ? "OK" : soundsUploadError.c_str());
  sendResult(ok, soundsUploadError);
  soundsUploadStarted = false;
  soundsUploadError = "";
}

void handleSoundsDelete() {
  touch();
  bool ok = !soundsFilePresent() || LittleFS.remove(SOUNDS_PATH);
  soundsLoad();
  sendResult(ok, ok ? "" : "Cannot delete file");
}

// POST /api/sounds/play?cue=<name>: plays the cue on the device, replies when it ends.
void handleSoundsPlay() {
  touch();
  Cue cue;
  if (!cueFromName(server.arg("cue").c_str(), cue)) {
    sendResult(false, "Unknown cue");
    return;
  }
  soundPlay(cue);
  touch();
  sendResult(true, "");
}

void registerRoutes() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/files", HTTP_GET, handleFiles);
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadChunk);
  server.on("/api/delete", HTTP_POST, handleDelete);
  server.on("/api/rename", HTTP_POST, handleRename);
  server.on("/api/send", HTTP_POST, handleSend);
  server.on("/api/sounds", HTTP_GET, handleSounds);
  server.on("/api/sounds/file", HTTP_GET, handleSoundsFile);
  server.on("/api/sounds/upload", HTTP_POST, handleSoundsUploadDone, handleSoundsUploadChunk);
  server.on("/api/sounds/delete", HTTP_POST, handleSoundsDelete);
  server.on("/api/sounds/play", HTTP_POST, handleSoundsPlay);
  for (const char* probe : kCaptiveProbes) server.on(probe, redirectToPortal);
  server.onNotFound(redirectToPortal);
  routesRegistered = true;
}

}  // namespace

void portalStart() {
  if (running) return;
  WiFi.mode(WIFI_AP);
  password = loadOrCreatePassword();  // after Wi-Fi is on: esp_random() is truly random only then
  String mac = WiFi.softAPmacAddress();
  mac.replace(":", "");
  mac.toUpperCase();
  ssid = "RF-Remote-" + mac.substring(mac.length() - 4);
  WiFi.softAP(ssid.c_str(), password.c_str());
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  if (!routesRegistered) registerRoutes();
  server.begin();
  running = true;
  touch();
  Serial.printf("AP %s started at %s\n", ssid.c_str(), WiFi.softAPIP().toString().c_str());
}

void portalStop() {
  if (!running) return;
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  running = false;
  Serial.println("AP stopped");
}

void portalLoop() {
  if (!running) return;
  dns.processNextRequest();
  server.handleClient();
}

uint32_t portalLastActivityMs() { return lastActivity; }

int portalClientCount() { return running ? WiFi.softAPgetStationNum() : 0; }

String portalSsid() { return ssid; }

String portalPassword() { return password; }

String portalUrl() { return "http://" + WiFi.softAPIP().toString() + "/"; }

void portalSetSendHandler(std::function<bool(const String& name, String& error)> fn) { sendHandler = std::move(fn); }
