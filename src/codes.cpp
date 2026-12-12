#include "codes.h"

#include <LittleFS.h>
#include <Preferences.h>

#include <algorithm>

#include "config.h"
#include "input/menu_model.h"

namespace {

std::vector<std::pair<String, String>> renames;  // (from, to), in order


constexpr const char* kPrefsNamespace = "rfremote";
constexpr const char* kLastSentKey = "last";

bool isCodeFile(const String& name) {
  if (name.length() < 5 || name.startsWith(".")) return false;
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".sub");
}

}  // namespace

bool codesBegin() {
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed");
    return false;
  }
  if (!LittleFS.exists(CODES_DIR)) LittleFS.mkdir(CODES_DIR);
  return true;
}

std::vector<String> codesList() {
  std::vector<String> names;
  File dir = LittleFS.open(CODES_DIR);
  if (!dir || !dir.isDirectory()) return names;
  for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    String name = entry.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    if (!entry.isDirectory() && isCodeFile(name)) names.push_back(name);
  }
  std::sort(names.begin(), names.end(),
            [](const String& a, const String& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
  return names;
}

bool codesRead(const String& name, std::string& out) { return fsReadText(codesPath(name), out); }

bool fsReadText(const String& path, std::string& out) {
  File file = LittleFS.open(path, FILE_READ);
  if (!file || file.isDirectory()) return false;
  size_t size = file.size();
  out.assign(size, '\0');
  size_t read = size == 0 ? 0 : file.read(reinterpret_cast<uint8_t*>(&out[0]), size);
  file.close();
  return read == size;
}

bool codesWrite(const String& name, const std::string& text) {
  File file = LittleFS.open(codesPath(name), FILE_WRITE);
  if (!file) return false;
  size_t written = file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size());
  file.close();
  if (written == text.size()) return true;
  LittleFS.remove(codesPath(name));
  return false;
}

bool codesRemove(const String& name) { return LittleFS.remove(codesPath(name)); }

bool codesRename(const String& from, const String& to) {
  if (!LittleFS.rename(codesPath(from), codesPath(to))) return false;
  if (codesLastSent() == from) codesSetLastSent(to);  // keep the gate selected at power-on
  renames.emplace_back(from, to);
  return true;
}

String codesRenamedName(const String& name) { return followRenames(name, renames); }

void codesForgetRenames() { renames.clear(); }

String codesPath(const String& name) { return String(CODES_DIR) + "/" + name; }

String codesDisplayName(const String& file_name) {
  return isCodeFile(file_name) ? file_name.substring(0, file_name.length() - 4) : file_name;
}

String codesLastSent() {
  Preferences prefs;
  prefs.begin(kPrefsNamespace, true);
  String value = prefs.getString(kLastSentKey, "");
  prefs.end();
  return value;
}

void codesSetLastSent(const String& name) {
  Preferences prefs;
  prefs.begin(kPrefsNamespace, false);
  if (prefs.getString(kLastSentKey, "") != name) prefs.putString(kLastSentKey, name);
  prefs.end();
}
