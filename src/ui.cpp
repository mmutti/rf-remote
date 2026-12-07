#include "ui.h"

#include <M5Unified.h>

#include "config.h"

namespace {

constexpr int kWidth = 135;
constexpr int kHeight = 240;

constexpr uint16_t kGrey = 0x7BEF;
constexpr uint16_t kDim = 0x4208;
constexpr uint16_t kHighlight = 0x001F;
constexpr uint16_t kRowText = 0xBDF7;

constexpr int kRowTop = 28;
constexpr int kRowPitch = 20;
constexpr int kNameX = 18;
constexpr int kFooterTop = kRowTop + UI_VISIBLE_ROWS * kRowPitch + 2;  // separator line

M5Canvas canvas(&M5.Display);

// Shortens `text` with ".." until it fits in `max_width` pixels.
String fitText(const String& text, int max_width) {
  if (canvas.textWidth(text) <= max_width) return text;
  String cut = text;
  while (cut.length() > 0 && canvas.textWidth(cut + "..") > max_width) cut.remove(cut.length() - 1);
  return cut + "..";
}

// Splits `text` into lines no wider than `max_width` pixels.
std::vector<String> wrapText(const String& text, int max_width) {
  std::vector<String> lines;
  String line;
  int start = 0;
  while (start <= static_cast<int>(text.length())) {
    int space = text.indexOf(' ', start);
    if (space < 0) space = text.length();
    String word = text.substring(start, space);
    start = space + 1;
    if (word.isEmpty()) continue;
    String candidate = line.isEmpty() ? word : line + " " + word;
    if (canvas.textWidth(candidate) <= max_width || line.isEmpty()) {
      line = canvas.textWidth(candidate) <= max_width ? candidate : fitText(candidate, max_width);
    } else {
      lines.push_back(line);
      line = fitText(word, max_width);
    }
  }
  if (!line.isEmpty()) lines.push_back(line);
  return lines;
}

void drawHeader(const char* title, int battery_pct, bool battery_low) {
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(top_left);
  canvas.setTextColor(TFT_CYAN);
  canvas.drawString(title, 5, 4);
  if (battery_pct >= 0) {
    canvas.setTextDatum(top_right);
    canvas.setTextColor(battery_low ? TFT_RED : TFT_WHITE);
    canvas.drawString(String(battery_pct) + "%", kWidth - 4, 4);
    canvas.setTextDatum(top_left);
  }
  canvas.drawFastHLine(5, 23, kWidth - 10, kGrey);
}

void drawBar(int x, int y, int w, int h, float fraction, uint16_t color) {
  if (fraction < 0) fraction = 0;
  if (fraction > 1) fraction = 1;
  canvas.drawRect(x, y, w, h, kGrey);
  int fill = static_cast<int>((w - 2) * fraction);
  if (fill > 0) canvas.fillRect(x + 1, y + 1, fill, h - 2, color);
}

}  // namespace

void uiBegin() {
  M5.Display.setRotation(0);
  M5.Display.setBrightness(80);
  canvas.setColorDepth(16);
  canvas.createSprite(kWidth, kHeight);
}

void uiDrawRemote(const std::vector<String>& names, const MenuModel& menu, uint32_t ms_left, uint32_t hold_b_ms,
                  int battery_pct, bool battery_low) {
  canvas.fillSprite(TFT_BLACK);
  drawHeader("RF REMOTE", battery_pct, battery_low);
  canvas.setFont(&fonts::Font2);

  if (menu.count() == 0) {
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("No codes.", 8, 50);
    canvas.setTextColor(kRowText);
    int y = 80;
    for (const String& line : wrapText("Hold B 2 s for Wi-Fi setup.", kWidth - 16)) {
      canvas.drawString(line, 8, y);
      y += 18;
    }
  } else {
    for (int row = 0; row < UI_VISIBLE_ROWS; ++row) {
      int index = menu.scroll() + row;
      if (index >= menu.count()) break;
      int y = kRowTop + row * kRowPitch;
      if (index == menu.selected()) {
        canvas.fillRect(3, y - 1, kWidth - 6, 18, kHighlight);
        canvas.setTextColor(TFT_WHITE);
        canvas.drawString(">", 6, y);
      } else {
        canvas.setTextColor(kRowText);
      }
      canvas.drawString(fitText(names[index], kWidth - kNameX - 10), kNameX, y);
    }
    canvas.setTextColor(TFT_CYAN);
    if (menu.scroll() > 0) canvas.drawString("^", kWidth - 9, kRowTop);
    if (menu.scroll() + UI_VISIBLE_ROWS < menu.count()) {
      canvas.drawString("v", kWidth - 9, kRowTop + (UI_VISIBLE_ROWS - 1) * kRowPitch);
    }
  }

  canvas.drawFastHLine(5, kFooterTop, kWidth - 10, kGrey);
  canvas.setFont(&fonts::Font0);

  if (hold_b_ms > HOLD_HINT_MS) {
    canvas.setTextColor(TFT_CYAN);
    canvas.drawString("Wi-Fi...", 6, kFooterTop + 8);
    drawBar(6, kFooterTop + 22, kWidth - 12, 10, static_cast<float>(hold_b_ms) / LONG_PRESS_MS, TFT_CYAN);
    canvas.pushSprite(0, 0);
    return;
  }

  drawBar(6, kFooterTop + 5, 100, 7, static_cast<float>(ms_left) / REMOTE_IDLE_MS, TFT_DARKGREEN);
  canvas.setTextColor(kGrey);
  canvas.drawString(String((ms_left + 999) / 1000) + "s", 112, kFooterTop + 5);
  canvas.drawString("[PWR/B] Move", 6, kFooterTop + 17);
  canvas.drawString("[A] Send", 6, kFooterTop + 28);
  canvas.setTextColor(kDim);
  canvas.drawString("[hold B] Wi-Fi", 6, kFooterTop + 39);
  canvas.pushSprite(0, 0);
}

void uiDrawLearn(const LearnScreen& screen, uint32_t ms_left, uint32_t hold_b_ms, int battery_pct, bool battery_low) {
  canvas.fillSprite(TFT_BLACK);
  drawHeader("LEARN MODE", battery_pct, battery_low);

  canvas.setTextDatum(top_center);
  canvas.setFont(&fonts::Font4);
  if (canvas.textWidth(screen.title) > kWidth - 8) canvas.setFont(&fonts::Font2);
  canvas.setTextColor(screen.color);
  canvas.drawString(screen.title, kWidth / 2, 36);

  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_WHITE);
  int y = 72;
  int start = 0;
  while (start <= static_cast<int>(screen.body.length())) {
    int newline = screen.body.indexOf('\n', start);
    if (newline < 0) newline = screen.body.length();
    for (const String& line : wrapText(screen.body.substring(start, newline), kWidth - 10)) {
      canvas.drawString(line, kWidth / 2, y);
      y += 18;
    }
    start = newline + 1;
  }
  if (!screen.hint.isEmpty()) {
    canvas.setTextColor(TFT_CYAN);
    canvas.drawString(fitText(screen.hint, kWidth - 6), kWidth / 2, kFooterTop - 22);
  }
  canvas.setTextDatum(top_left);

  canvas.drawFastHLine(5, kFooterTop, kWidth - 10, kGrey);
  canvas.setFont(&fonts::Font0);
  if (hold_b_ms > HOLD_HINT_MS) {
    canvas.setTextColor(TFT_CYAN);
    canvas.drawString("Wi-Fi...", 6, kFooterTop + 8);
    drawBar(6, kFooterTop + 22, kWidth - 12, 10, static_cast<float>(hold_b_ms) / LONG_PRESS_MS, TFT_CYAN);
    canvas.pushSprite(0, 0);
    return;
  }
  drawBar(6, kFooterTop + 5, 92, 7, static_cast<float>(ms_left) / LEARN_IDLE_MS, TFT_DARKGREEN);
  canvas.setTextColor(kGrey);
  canvas.drawString(String((ms_left + 999) / 1000) + "s", 104, kFooterTop + 5);
  canvas.setTextColor(kDim);
  canvas.drawString("[hold B] Wi-Fi", 6, kFooterTop + 28);
  canvas.pushSprite(0, 0);
}

void uiDrawMessage(const char* title, const String& body, uint16_t color) {
  canvas.fillSprite(TFT_BLACK);
  canvas.setFont(&fonts::Font4);
  canvas.setTextDatum(top_center);
  canvas.setTextColor(color);
  canvas.drawString(title, kWidth / 2, 70);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_WHITE);
  int y = 110;
  for (const String& line : wrapText(body, kWidth - 10)) {
    canvas.drawString(line, kWidth / 2, y);
    y += 18;
  }
  canvas.setTextDatum(top_left);
  canvas.pushSprite(0, 0);
}

void uiDrawAp(const String& ssid, const String& pass, const String& url, int clients) {
  canvas.fillSprite(TFT_BLACK);
  drawHeader("WI-FI SETUP", -1, false);

  String qrText = clients == 0 ? "WIFI:T:WPA;S:" + ssid + ";P:" + pass + ";;" : url;
  canvas.qrcode(qrText.c_str(), 5, 28, 125, 1, true);

  // SSID gets a full-width line (it does not fit next to a label in Font2);
  // password and address keep a small label on their left.
  const int labelX = 5;
  const int valueX = 36;
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawString(fitText(ssid, kWidth - 2 * labelX), labelX, 156);
  int valueWidth = kWidth - valueX - 2;
  canvas.drawString(fitText(pass, valueWidth), valueX, 174);
  String host = url;
  host.replace("http://", "");
  if (host.endsWith("/")) host.remove(host.length() - 1);
  canvas.drawString(fitText(host, valueWidth), valueX, 192);

  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(kGrey);
  canvas.drawString("PASS", labelX, 178);
  canvas.drawString("URL", labelX, 196);

  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(clients > 0 ? TFT_GREEN : TFT_CYAN);
  String status = clients == 0 ? "Scan QR to join" : String(clients) + (clients == 1 ? " client" : " clients");
  canvas.drawString(status, labelX, 215);
  canvas.setTextColor(kDim);
  canvas.drawString("[hold B] Exit", labelX, 228);
  canvas.pushSprite(0, 0);
}
