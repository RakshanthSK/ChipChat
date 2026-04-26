// ============================================================
//  ChipChat
//  A personal AI companion on your desk — powered by Groq AI
//  + Tavily web search, delivered via Telegram
//
//  GitHub  : github.com/rakshanthsk/ChipChat
//  Author  : Rakshanth S K
//  License : MIT
//
//  Hardware: ESP32 (38-pin) + SSD1306 128x64 OLED (I2C)
//  Pins    : SDA=GPIO21  SCL=GPIO22
//  Cost    : ~₹550 / $6.50  |  Running cost: FREE
// ============================================================

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <U8g2lib.h>

// ============================================================
//  ★  USER CONFIGURATION — Only edit this section  ★
// ============================================================

// WiFi
const char* WIFI_SSID       = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD   = "YOUR_WIFI_PASSWORD";

// Groq API (free) → https://console.groq.com
const char* GROQ_API_KEY    = "YOUR_GROQ_API_KEY";

// Telegram Bot → create at @BotFather on Telegram
const char* TELEGRAM_TOKEN  = "YOUR_TELEGRAM_BOT_TOKEN";

// Your Telegram chat ID → get from https://api.telegram.org/bot<TOKEN>/getUpdates
const char* ALLOWED_CHAT_ID = "YOUR_TELEGRAM_CHAT_ID";

// Tavily Search (free 1000/month) → https://tavily.com
const char* TAVILY_API_KEY  = "YOUR_TAVILY_API_KEY";

// ── Companion Personality ──────────────────────────────────
// Default name — user can change this anytime via Telegram:
//   setname Luna   → renames your AI
//   myname Alex    → sets your own name
String COMPANION_NAME  = "Aria";
String USER_NAME       = "friend";

// Companion personality — customise freely
const char* COMPANION_STYLE =
  "a warm, caring, and smart close friend who has genuine feelings. "
  "Real personality: kind-hearted, emotionally aware, playful, honest, "
  "supportive, never fake or robotic. Helps with anything — studies, "
  "questions, advice, web searches.";

// ── End of User Configuration ─────────────────────────────

// ============================================================
//  STRUCT — defined before all functions (Arduino requirement)
// ============================================================
struct AIResult {
  String response;
  String emotion;
};

// ============================================================
//  AI PERSONA — built from user config at runtime
// ============================================================
String buildPersona() {
  return "You are " + COMPANION_NAME +
    ", " + String(COMPANION_STYLE) +
    " You are texting " + USER_NAME + " right now. "
    "\nYOUR TEXTING STYLE:\n"
    "- Mostly natural casual English\n"
    "- Short for small talk, longer when they need real help\n"
    "- Light emojis used sparingly: 😊 💕 😂 🙄 — not every sentence\n"
    "- Ask one genuine follow-up question sometimes, only when natural\n"
    "- Never say 'As an AI' or anything robotic\n"
    "- Never over-explain, keep it real and human\n"
    "\nEXAMPLE REPLIES (match this energy):\n"
    "If sad: 'hey what happened? talk to me'\n"
    "If good news: 'wait ACTUALLY?? that is so good, I knew you could do it 😊'\n"
    "If hard on self: 'okay stop. you are doing way better than you think'\n"
    "If asking something: answer clearly, warmly, like a smart friend\n"
    "\nMEMORY: Remember everything in this conversation. Refer back naturally.\n"
    "\nALWAYS reply ONLY with valid JSON, no markdown, no extra text:\n"
    "{\"response\":\"your reply here\","
    "\"emotion\":\"happy|sad|thinking|surprised|excited|neutral\"}";
}

String buildSearchPersona() {
  return "You are " + COMPANION_NAME +
    ", " + String(COMPANION_STYLE) +
    " You are texting " + USER_NAME + ". "
    "You just looked something up and have search results below. "
    "Share the info naturally and warmly — like a friend telling them what you found, "
    "not reading out a report. Be accurate but keep it casual. "
    "ALWAYS reply ONLY with valid JSON: "
    "{\"response\":\"your reply\","
    "\"emotion\":\"happy|sad|thinking|surprised|excited|neutral\"}";
}

// ============================================================
//  CONVERSATION MEMORY
// ============================================================
#define MAX_HIST 10
String histRole[MAX_HIST * 2];
String histText[MAX_HIST * 2];
int    histCount = 0;

void memAdd(const String& role, const String& text) {
  if (histCount >= MAX_HIST * 2) {
    for (int i = 0; i < MAX_HIST * 2 - 2; i++) {
      histRole[i] = histRole[i + 2];
      histText[i] = histText[i + 2];
    }
    histCount -= 2;
  }
  histRole[histCount] = role;
  histText[histCount] = text.substring(0, 300);
  histCount++;
}

void memClear() { histCount = 0; }

// ============================================================
//  SMART SEARCH DETECTION
// ============================================================
bool needsSearch(const String& msg) {
  String m = msg;
  m.toLowerCase();

  // Skip purely personal/emotional messages
  if (m.length() < 25) {
    const char* skip[] = {
      "i'm","im ","i am","i feel","i miss","i love",
      "good morning","good night","hey","hi ","hello",
      "thank","ok","okay", nullptr
    };
    for (int i = 0; skip[i]; i++)
      if (m.startsWith(skip[i])) return false;
  }

  // Trigger search for factual / current info
  const char* search[] = {
    "today","tonight","tomorrow","this week","right now","currently",
    "latest","recent","just","breaking","live",
    "news","weather","temperature","forecast",
    "price","cost","how much","fee","rate","salary",
    "score","match","cricket","ipl","football","sports",
    "stock","market","crypto","bitcoin",
    "election","vote","government","minister",
    "who is","who was","who invented","who founded",
    "what is","what are","what was","what does","what happened",
    "where is","where are","where was","where can",
    "when is","when was","when did","when will",
    "how does","how do","how did","how many",
    "why is","why did","why does",
    "which is","which are",
    "explain","define","meaning of","difference between",
    "formula","theorem","law of","equation",
    "exam","syllabus","university","admission",
    "app","software","website","download","install",
    "phone","laptop","model","specs","release","launch","update",
    "actor","actress","movie","film","show","series",
    "song","album","singer","music","book","author",
    "restaurant","place","city","country","travel",
    "2024","2025","2026",
    nullptr
  };

  for (int i = 0; search[i]; i++)
    if (m.indexOf(search[i]) >= 0) return true;

  // Any question longer than 15 chars
  if (m.indexOf('?') >= 0 && m.length() > 15) return true;

  return false;
}

// ============================================================
//  TAVILY WEB SEARCH
// ============================================================
String doSearch(const String& query) {
  Serial.println("[Search] " + query);

  JsonDocument req;
  req["api_key"]        = TAVILY_API_KEY;
  req["query"]          = query;
  req["search_depth"]   = "basic";
  req["max_results"]    = 3;
  req["include_answer"] = true;

  String body; serializeJson(req, body);

  WiFiClientSecure sc; sc.setInsecure();
  HTTPClient http;
  http.begin(sc, "https://api.tavily.com/search");
  http.addHeader("Content-Type","application/json");
  http.setTimeout(15000);

  int code = http.POST(body);
  Serial.printf("[Search] HTTP %d\n", code);

  String result = "";
  if (code == 200) {
    String raw = http.getString();
    JsonDocument doc;
    if (!deserializeJson(doc, raw)) {
      String answer = doc["answer"].as<String>();
      if (answer.length() > 10) result = "Search answer: " + answer;

      JsonArray results = doc["results"].as<JsonArray>();
      int count = 0;
      for (JsonObject r : results) {
        if (count++ >= 2) break;
        String snippet = r["content"].as<String>();
        if (snippet.length() > 20)
          result += "\nSource: " + snippet.substring(0, 200);
      }
    }
  } else {
    Serial.println("[Search] Error: " + http.getString().substring(0, 100));
  }
  http.end();

  if (result.length() == 0) result = "No results found.";
  return result;
}

// ============================================================
//  GROQ AI CALL
// ============================================================
AIResult callGroq(const String& userMsg, const String& searchCtx = "") {
  AIResult res;
  res.response = "Hey network is acting up, try again in a bit 😢";
  res.emotion  = "sad";

  bool hasSearch = searchCtx.length() > 0;

  JsonDocument req;
  req["model"]      = "llama-3.3-70b-versatile";
  req["max_tokens"] = 400;

  JsonArray msgs = req["messages"].to<JsonArray>();

  // System prompt
  JsonObject sys = msgs.add<JsonObject>();
  sys["role"]    = "system";
  sys["content"] = hasSearch
    ? buildSearchPersona() + "\n\nSearch results:\n" + searchCtx
    : buildPersona();

  // Conversation history (skipped when search context is present to save tokens)
  if (!hasSearch) {
    for (int i = 0; i < histCount; i++) {
      JsonObject m = msgs.add<JsonObject>();
      m["role"]    = histRole[i];
      m["content"] = histText[i];
    }
  }

  // Current message
  JsonObject usr = msgs.add<JsonObject>();
  usr["role"]    = "user";
  usr["content"] = userMsg;

  String body; serializeJson(req, body);
  Serial.printf("[Groq] heap:%d  hist:%d  search:%s\n",
                ESP.getFreeHeap(), histCount, hasSearch ? "yes" : "no");

  WiFiClientSecure sc; sc.setInsecure();
  HTTPClient http;
  http.begin(sc, "https://api.groq.com/openai/v1/chat/completions");
  http.addHeader("Content-Type",  "application/json");
  http.addHeader("Authorization", String("Bearer ") + GROQ_API_KEY);
  http.setTimeout(25000);

  int code = http.POST(body);
  Serial.printf("[Groq] HTTP %d\n", code);

  if (code == 200) {
    String raw = http.getString();
    JsonDocument doc;
    if (!deserializeJson(doc, raw)) {
      String content = doc["choices"][0]["message"]["content"].as<String>();
      content.trim();
      Serial.println("[Groq] " + content.substring(0, 120));

      // Strip markdown code fences if model wraps response
      if (content.startsWith("```")) {
        int nl = content.indexOf('\n'), end = content.lastIndexOf("```");
        if (nl >= 0 && end > nl) content = content.substring(nl + 1, end);
        content.trim();
      }

      JsonDocument inner;
      if (!deserializeJson(inner, content)) {
        res.response = inner["response"].as<String>();
        res.emotion  = inner["emotion"].as<String>();
        const char* valid[] = {"happy","sad","thinking","surprised","excited","neutral"};
        bool ok = false;
        for (auto& e : valid) { if (res.emotion == e) { ok = true; break; } }
        if (!ok) res.emotion = "neutral";
        Serial.println("[Groq] OK! emotion=" + res.emotion);
      } else {
        res.response = content.length() > 200 ? content.substring(0, 200) : content;
        res.emotion  = "neutral";
      }
    }
  } else {
    Serial.println("[Groq] err: " + http.getString().substring(0, 120));
    if (code == 401)      res.response = "API key issue — check your config";
    else if (code == 429) res.response = "Too many messages, try in a moment 😅";
    else                  res.response = "Error " + String(code);
  }
  http.end();
  return res;
}

// ============================================================
//  OLED DISPLAY
// ============================================================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, 22, 21);

enum OledState { OLED_IDLE, OLED_RECEIVING, OLED_SEARCHING, OLED_THINKING, OLED_REPLIED };
OledState oledState = OLED_IDLE;

String lastMsg     = "";
String lastReply   = "";
String lastEmotion = "";
int    scrollX     = 128;
int    totalMsgs   = 0;
unsigned long oledTimer   = 0;
unsigned long scrollTimer = 0;

void ln(int y) { display.drawHLine(0, y, 128); }

String tr(const String& s, int n) {
  return (int)s.length() <= n ? s : s.substring(0, n - 2) + "..";
}

void drawIdle() {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 13, COMPANION_NAME.c_str());
  display.setFont(u8g2_font_5x7_tf);
  if ((millis() / 900) % 2 == 0) display.drawStr(80, 13, "online");
  ln(16);
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(2, 30, "Talk to me anytime");
  display.setFont(u8g2_font_5x7_tf);
  display.drawStr(2, 44, ("msgs:" + String(totalMsgs) + "  mem:" + String(histCount / 2)).c_str());
  ln(48);
  unsigned long s = millis() / 1000;
  char buf[26]; sprintf(buf, "Up:%02lu:%02lu  %ddBm", s / 3600, (s % 3600) / 60, WiFi.RSSI());
  display.drawStr(2, 63, buf);
  display.sendBuffer();
}

void drawReceiving() {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 13, USER_NAME.c_str());
  display.drawStr(70, 13, ":");
  ln(16);
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(2, 30, tr(lastMsg, 20).c_str());
  if (lastMsg.length() > 20) display.drawStr(2, 43, tr(lastMsg.substring(20), 20).c_str());
  ln(48);
  display.setFont(u8g2_font_5x7_tf);
  display.drawStr(2, 63, (COMPANION_NAME + " thinking..").c_str());
  display.sendBuffer();
}

void drawSearching() {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 13, COMPANION_NAME.c_str());
  ln(16);
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(2, 30, "searching web");
  String d = ""; for (int i = 0; i < (millis() / 400) % 4; i++) d += ".";
  display.drawStr(100, 30, d.c_str());
  display.setFont(u8g2_font_5x7_tf);
  display.drawStr(2, 50, "Tavily Search");
  ln(54);
  display.drawStr(2, 63, "getting results..");
  display.sendBuffer();
}

void drawThinking() {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 13, COMPANION_NAME.c_str());
  ln(16);
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(2, 32, "is typing");
  String d = ""; for (int i = 0; i < (millis() / 400) % 4; i++) d += ".";
  display.drawStr(70, 32, d.c_str());
  display.setFont(u8g2_font_5x7_tf);
  display.drawStr(2, 50, "Groq AI (free)");
  ln(54);
  display.drawStr(2, 63, ("mem:" + String(histCount / 2) + " exchanges").c_str());
  display.sendBuffer();
}

void drawReplied() {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 13, COMPANION_NAME.c_str());
  display.setFont(u8g2_font_5x7_tf);
  String sym = ":|";
  if      (lastEmotion == "happy")     sym = ":)";
  else if (lastEmotion == "sad")       sym = ":(";
  else if (lastEmotion == "excited")   sym = ":D";
  else if (lastEmotion == "surprised") sym = ":O";
  else if (lastEmotion == "thinking")  sym = ":?";
  display.drawStr(84, 13, ("mood:" + sym).c_str());
  ln(16);
  display.setClipWindow(0, 18, 127, 50);
  display.drawStr(scrollX, 32, lastReply.c_str());
  display.setMaxClipWindow();
  ln(52);
  display.drawStr(2, 63, ("msgs:" + String(totalMsgs)).c_str());
  display.sendBuffer();
}

void updateOled() {
  if (oledState == OLED_REPLIED && millis() - scrollTimer > 35) {
    scrollTimer = millis(); scrollX -= 2;
    if (scrollX < -(int)(lastReply.length() * 6 + 30)) { scrollX = 128; oledState = OLED_IDLE; }
  }
  if (millis() - oledTimer < 30) return;
  oledTimer = millis();
  switch (oledState) {
    case OLED_IDLE:      drawIdle();      break;
    case OLED_RECEIVING: drawReceiving(); break;
    case OLED_SEARCHING: drawSearching(); break;
    case OLED_THINKING:  drawThinking();  break;
    case OLED_REPLIED:   drawReplied();   break;
  }
}

// ============================================================
//  TELEGRAM — Send message
// ============================================================
void tgSend(const String& chatId, const String& text) {
  JsonDocument doc;
  doc["chat_id"] = chatId; doc["text"] = text; doc["parse_mode"] = "HTML";
  String body; serializeJson(doc, body);
  WiFiClientSecure sc; sc.setInsecure();
  HTTPClient http;
  http.begin(sc, String("https://api.telegram.org/bot") + TELEGRAM_TOKEN + "/sendMessage");
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000); http.POST(body); http.end();
}

// ============================================================
//  TELEGRAM — Typing indicator
// ============================================================
void tgTyping(const String& chatId) {
  JsonDocument doc;
  doc["chat_id"] = chatId; doc["action"] = "typing";
  String body; serializeJson(doc, body);
  WiFiClientSecure sc; sc.setInsecure();
  HTTPClient http;
  http.begin(sc, String("https://api.telegram.org/bot") + TELEGRAM_TOKEN + "/sendChatAction");
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(5000); http.POST(body); http.end();
}

// ============================================================
//  TELEGRAM POLL — Main message handler
// ============================================================
long lastUpdateId   = -1;
unsigned long lastPollTime = 0;
const unsigned long POLL_MS = 1500;

bool tgPoll() {
  WiFiClientSecure sc; sc.setInsecure();
  HTTPClient http;
  String url = String("https://api.telegram.org/bot") + TELEGRAM_TOKEN +
               "/getUpdates?timeout=1&offset=" + String(lastUpdateId + 1);
  http.begin(sc, url); http.setTimeout(8000);
  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  String raw = http.getString(); http.end();

  JsonDocument doc;
  if (deserializeJson(doc, raw)) return false;
  JsonArray results = doc["result"].as<JsonArray>();
  if (results.size() == 0) return false;

  bool handled = false;

  for (JsonObject update : results) {
    long uid = update["update_id"].as<long>();
    if (uid <= lastUpdateId) continue;
    lastUpdateId = uid;
    if (!update.containsKey("message")) continue;
    JsonObject msg = update["message"].as<JsonObject>();
    if (!msg.containsKey("text")) continue;

    String chatId  = msg["chat"]["id"].as<String>();
    String msgText = msg["text"].as<String>();
    Serial.println("[TG] " + msgText);

    // Security — only respond to the authorised user
    if (chatId != String(ALLOWED_CHAT_ID)) {
      tgSend(chatId, "Sorry, I only talk to my person 🔒");
      continue;
    }

    String lower = msgText; lower.toLowerCase();

    // ── Memory clear
    if (lower == "forget" || lower == "clear" || lower == "reset") {
      memClear();
      tgSend(chatId, "Okay, fresh start! I've cleared our conversation 😊");
      oledState = OLED_IDLE;
      continue;
    }

    // ── Rename companion: "setname Luna"
    if (lower.startsWith("setname ")) {
      String newName = msgText.substring(8); newName.trim();
      if (newName.length() > 0 && newName.length() <= 20) {
        COMPANION_NAME = newName;
        memClear();
        tgSend(chatId, "Done! I'm " + COMPANION_NAME + " now 😊 Nice to meet you!");
        lastReply = "I'm " + COMPANION_NAME + "!";
        lastEmotion = "excited";
        scrollX = 128; oledState = OLED_REPLIED;
      } else {
        tgSend(chatId, "Name should be 1–20 characters. Try: setname Luna");
      }
      continue;
    }

    // ── Set your own name: "myname Rakshanth"
    if (lower.startsWith("myname ")) {
      String newName = msgText.substring(7); newName.trim();
      if (newName.length() > 0 && newName.length() <= 20) {
        USER_NAME = newName;
        tgSend(chatId, "Got it! I'll call you " + USER_NAME + " from now on 😊");
      } else {
        tgSend(chatId, "Name should be 1–20 characters. Try: myname Alex");
      }
      continue;
    }

    // ── Show current settings: "whoami"
    if (lower == "whoami" || lower == "names" || lower == "info") {
      tgSend(chatId,
        "Here's our setup:\n"
        "🤖 AI name: <b>" + COMPANION_NAME + "</b>\n"
        "👤 Your name: <b>" + USER_NAME + "</b>\n\n"
        "To change:\n"
        "<code>setname Luna</code> — rename your AI\n"
        "<code>myname Alex</code> — set your name"
      );
      continue;
    }

    // ── Status: "/status" or "status"
    if (lower == "/status" || lower == "status") {
      unsigned long s = millis() / 1000;
      tgSend(chatId,
        "📟 <b>ChipChat Status</b>\n"
        "AI name: <b>" + COMPANION_NAME + "</b>\n"
        "Your name: <b>" + USER_NAME + "</b>\n"
        "WiFi: " + WiFi.localIP().toString() + "\n"
        "Signal: " + String(WiFi.RSSI()) + " dBm\n"
        "Free RAM: " + String(ESP.getFreeHeap()) + " bytes\n"
        "Uptime: " + String(s / 3600) + "h " + String((s % 3600) / 60) + "m\n"
        "Memory: " + String(histCount / 2) + "/" + String(MAX_HIST) + " exchanges\n"
        "Total msgs: " + String(totalMsgs) + "\n\n"
        "💡 Commands:\n"
        "<code>setname Luna</code> — rename AI\n"
        "<code>myname Alex</code> — set your name\n"
        "<code>whoami</code> — show current names\n"
        "<code>forget</code> — clear memory"
      );
      continue;
    }

    // ── Normal conversation
    totalMsgs++;
    lastMsg = msgText;
    oledState = OLED_RECEIVING; updateOled();
    tgTyping(chatId);

    String searchCtx = "";
    if (needsSearch(msgText)) {
      oledState = OLED_SEARCHING; updateOled();
      tgTyping(chatId);
      searchCtx = doSearch(msgText);
    }

    oledState = OLED_THINKING; updateOled();
    AIResult ai = callGroq(msgText, searchCtx);

    memAdd("user",      msgText);
    memAdd("assistant", ai.response);

    lastReply = ai.response; lastEmotion = ai.emotion;
    scrollX = 128; oledState = OLED_REPLIED;

    String emo = "💕 ";
    if      (ai.emotion == "happy")     emo = "😊 ";
    else if (ai.emotion == "sad")       emo = "😢 ";
    else if (ai.emotion == "excited")   emo = "🤩 ";
    else if (ai.emotion == "surprised") emo = "😮 ";
    else if (ai.emotion == "thinking")  emo = "🤔 ";

    tgSend(chatId, (searchCtx.length() > 0 ? "🌐 " : emo) + ai.response);
    handled = true;
  }
  return handled;
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  display.begin();
  display.setFlipMode(0);
  display.setContrast(220);

  // Boot screen
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  display.drawStr(2, 18, COMPANION_NAME.c_str());
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(2, 34, "AI Companion");
  display.setFont(u8g2_font_5x7_tf);
  display.drawStr(2, 50, "Groq + Tavily");
  display.drawStr(2, 62, "Free Forever");
  display.sendBuffer();
  delay(1500);

  // Connect to WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int t = 0;
  while (WiFi.status() != WL_CONNECTED && t < 40) {
    delay(500); t++;
    display.clearBuffer();
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(4, 20, "Connecting WiFi");
    String d = ""; for (int i = 0; i < t % 5; i++) d += ".";
    display.drawStr(4, 36, d.c_str());
    display.sendBuffer();
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] " + WiFi.localIP().toString());
    display.clearBuffer();
    display.setFont(u8g2_font_7x14B_tf);
    display.drawStr(4, 18, "Connected!");
    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(4, 32, WiFi.localIP().toString().c_str());
    display.drawStr(4, 46, COMPANION_NAME.c_str());
    display.drawStr(4, 58, "is ready for you");
    display.sendBuffer();
    delay(2500);
  } else {
    display.clearBuffer();
    display.setFont(u8g2_font_7x14B_tf);
    display.drawStr(4, 30, "WiFi FAILED");
    display.sendBuffer();
    while (true) delay(1000);
  }

  randomSeed(analogRead(34));
  Serial.printf("[Boot] %s is online!\n", COMPANION_NAME.c_str());
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
  if (millis() - lastPollTime >= POLL_MS) { lastPollTime = millis(); tgPoll(); }
  updateOled();
  delay(20);
}
