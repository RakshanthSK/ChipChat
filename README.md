# 🤖 ChipChat — AI Companion on ESP32

> A personal AI companion that lives on your desk. Talk to it via Telegram from anywhere — it replies like a real person, searches the web in real time, remembers your conversations, and shows live status on a tiny OLED display.

**Hardware cost: ~₹550 / $6.50 &nbsp;|&nbsp; Running cost: ₹0 forever.**

---

## ✨ Features

| Feature | Details |
|---|---|
| 💬 Natural conversation | Feels like texting a real person, not a chatbot |
| 🧠 Conversation memory | Remembers the last 10 exchanges per session |
| 🌐 Live web search | Auto-searches for news, weather, prices, sports, and more |
| 📟 OLED status display | Shows name, message count, uptime, WiFi signal, and mood |
| 🎭 Fully customisable | Any name, any personality — set in 2 lines of code |
| 💸 Zero running cost | Groq AI + Tavily Search both have generous free tiers |
| 🔒 Private by design | Only responds to your authorised Telegram chat ID |

---

## 🛠️ Hardware

| Component | Details | Approx Cost |
|---|---|---|
| ESP32 Dev Board | 38-pin, ESP32-WROOM-32 | ₹350 / $4 |
| OLED Display | 0.96" SSD1306, 128×64, I2C | ₹120 / $1.50 |
| Breadboard + Wires | Standard | ₹50 / $0.50 |
| USB Cable | Data cable (not charge-only) | ₹30 / $0.50 |

**Total: ~₹550 / ~$6.50**

---

## 🔌 Wiring

```
OLED GND  →  ESP32 GND
OLED VCC  →  ESP32 3.3V
OLED SDA  →  ESP32 GPIO 21
OLED SCL  →  ESP32 GPIO 22
```

---

## 🚀 Setup Guide

### 1. Get Free API Keys

| Service | Sign Up | Free Tier |
|---|---|---|
| **Groq AI** | [console.groq.com](https://console.groq.com) | Unlimited (rate limited) |
| **Tavily Search** | [tavily.com](https://tavily.com) | 1,000 searches/month |
| **Telegram Bot** | Message [@BotFather](https://t.me/BotFather) | Free forever |

### 2. Create Your Telegram Bot

1. Open Telegram → search **@BotFather**
2. Send `/newbot` → follow the steps → copy the **token**
3. Message your new bot once to activate it
4. Open `https://api.telegram.org/bot<YOUR_TOKEN>/getUpdates`
5. Find your **chat ID** in the JSON response

### 3. Install Arduino Libraries

Open Arduino IDE → Library Manager → install:
- `U8g2` by Oliver Kraus
- `ArduinoJson` by Benoit Blanchon

Add ESP32 board support:
- **File → Preferences → Additional Board Manager URLs:**
  ```
  https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
  ```
- **Tools → Board Manager** → search "esp32" → install

### 4. Configure `code.ino`

Edit **only the top section**:

```cpp
// WiFi
const char* WIFI_SSID       = "YourWiFiName";
const char* WIFI_PASSWORD   = "YourWiFiPassword";

// API Keys
const char* GROQ_API_KEY    = "gsk_...";
const char* TAVILY_API_KEY  = "tvly-...";

// Telegram
const char* TELEGRAM_TOKEN  = "123456789:ABCdef...";
const char* ALLOWED_CHAT_ID = "987654321";

// Personalise your companion
String COMPANION_NAME = "Aria";    // ← any name you like
String USER_NAME      = "friend";  // ← your name
```

### 5. Upload

- **Board:** ESP32 Dev Module
- **Upload Speed:** 115200
- **Port:** your COM port
- Click **Upload** (hold the BOOT button if needed)

---

## 💬 Using ChipChat

Just text your bot naturally — no special syntax needed:

| You send | What happens |
|---|---|
| `hey, how are you` | Casual reply, no search needed |
| `what's the weather in Chennai` | 🌐 Searches web → answers |
| `explain recursion` | Clear explanation from AI |
| `who won the IPL match today` | 🌐 Searches → answers |
| `I'm stressed about exams` | Supportive, caring response |
| `forget` | Clears conversation memory |
| `status` | ESP32 uptime, RAM, WiFi, message count |
| `setname Luna` | Renames your companion to Luna |
| `myname Rakshanth` | Tells the AI your name |
| `whoami` | Shows current companion and user name |

---

## 🎭 Personality Examples

**Study buddy:**
```cpp
String COMPANION_NAME = "Max";
const char* COMPANION_STYLE =
  "a sharp and encouraging study partner. "
  "Explains concepts clearly, quizzes you, keeps you motivated.";
```

**Calm mentor:**
```cpp
String COMPANION_NAME = "Sage";
const char* COMPANION_STYLE =
  "a wise and calm mentor. Gives thoughtful advice, "
  "asks good questions, helps you think through problems.";
```

**Witty best friend:**
```cpp
String COMPANION_NAME = "Alex";
const char* COMPANION_STYLE =
  "a fun, witty best friend. Makes jokes, "
  "listens when you vent, always has your back.";
```

---

## 📟 OLED Screens

| Screen | What it shows |
|---|---|
| **Idle** | Companion name, online status, message count, uptime, WiFi signal |
| **Receiving** | Preview of your incoming message |
| **Searching** | Web search in progress (Tavily) |
| **Thinking** | AI processing with animated typing dots |
| **Reply** | Response scrolling across screen + mood emoji |

---

## 🏗️ How It Works

```
You (Telegram)
      │
      ▼
   ESP32
      ├── Polls Telegram every 1.5s
      ├── Detects if web search is needed
      ├── Calls Tavily Search API (if needed)
      ├── Calls Groq AI with context + memory
      ├── Sends reply via Telegram
      └── Updates OLED display
```

**Model used:** `llama-3.3-70b-versatile` via Groq (free, ultra-fast inference)

---

## 🐛 Troubleshooting

| Problem | Fix |
|---|---|
| OLED blank | Check SDA→GPIO21 and SCL→GPIO22 wiring |
| WiFi not connecting | Verify credentials; use 2.4 GHz band |
| Upload fails | Hold BOOT button during upload |
| Bot not responding | Double-check token and chat ID |
| `Groq error 429` | Rate limit hit — wait 30 seconds and retry |
| Bot replies to anyone | Verify `ALLOWED_CHAT_ID` is set correctly |

---

## 📦 Repository Structure

```
ChipChat/
├── code.ino          ← Main Arduino sketch
├── README.md         ← This file
└── .gitignore        ← Keeps credentials out of git
```

---

## 📄 License

MIT License — free to use, modify, and share.

---

## 🙏 Credits

Built with:
- [Groq](https://groq.com) — ultra-fast free AI inference
- [Tavily](https://tavily.com) — real-time web search API
- [U8g2](https://github.com/olikraus/u8g2) — OLED display library
- [ArduinoJson](https://arduinojson.org) — JSON parsing for Arduino

---

## ⭐ If this helped you, give it a star!

Made with ❤️ by [Rakshanth S K](https://www.linkedin.com/in/rakshanthsk)
