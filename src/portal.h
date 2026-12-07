// Wi-Fi setup mode: soft AP, captive DNS and the web file manager.
#pragma once

#include <Arduino.h>

#include <functional>

void portalStart();                 // AP + DNS + routes
void portalStop();                  // server/DNS stop, AP off, Wi-Fi off
void portalLoop();                  // serve DNS and HTTP; call every loop
uint32_t portalLastActivityMs();    // last page/API request (captive probes excluded)
int portalClientCount();
String portalSsid();
String portalPassword();
String portalUrl();                 // "http://192.168.4.1/"

// Called by POST /api/send; returns false with `error` set on failure.
void portalSetSendHandler(std::function<bool(const String& name, String& error)> fn);
