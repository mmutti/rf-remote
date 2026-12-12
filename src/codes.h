// Gate code files on LittleFS (/codes/*.sub) and the last-sent selection in NVS.
#pragma once

#include <Arduino.h>

#include <string>
#include <vector>

bool codesBegin();                                  // mount LittleFS (format on failure), create CODES_DIR
std::vector<String> codesList();                    // file names incl. ".sub", case-insensitive sort
bool codesRead(const String& name, std::string& out);
bool fsReadText(const String& path, std::string& out);  // any LittleFS file, whole
bool codesWrite(const String& name, const std::string& text);  // creates or replaces
bool codesRemove(const String& name);
bool codesRename(const String& from, const String& to);
String codesRenamedName(const String& name);        // `name` after the renames since codesForgetRenames()
void codesForgetRenames();
String codesPath(const String& name);               // CODES_DIR + "/" + name
String codesDisplayName(const String& file_name);   // strip ".sub"
String codesLastSent();
void codesSetLastSent(const String& name);
