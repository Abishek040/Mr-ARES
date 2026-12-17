#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>
#include "esp_sntp.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <ArduinoJson.h>
#include "qrcode.h"

const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* TZ_INFO   = "UTC0";
const char* DEVICE_HOST = "ares";
#define FW_VERSION "1.3.0"

const unsigned long FRAME_MS       = 100;
const int           THEME_STEP     = 4;
const unsigned long WIFI_RETRY_MS  = 30000;
const unsigned long CALL_ALERT_TIMEOUT_MS = 120000;
const unsigned long APP_TIMEOUT_MS = 45000;
const bool STATUS_REQUIRES_APP     = true;

const unsigned long DEBOUNCE_MS     = 25;
const bool          REPEAT_ENABLED  = true;
const unsigned long REPEAT_DELAY_MS = 450;
const unsigned long REPEAT_RATE_MS  = 140;
const int           CAL_VERTICAL_STEP = 1;

#define BUZZER_PIN 17
bool buzzerEnabled = true;
const unsigned long NOTIF_BEEP_ON_MS  = 120;
const unsigned long NOTIF_BEEP_GAP_MS = 120;
const unsigned long CALL_BEEP_ON_MS   = 180;
const unsigned long CALL_BEEP_OFF_MS  = 650;

#define EVENTS_MAX      24
#define NOTIF_MAX       12
#define NAV_DEPTH       8
#define MAX_BODY        6144
#define PAST_KEEP_MIN   1440

const char* APP_DOWNLOAD_URL = "https://github.com/Abishek040/Mr-ARES/releases/download/v1.0.0/Mr.ARES.apk";
#define DEV_NAME        "Abishek A."
#define DEV_BIO_1       "Builder of ARES, a"
#define DEV_BIO_2       "personal desk"
#define DEV_BIO_3       "companion project."
#define CONTACT_EMAIL   "abishek2005vk18@gmail.com"
#define CONTACT_WEB     "www.techdudes.in/abishek"
#define CONTACT_GITHUB  "github.com/Abishek040"
#define CONTACT_LINKED  "linkedin.com/in/abishek-a-5703382a0"

#define TFT_CS   15
#define TFT_DC   4
#define TFT_RST  2
#define TFT_MOSI 1
#define TFT_SCLK 3
Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

#define BLACK 0x0000
#define WHITE 0xFFFF
#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

const int W = 128;
const int H = 160;
const int SKY_H = 112;
const int SUN_X = 98;
const int MOON_X = 98;
const int BASE_CELESTIAL_Y = 64;
const int HDR_H = 14;

GFXcanvas16 canvas(W, H);

enum Screen : uint8_t {
  SCREEN_HOME, SCREEN_MENU, SCREEN_NOTIFICATIONS, SCREEN_NOTIF_DETAIL,
  SCREEN_EVENTS, SCREEN_EVENT_DETAIL, SCREEN_CALENDAR, SCREEN_CAL_DAY,
  SCREEN_CONNECT, SCREEN_ABOUT, SCREEN_ABOUT_PAGE, SCREEN_ABOUT_QR
};
struct NavState { Screen id; int16_t a; int16_t b; };

struct Event {
  char id[16]; char title[28]; char cat[12]; char desc[56];
  uint16_t year; uint8_t mon, day, hour, min, icon;
};
struct Notif {
  char id[24]; char app[18]; char sender[22]; char text[161];
  uint32_t ts; bool read;
};
struct Palette {
  uint16_t farHill, midHill, nearHill;
  uint16_t farTree, farTreeHi, midTree, midTreeHi, tree, treeHi, trunk;
  uint16_t cloud, grass, rim;
  uint16_t sunCore, sunGlow;
  uint16_t txtMain, txtShadow, txtAccent, txtDate;
};
struct UIColors {
  uint16_t bg, panel, sel, hdr, line, dim, accent, ok, bad, warn;
};
struct Tree { uint8_t x; uint8_t layer; uint8_t kind; uint8_t size; };
struct Btn {
  uint8_t pin; bool repeatable; bool raw; bool stable;
  unsigned long tChange; unsigned long tNextRep;
};
enum BtnId : uint8_t { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_OK, B_BACK, B_COUNT };
struct Page    { const char* title; bool dyn; const char* l[10]; };
enum SectionKind : uint8_t { K_TEXT, K_QR_APP, K_QR_GH };
struct Section { const char* name; SectionKind kind; const Page* pages; uint8_t n; };

const char* DAYS[]   = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
const char* MONTHS[] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
const char* MONTHS_FULL[] = {"JANUARY","FEBRUARY","MARCH","APRIL","MAY","JUNE","JULY",
  "AUGUST","SEPTEMBER","OCTOBER","NOVEMBER","DECEMBER"};

  bool ntpStarted = false, netStarted = false, timeSynced = false, wasUp = false;
  bool timeTrusted = false;
  unsigned long lastFrame = 0, lastWifiTry = 0, lastTick = 0;
  bool firstFrame = true;
  bool needRedraw = true;

bool callAlertActive = false;
String callCallerName = "";
String callCallerNumber = "";
unsigned long callAlertSince = 0;

  int themeMix = 0, themeTarget = 0;
  float animT = 0, rayRot = 0;

  struct tm nowTm;
  bool nowOk = false;
  int lastMin = -1;
  int compileYear = 2026;

  uint8_t topFar[W], topMid[W], topNear[W];
  const int NUM_STARS = 22;
  uint8_t starX[NUM_STARS], starY[NUM_STARS], starPh[NUM_STARS];
  float cloudX[3] = {20, 78, 120};
  const int   cloudY[3] = {58, 74, 90};
  const int   cloudR[3] = {7, 8, 6};
  const float cloudV[3] = {0.35f, 0.20f, 0.12f};
  const int NUM_GRASS = 26;
  uint8_t grassX[NUM_GRASS], grassY[NUM_GRASS];
  const Tree trees[] = {
    {  8, 0, 1, 12}, { 20, 0, 1, 10}, { 58, 0, 1, 11}, { 72, 0, 1,  9}, {116, 0, 1, 12},
    { 16, 1, 0,  7}, { 40, 1, 1, 20}, { 52, 1, 0,  6}, {108, 1, 0,  6}, {122, 1, 1, 18},
    {  9, 2, 0, 10}, { 30, 2, 1, 26}, {118, 2, 0,  9}
  };
  const int NUM_TREES = sizeof(trees) / sizeof(trees[0]);

  Palette pal;
  UIColors ui;
  uint16_t skyRow[SKY_H];
  const uint16_t MOON_C = C565(240, 238, 205);
  const uint16_t STAR_C = C565(235, 242, 255);
  const uint16_t HALO_C = C565(110, 130, 210);

  Event  events[EVENTS_MAX];  uint8_t evCount = 0;
  Notif  notifs[NOTIF_MAX];   uint8_t nCount = 0;

  NavState cur = {SCREEN_HOME, 0, 0};
  NavState navStack[NAV_DEPTH];
  int sp = 0;
  Screen lastScreen = SCREEN_HOME;

  int calY = 2026, calM = 1, calD = 1;

  Btn btns[B_COUNT] = {
    {5,  true,  false, false, 0, 0}, {18, true,  false, false, 0, 0},
    {19, true,  false, false, 0, 0}, {21, true,  false, false, 0, 0},
    {22, false, false, false, 0, 0}, {23, false, false, false, 0, 0}
  };
  uint8_t btnQ[8]; uint8_t qHead = 0, qTail = 0;

  enum BuzzerMode : uint8_t { BUZZER_IDLE, BUZZER_PATTERN, BUZZER_CALL };
  BuzzerMode buzzerMode = BUZZER_IDLE;
  uint8_t patternBeepIndex = 0;
  uint8_t patternBeepCount = 0;
  bool buzzerOutputOn = false;
  unsigned long buzzerNextChange = 0;
  unsigned long patternOnMs = 100;
  unsigned long patternGapMs = 120;

  Preferences prefs;

  const char* DAILY_QUOTES[] = {
    "Let patience teach you turns uncertainty into discovery.",
    "Let patience teach you makes tomorrow a little brighter.",
    "Let patience teach you can outlast a passing doubt.",
    "Let patience teach you reveals a possibility you missed.",
    "Let patience teach you brings you closer to what matters.",
    "Let patience teach you can change the direction of a day.",
    "A brave beginning can turns uncertainty into discovery.",
    "A brave beginning can makes tomorrow a little brighter.",
    "A brave beginning can can outlast a passing doubt.",
    "A brave beginning can reveals a possibility you missed.",
    "A brave beginning can brings you closer to what matters.",
    "A brave beginning can can change the direction of a day.",
    "Quiet effort often turns uncertainty into discovery.",
    "Quiet effort often makes tomorrow a little brighter.",
    "Quiet effort often can outlast a passing doubt.",
    "Quiet effort often reveals a possibility you missed.",
    "Quiet effort often brings you closer to what matters.",
    "Quiet effort often can change the direction of a day.",
    "Curiosity opens doors that turns uncertainty into discovery.",
    "Curiosity opens doors that makes tomorrow a little brighter.",
    "Curiosity opens doors that can outlast a passing doubt.",
    "Curiosity opens doors that reveals a possibility you missed.",
    "Curiosity opens doors that brings you closer to what matters.",
    "Curiosity opens doors that can change the direction of a day.",
    "The path forward becomes clearer when turns uncertainty into discovery.",
    "The path forward becomes clearer when makes tomorrow a little brighter.",
    "The path forward becomes clearer when can outlast a passing doubt.",
    "The path forward becomes clearer when reveals a possibility you missed.",
    "The path forward becomes clearer when brings you closer to what matters.",
    "The path forward becomes clearer when can change the direction of a day.",
    "Small acts of courage turns uncertainty into discovery.",
    "Small acts of courage makes tomorrow a little brighter.",
    "Small acts of courage can outlast a passing doubt.",
    "Small acts of courage reveals a possibility you missed.",
    "Small acts of courage brings you closer to what matters.",
    "Small acts of courage can change the direction of a day.",
    "A thoughtful pause turns uncertainty into discovery.",
    "A thoughtful pause makes tomorrow a little brighter.",
    "A thoughtful pause can outlast a passing doubt.",
    "A thoughtful pause reveals a possibility you missed.",
    "A thoughtful pause brings you closer to what matters.",
    "A thoughtful pause can change the direction of a day.",
    "Every honest attempt turns uncertainty into discovery.",
    "Every honest attempt makes tomorrow a little brighter.",
    "Every honest attempt can outlast a passing doubt.",
    "Every honest attempt reveals a possibility you missed.",
    "Every honest attempt brings you closer to what matters.",
    "Every honest attempt can change the direction of a day.",
    "Wisdom grows wherever turns uncertainty into discovery.",
    "Wisdom grows wherever makes tomorrow a little brighter.",
    "Wisdom grows wherever can outlast a passing doubt.",
    "Wisdom grows wherever reveals a possibility you missed.",
    "Wisdom grows wherever brings you closer to what matters.",
    "Wisdom grows wherever can change the direction of a day.",
    "Your attention is turns uncertainty into discovery.",
    "Your attention is makes tomorrow a little brighter.",
    "Your attention is can outlast a passing doubt.",
    "Your attention is reveals a possibility you missed.",
    "Your attention is brings you closer to what matters.",
    "Your attention is can change the direction of a day.",
    "Hope can be turns uncertainty into discovery.",
    "Hope can be makes tomorrow a little brighter.",
    "Hope can be can outlast a passing doubt.",
    "Hope can be reveals a possibility you missed.",
    "Hope can be brings you closer to what matters.",
    "Hope can be can change the direction of a day.",
    "A difficult season turns uncertainty into discovery.",
    "A difficult season makes tomorrow a little brighter.",
    "A difficult season can outlast a passing doubt.",
    "A difficult season reveals a possibility you missed.",
    "A difficult season brings you closer to what matters.",
    "A difficult season can change the direction of a day.",
    "The strongest roots turns uncertainty into discovery.",
    "The strongest roots makes tomorrow a little brighter.",
    "The strongest roots can outlast a passing doubt.",
    "The strongest roots reveals a possibility you missed.",
    "The strongest roots brings you closer to what matters.",
    "The strongest roots can change the direction of a day.",
    "A generous heart turns uncertainty into discovery.",
    "A generous heart makes tomorrow a little brighter.",
    "A generous heart can outlast a passing doubt.",
    "A generous heart reveals a possibility you missed.",
    "A generous heart brings you closer to what matters.",
    "A generous heart can change the direction of a day.",
    "A clear purpose turns uncertainty into discovery.",
    "A clear purpose makes tomorrow a little brighter.",
    "A clear purpose can outlast a passing doubt.",
    "A clear purpose reveals a possibility you missed.",
    "A clear purpose brings you closer to what matters.",
    "A clear purpose can change the direction of a day.",
    "Progress begins when turns uncertainty into discovery.",
    "Progress begins when makes tomorrow a little brighter.",
    "Progress begins when can outlast a passing doubt.",
    "Progress begins when reveals a possibility you missed.",
    "Progress begins when brings you closer to what matters.",
    "Progress begins when can change the direction of a day.",
    "Make space for turns uncertainty into discovery.",
    "Make space for makes tomorrow a little brighter.",
    "Make space for can outlast a passing doubt.",
    "Make space for reveals a possibility you missed.",
    "Make space for brings you closer to what matters.",
    "Make space for can change the direction of a day.",
    "The mind becomes wider turns uncertainty into discovery.",
    "The mind becomes wider makes tomorrow a little brighter.",
    "The mind becomes wider can outlast a passing doubt.",
    "The mind becomes wider reveals a possibility you missed.",
    "The mind becomes wider brings you closer to what matters.",
    "The mind becomes wider can change the direction of a day.",
    "A new idea turns uncertainty into discovery.",
    "A new idea makes tomorrow a little brighter.",
    "A new idea can outlast a passing doubt.",
    "A new idea reveals a possibility you missed.",
    "A new idea brings you closer to what matters.",
    "A new idea can change the direction of a day.",
    "Kindness is turns uncertainty into discovery.",
    "Kindness is makes tomorrow a little brighter.",
    "Kindness is can outlast a passing doubt.",
    "Kindness is reveals a possibility you missed.",
    "Kindness is brings you closer to what matters.",
    "Kindness is can change the direction of a day.",
    "Choose the work that turns uncertainty into discovery.",
    "Choose the work that makes tomorrow a little brighter.",
    "Choose the work that can outlast a passing doubt.",
    "Choose the work that reveals a possibility you missed.",
    "Choose the work that brings you closer to what matters.",
    "Choose the work that can change the direction of a day.",
    "A steady rhythm turns uncertainty into discovery.",
    "A steady rhythm makes tomorrow a little brighter.",
    "A steady rhythm can outlast a passing doubt.",
    "A steady rhythm reveals a possibility you missed.",
    "A steady rhythm brings you closer to what matters.",
    "A steady rhythm can change the direction of a day.",
    "The stars remind us turns uncertainty into discovery.",
    "The stars remind us makes tomorrow a little brighter.",
    "The stars remind us can outlast a passing doubt.",
    "The stars remind us reveals a possibility you missed.",
    "The stars remind us brings you closer to what matters.",
    "The stars remind us can change the direction of a day.",
    "A little wonder turns uncertainty into discovery.",
    "A little wonder makes tomorrow a little brighter.",
    "A little wonder can outlast a passing doubt.",
    "A little wonder reveals a possibility you missed.",
    "A little wonder brings you closer to what matters.",
    "A little wonder can change the direction of a day.",
    "A meaningful life turns uncertainty into discovery.",
    "A meaningful life makes tomorrow a little brighter.",
    "A meaningful life can outlast a passing doubt.",
    "A meaningful life reveals a possibility you missed.",
    "A meaningful life brings you closer to what matters.",
    "A meaningful life can change the direction of a day.",
    "Listen closely; sometimes turns uncertainty into discovery.",
    "Listen closely; sometimes makes tomorrow a little brighter.",
    "Listen closely; sometimes can outlast a passing doubt.",
    "Listen closely; sometimes reveals a possibility you missed.",
    "Listen closely; sometimes brings you closer to what matters.",
    "Listen closely; sometimes can change the direction of a day.",
    "The future rewards turns uncertainty into discovery.",
    "The future rewards makes tomorrow a little brighter.",
    "The future rewards can outlast a passing doubt.",
    "The future rewards reveals a possibility you missed.",
    "The future rewards brings you closer to what matters.",
    "The future rewards can change the direction of a day.",
    "A setback can turns uncertainty into discovery.",
    "A setback can makes tomorrow a little brighter.",
    "A setback can can outlast a passing doubt.",
    "A setback can reveals a possibility you missed.",
    "A setback can brings you closer to what matters.",
    "A setback can can change the direction of a day.",
    "Your questions are turns uncertainty into discovery.",
    "Your questions are makes tomorrow a little brighter.",
    "Your questions are can outlast a passing doubt.",
    "Your questions are reveals a possibility you missed.",
    "Your questions are brings you closer to what matters.",
    "Your questions are can change the direction of a day.",
    "Build slowly; let turns uncertainty into discovery.",
    "Build slowly; let makes tomorrow a little brighter.",
    "Build slowly; let can outlast a passing doubt.",
    "Build slowly; let reveals a possibility you missed.",
    "Build slowly; let brings you closer to what matters.",
    "Build slowly; let can change the direction of a day.",
    "Even a tiny spark turns uncertainty into discovery.",
    "Even a tiny spark makes tomorrow a little brighter.",
    "Even a tiny spark can outlast a passing doubt.",
    "Even a tiny spark reveals a possibility you missed.",
    "Even a tiny spark brings you closer to what matters.",
    "Even a tiny spark can change the direction of a day.",
    "The best discoveries turns uncertainty into discovery.",
    "The best discoveries makes tomorrow a little brighter.",
    "The best discoveries can outlast a passing doubt.",
    "The best discoveries reveals a possibility you missed.",
    "The best discoveries brings you closer to what matters.",
    "The best discoveries can change the direction of a day.",
    "Courage is often turns uncertainty into discovery.",
    "Courage is often makes tomorrow a little brighter.",
    "Courage is often can outlast a passing doubt.",
    "Courage is often reveals a possibility you missed.",
    "Courage is often brings you closer to what matters.",
    "Courage is often can change the direction of a day.",
    "A calm perspective turns uncertainty into discovery.",
    "A calm perspective makes tomorrow a little brighter.",
    "A calm perspective can outlast a passing doubt.",
    "A calm perspective reveals a possibility you missed.",
    "A calm perspective brings you closer to what matters.",
    "A calm perspective can change the direction of a day.",
    "Learning keeps turns uncertainty into discovery.",
    "Learning keeps makes tomorrow a little brighter.",
    "Learning keeps can outlast a passing doubt.",
    "Learning keeps reveals a possibility you missed.",
    "Learning keeps brings you closer to what matters.",
    "Learning keeps can change the direction of a day.",
    "Protect the time turns uncertainty into discovery.",
    "Protect the time makes tomorrow a little brighter.",
    "Protect the time can outlast a passing doubt.",
    "Protect the time reveals a possibility you missed.",
    "Protect the time brings you closer to what matters.",
    "Protect the time can change the direction of a day.",
    "Be willing to turns uncertainty into discovery.",
    "Be willing to makes tomorrow a little brighter.",
    "Be willing to can outlast a passing doubt.",
    "Be willing to reveals a possibility you missed.",
    "Be willing to brings you closer to what matters.",
    "Be willing to can change the direction of a day.",
    "A thoughtful choice turns uncertainty into discovery.",
    "A thoughtful choice makes tomorrow a little brighter.",
    "A thoughtful choice can outlast a passing doubt.",
    "A thoughtful choice reveals a possibility you missed.",
    "A thoughtful choice brings you closer to what matters.",
    "A thoughtful choice can change the direction of a day.",
    "What you practice turns uncertainty into discovery.",
    "What you practice makes tomorrow a little brighter.",
    "What you practice can outlast a passing doubt.",
    "What you practice reveals a possibility you missed.",
    "What you practice brings you closer to what matters.",
    "What you practice can change the direction of a day.",
    "The world needs turns uncertainty into discovery.",
    "The world needs makes tomorrow a little brighter.",
    "The world needs can outlast a passing doubt.",
    "The world needs reveals a possibility you missed.",
    "The world needs brings you closer to what matters.",
    "The world needs can change the direction of a day.",
    "Trust the process, but turns uncertainty into discovery.",
    "Trust the process, but makes tomorrow a little brighter.",
    "Trust the process, but can outlast a passing doubt.",
    "Trust the process, but reveals a possibility you missed.",
    "Trust the process, but brings you closer to what matters.",
    "Trust the process, but can change the direction of a day.",
    "A fresh perspective turns uncertainty into discovery.",
    "A fresh perspective makes tomorrow a little brighter.",
    "A fresh perspective can outlast a passing doubt.",
    "A fresh perspective reveals a possibility you missed.",
    "A fresh perspective brings you closer to what matters.",
    "A fresh perspective can change the direction of a day.",
    "Let your values turns uncertainty into discovery.",
    "Let your values makes tomorrow a little brighter.",
    "Let your values can outlast a passing doubt.",
    "Let your values reveals a possibility you missed.",
    "Let your values brings you closer to what matters.",
    "Let your values can change the direction of a day.",
    "The beauty of progress turns uncertainty into discovery.",
    "The beauty of progress makes tomorrow a little brighter.",
    "The beauty of progress can outlast a passing doubt.",
    "The beauty of progress reveals a possibility you missed.",
    "The beauty of progress brings you closer to what matters.",
    "The beauty of progress can change the direction of a day.",
    "When plans change turns uncertainty into discovery.",
    "When plans change makes tomorrow a little brighter.",
    "When plans change can outlast a passing doubt.",
    "When plans change reveals a possibility you missed.",
    "When plans change brings you closer to what matters.",
    "When plans change can change the direction of a day.",
    "An open mind turns uncertainty into discovery.",
    "An open mind makes tomorrow a little brighter.",
    "An open mind can outlast a passing doubt.",
    "An open mind reveals a possibility you missed.",
    "An open mind brings you closer to what matters.",
    "An open mind can change the direction of a day.",
    "A simple act turns uncertainty into discovery.",
    "A simple act makes tomorrow a little brighter.",
    "A simple act can outlast a passing doubt.",
    "A simple act reveals a possibility you missed.",
    "A simple act brings you closer to what matters.",
    "A simple act can change the direction of a day.",
    "The horizon expands turns uncertainty into discovery.",
    "The horizon expands makes tomorrow a little brighter.",
    "The horizon expands can outlast a passing doubt.",
    "The horizon expands reveals a possibility you missed.",
    "The horizon expands brings you closer to what matters.",
    "The horizon expands can change the direction of a day.",
    "You grow stronger turns uncertainty into discovery.",
    "You grow stronger makes tomorrow a little brighter.",
    "You grow stronger can outlast a passing doubt.",
    "You grow stronger reveals a possibility you missed.",
    "You grow stronger brings you closer to what matters.",
    "You grow stronger can change the direction of a day.",
    "Make today turns uncertainty into discovery.",
    "Make today makes tomorrow a little brighter.",
    "Make today can outlast a passing doubt.",
    "Make today reveals a possibility you missed.",
    "Make today brings you closer to what matters.",
    "Make today can change the direction of a day.",
    "Every chapter turns uncertainty into discovery.",
    "Every chapter makes tomorrow a little brighter.",
    "Every chapter can outlast a passing doubt.",
    "Every chapter reveals a possibility you missed.",
    "Every chapter brings you closer to what matters.",
    "Every chapter can change the direction of a day.",
    "A peaceful mind turns uncertainty into discovery.",
    "A peaceful mind makes tomorrow a little brighter.",
    "A peaceful mind can outlast a passing doubt.",
    "A peaceful mind reveals a possibility you missed.",
    "A peaceful mind brings you closer to what matters.",
    "A peaceful mind can change the direction of a day.",
    "The road is shaped turns uncertainty into discovery.",
    "The road is shaped makes tomorrow a little brighter.",
    "The road is shaped can outlast a passing doubt.",
    "The road is shaped reveals a possibility you missed.",
    "The road is shaped brings you closer to what matters.",
    "The road is shaped can change the direction of a day.",
    "Give your dreams turns uncertainty into discovery.",
    "Give your dreams makes tomorrow a little brighter.",
    "Give your dreams can outlast a passing doubt.",
    "Give your dreams reveals a possibility you missed.",
    "Give your dreams brings you closer to what matters.",
    "Give your dreams can change the direction of a day.",
    "Good questions turns uncertainty into discovery.",
    "Good questions makes tomorrow a little brighter.",
    "Good questions can outlast a passing doubt.",
    "Good questions reveals a possibility you missed.",
    "Good questions brings you closer to what matters.",
    "Good questions can change the direction of a day.",
    "Even imperfect steps turns uncertainty into discovery.",
    "Even imperfect steps makes tomorrow a little brighter.",
    "Even imperfect steps can outlast a passing doubt.",
    "Even imperfect steps reveals a possibility you missed.",
    "Even imperfect steps brings you closer to what matters.",
    "Even imperfect steps can change the direction of a day.",
    "Your greatest tool turns uncertainty into discovery.",
    "Your greatest tool makes tomorrow a little brighter.",
    "Your greatest tool can outlast a passing doubt.",
    "Your greatest tool reveals a possibility you missed.",
    "Your greatest tool brings you closer to what matters.",
    "Your greatest tool can change the direction of a day.",
    "A moment of gratitude turns uncertainty into discovery.",
    "A moment of gratitude makes tomorrow a little brighter.",
    "A moment of gratitude can outlast a passing doubt.",
    "A moment of gratitude reveals a possibility you missed.",
    "A moment of gratitude brings you closer to what matters.",
    "A moment of gratitude can change the direction of a day.",
    "The quiet work turns uncertainty into discovery.",
    "The quiet work makes tomorrow a little brighter.",
    "The quiet work can outlast a passing doubt.",
    "The quiet work reveals a possibility you missed.",
    "The quiet work brings you closer to what matters.",
    "The quiet work can change the direction of a day.",
    "Keep your spirit turns uncertainty into discovery.",
    "Keep your spirit makes tomorrow a little brighter.",
    "Keep your spirit can outlast a passing doubt.",
    "Keep your spirit reveals a possibility you missed.",
    "Keep your spirit brings you closer to what matters.",
    "Keep your spirit can change the direction of a day.",
    "Create room for turns uncertainty into discovery.",
    "Create room for makes tomorrow a little brighter.",
    "Create room for can outlast a passing doubt.",
    "Create room for reveals a possibility you missed.",
    "Create room for brings you closer to what matters.",
    "Create room for can change the direction of a day.",
  };
  const uint16_t DAILY_QUOTE_COUNT = sizeof(DAILY_QUOTES) / sizeof(DAILY_QUOTES[0]);
  uint16_t dailyQuoteOrder[366];
  uint16_t dailyQuotePos = 0;
  long dailyQuoteDay = -1;
  bool dailyQuoteReady = false;
  WebServer server(80);
  char authToken[33] = ""; bool paired = false;
  char pairPin[7] = ""; unsigned long pairUntil = 0; uint8_t pairFails = 0;
  unsigned long lastAppSeen = 0; bool appSeenOnce = false;
  bool lastLink = false;

  static inline int imin(int a, int b) { return a < b ? a : b; }
  static inline int imax(int a, int b) { return a > b ? a : b; }

  uint16_t blend565(uint16_t a, uint16_t b, int t) {
    if (t <= 0)   return a;
    if (t >= 255) return b;
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = ar + ((br - ar) * t) / 255;
    int g = ag + ((bg - ag) * t) / 255;
    int bl = ab + ((bb - ab) * t) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
  }

  bool isNightHour(int h) { return (h >= 18 || h < 6); }

  void copyClean(char* dst, size_t n, const char* src) {
    size_t o = 0;
    if (!src) { dst[0] = 0; return; }
    for (size_t i = 0; src[i] && o < n - 1; i++) {
      uint8_t c = (uint8_t)src[i];
      if (c >= 0xC0)      dst[o++] = '?';
      else if (c >= 0x80) continue;
      else if (c < 0x20)  dst[o++] = ' ';
      else                dst[o++] = (char)c;
    }
    dst[o] = 0;
  }

  void fitText(char* dst, size_t n, const char* src, int maxc) {
    if (maxc > (int)n - 1) maxc = n - 1;
    int len = strlen(src);
    if (len <= maxc) { strcpy(dst, src); return; }
    if (maxc <= 2) { memcpy(dst, src, maxc); dst[maxc] = 0; return; }
    memcpy(dst, src, maxc - 2);
    dst[maxc - 2] = '.'; dst[maxc - 1] = '.'; dst[maxc] = 0;
  }

  int wrapText(const char* s, int maxc, char out[][24], int maxLines) {
    int n = 0; const char* p = s;
    if (maxc > 23) maxc = 23;
    while (*p && n < maxLines) {
      while (*p == ' ') p++;
      if (!*p) break;
      int len = strlen(p), take;
      if (len <= maxc) take = len;
      else {
        take = maxc; int spc = maxc;
        while (spc > 0 && p[spc] != ' ') spc--;
        if (spc > 0) take = spc;
      }
      memcpy(out[n], p, take); out[n][take] = 0;
      int e = take - 1;
      while (e >= 0 && out[n][e] == ' ') { out[n][e] = 0; e--; }
      n++; p += take;
    }
    return n;
  }

  bool hasCI(const char* h, const char* needle) {
    char b[24]; size_t i = 0;
    for (; h[i] && i < 23; i++) b[i] = (char)tolower((unsigned char)h[i]);
    b[i] = 0;
    return strstr(b, needle) != nullptr;
  }

  void fmt12(int h, int m, char* o, size_t n) {
    int h12 = h % 12; if (h12 == 0) h12 = 12;
    snprintf(o, n, "%02d:%02d %s", h12, m, h < 12 ? "AM" : "PM");
  }

  bool isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }
  int dim(int y, int m) {
    static const uint8_t d[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    return (m == 2 && isLeap(y)) ? 29 : d[m - 1];
  }
  long daysFromCivil(int y, int m, int d) {
    y -= (m <= 2);
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097L + (long)doe - 719468L;
  }
  void civilFromDays(long z, int& y, int& m, int& d) {
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long yy = (long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    m = (int)(mp < 10 ? mp + 3 : mp - 9);
    y = (int)(yy + (m <= 2));
  }
  int dowOf(int y, int m, int d) {
    long w = (daysFromCivil(y, m, d) + 4) % 7;
    if (w < 0) w += 7;
    return (int)w;
  }
  long nowKey() {
    return daysFromCivil(nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday) * 1440L
    + nowTm.tm_hour * 60 + nowTm.tm_min;
  }
  long evKey(const Event& e) { return daysFromCivil(e.year, e.mon, e.day) * 1440L + e.hour * 60 + e.min; }

  void refreshTime() {
    struct tm t;
    if (getLocalTime(&t, 0) && t.tm_year + 1900 >= 2024) { nowTm = t; nowOk = true; }
    else nowOk = false;
  }

  void setTimeFromCompile() {
    char mon[4]; int d, y, hh, mm, ss;
    sscanf(__DATE__, "%3s %d %d", mon, &d, &y);
    sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss);
    compileYear = y;
    const char* all = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* f = strstr(all, mon);
    int m = f ? (f - all) / 3 : 0;
    setenv("TZ", TZ_INFO, 1);
    tzset();
    struct tm t = {};
    t.tm_year = y - 1900; t.tm_mon = m; t.tm_mday = d;
    t.tm_hour = hh; t.tm_min = mm; t.tm_sec = ss + 8; t.tm_isdst = 0;
    struct timeval tv = { mktime(&t), 0 };
    settimeofday(&tv, NULL);
  }

  void onTimeSync(struct timeval* tv) { timeSynced = true; timeTrusted = true; }

  void buildPalette() {
    int m = themeMix;
    pal.farHill  = blend565(C565(120, 190, 150), C565(18, 28, 60), m);
    pal.midHill  = blend565(C565(66, 160, 80),   C565(12, 20, 44), m);
    pal.nearHill = blend565(C565(38, 125, 52),   C565(7, 13, 30),  m);
    pal.tree   = blend565(C565(20, 95, 40),  C565(4, 9, 20),  m);
    pal.treeHi = blend565(C565(60, 150, 65), C565(8, 16, 34), m);
    pal.trunk  = blend565(C565(95, 62, 35),  C565(5, 8, 16),  m);
    pal.farTree   = blend565(pal.tree,   pal.farHill, 120);
    pal.farTreeHi = blend565(pal.treeHi, pal.farHill, 120);
    pal.midTree   = blend565(pal.tree,   pal.midHill, 50);
    pal.midTreeHi = blend565(pal.treeHi, pal.midHill, 50);
    pal.cloud = blend565(C565(255, 255, 255), C565(44, 60, 116), m);
    pal.grass = blend565(C565(110, 200, 90),  C565(14, 26, 52),  m);
    pal.rim   = blend565(C565(200, 255, 200), C565(70, 95, 160), m);
    pal.sunCore = blend565(C565(255, 215, 45),  C565(255, 100, 30), m);
    pal.sunGlow = blend565(C565(255, 240, 170), C565(255, 150, 90), m);
    pal.txtMain   = blend565(C565(255, 255, 255), C565(190, 240, 255), m);
    pal.txtShadow = blend565(C565(10, 35, 90),    C565(0, 0, 10),      m);
    pal.txtAccent = blend565(C565(255, 230, 110), C565(0, 230, 255),   m);
    pal.txtDate   = blend565(C565(225, 240, 255), C565(130, 170, 220), m);

    uint16_t topC = blend565(C565(30, 105, 215),  C565(3, 6, 26),    m);
    uint16_t botC = blend565(C565(175, 225, 250), C565(34, 52, 108), m);
    int tint = 90 - (abs(m - 128) * 90) / 128;
    if (tint < 0) tint = 0;
    botC = blend565(botC, C565(255, 140, 80), tint);
    const int G = 100;
    for (int y = 0; y < SKY_H; y++) {
      int t = (y * y * 255) / (G * G);
      if (t > 255) t = 255;
      skyRow[y] = blend565(topC, botC, t);
    }

    ui.bg     = blend565(C565(10, 40, 72),  C565(3, 9, 24),   m);
    ui.panel  = blend565(C565(18, 64, 104), C565(8, 24, 54),  m);
    ui.sel    = blend565(C565(0, 98, 132),  C565(0, 66, 100), m);
    ui.hdr    = blend565(C565(6, 26, 52),   C565(2, 6, 18),   m);
    ui.line   = C565(0, 130, 170);
    ui.dim    = blend565(C565(160, 200, 228), C565(120, 156, 200), m);
    ui.accent = C565(0, 222, 255);
    ui.ok     = C565(60, 235, 130);
    ui.bad    = C565(255, 95, 80);
    ui.warn   = C565(255, 200, 60);
  }

  void updateThemeTarget() {
    if (nowOk) themeTarget = isNightHour(nowTm.tm_hour) ? 255 : 0;
  }

  void buildLandscape() {
    for (int x = 0; x < W; x++) {
      float fx = (float)x;
      topFar[x]  = (uint8_t)(96  + 7 * sinf(fx * 0.045f + 0.8f) + 3 * sinf(fx * 0.11f));
      topMid[x]  = (uint8_t)(113 + 6 * sinf(fx * 0.07f + 2.2f)  + 2 * sinf(fx * 0.20f));
      topNear[x] = (uint8_t)(131 + 5 * sinf(fx * 0.05f + 4.0f)  + 3 * sinf(fx * 0.13f + 1.0f));
    }
    uint32_t s = 777;
    for (int i = 0; i < NUM_GRASS; i++) {
      s = s * 1664525UL + 1013904223UL;
      int x = (s >> 16) % W;
      s = s * 1664525UL + 1013904223UL;
      int y0 = topNear[x] + 5;
      int span = 156 - y0;
      if (span < 1) span = 1;
      grassX[i] = x;
      grassY[i] = y0 + ((s >> 16) % span);
    }
  }

  void buildStars() {
    uint32_t s = 20260;
    for (int i = 0; i < NUM_STARS;) {
      s = s * 1664525UL + 1013904223UL;
      int x = (s >> 16) % W;
      s = s * 1664525UL + 1013904223UL;
      int y = 3 + ((s >> 16) % 82);
      int dx = x - MOON_X, dy = y - BASE_CELESTIAL_Y;
      if (dx * dx + dy * dy < 24 * 24) continue;
      s = s * 1664525UL + 1013904223UL;
      starX[i] = x; starY[i] = y; starPh[i] = (s >> 16) & 0xFF;
      i++;
    }
  }

  void drawCloud(int cx, int cy, int r, uint16_t c) {
    int s = (r * 7) / 10;
    canvas.fillCircle(cx - r, cy, s, c);
    canvas.fillCircle(cx, cy - r / 2, r, c);
    canvas.fillCircle(cx + r, cy, s, c);
    canvas.fillRoundRect(cx - r - s, cy - 1, 2 * (r + s) + 1, s + 2, (s + 2) / 2, c);
  }

  void drawPine(int x, int base, int h, uint16_t c, uint16_t hi) {
    canvas.fillRect(x - 1, base - 3, 3, 4, pal.trunk);
    for (int i = 0; i < 3; i++) {
      int top = base - 3 - h + i * (h / 4);
      int bot = (i == 2) ? (base - 2) : (top + h / 2);
      int hw  = 2 + ((i + 1) * h) / 12;
      canvas.fillTriangle(x, top, x - hw, bot, x + hw, bot, c);
      canvas.fillTriangle(x, top, x - hw, bot, x, bot, hi);
    }
  }

  void drawRoundTree(int x, int base, int r, uint16_t c, uint16_t hi) {
    int cy = base - r - 4;
    canvas.fillRect(x - 1, cy, 3, r + 5, pal.trunk);
    canvas.fillCircle(x, cy, r, c);
    canvas.fillCircle(x - r / 3, cy - r / 3, r / 2 + 1, hi);
  }

  void drawCrescent(int cx, int cy, int r, int ox, int oy, int r2, uint16_t col) {
    for (int dy = -r; dy <= r; dy++) {
      int w1 = (int)sqrtf((float)(r * r - dy * dy));
      int a1 = cx - w1, b1 = cx + w1;
      int dy2 = dy - oy;
      if (abs(dy2) <= r2) {
        int w2 = (int)sqrtf((float)(r2 * r2 - dy2 * dy2));
        int a2 = cx + ox - w2, b2 = cx + ox + w2;
        if (a2 > a1) { int e1 = imin(a2 - 1, b1); canvas.drawFastHLine(a1, cy + dy, e1 - a1 + 1, col); }
        if (b2 < b1) { int s2 = imax(b2 + 1, a1); canvas.drawFastHLine(s2, cy + dy, b1 - s2 + 1, col); }
      } else {
        canvas.drawFastHLine(a1, cy + dy, b1 - a1 + 1, col);
      }
    }
  }

  void drawShadowText(int x, int y, const char* s, uint8_t size, uint16_t col, uint16_t sh) {
    canvas.setTextSize(size);
    canvas.setTextColor(sh);  canvas.setCursor(x + 1, y + 1); canvas.print(s);
    canvas.setTextColor(col); canvas.setCursor(x, y);         canvas.print(s);
  }

  void txtS(int x, int y, const char* s, uint16_t c, uint8_t sz) {
    canvas.setTextSize(sz); canvas.setTextColor(c); canvas.setCursor(x, y); canvas.print(s);
  }
  void txt(int x, int y, const char* s, uint16_t c) { txtS(x, y, s, c, 1); }
  int  textW(const char* s, int sz) { return (int)strlen(s) * 6 * sz; }
  void txtR(int xr, int y, const char* s, uint16_t c) { txt(xr - textW(s, 1), y, s, c); }
  void txtCS(int y, const char* s, uint16_t c, uint8_t sz) { txtS((W - textW(s, sz)) / 2, y, s, c, sz); }
  void txtC(int y, const char* s, uint16_t c) { txtCS(y, s, c, 1); }
  void txtFit(int x, int y, int maxc, const char* s, uint16_t c) {
    char b[40]; fitText(b, sizeof(b), s, maxc); txt(x, y, b, c);
  }

  bool linkOk() {
    if (WiFi.status() != WL_CONNECTED) return false;
    if (!STATUS_REQUIRES_APP) return true;
    return appSeenOnce && (millis() - lastAppSeen < APP_TIMEOUT_MS);
  }

  void drawHeader(bool overlay) {
    if (overlay) {
      for (int y = 0; y < HDR_H; y++) canvas.drawFastHLine(0, y, W, blend565(skyRow[y], ui.hdr, 175));
    } else {
      canvas.fillRect(0, 0, W, HDR_H, ui.hdr);
    }
    canvas.drawFastHLine(0, HDR_H - 1, W, ui.line);
    canvas.fillTriangle(8, 3, 4, 7, 8, 11, ui.accent);
    canvas.fillTriangle(8, 3, 12, 7, 8, 11, ui.accent);
    canvas.fillCircle(8, 7, 1, ui.hdr);
    txt(16, 3, "ARES", ui.accent);
    bool ok = linkOk();
    const char* s = ok ? "CONNECTED" : "DISCONNECTED";
    uint16_t c = ok ? ui.ok : ui.bad;
    int xs = W - 4 - textW(s, 1);
    canvas.fillCircle(xs - 6, 6, 2, c);
    txt(xs, 3, s, c);
  }

  void drawTitle(const char* t, const char* right) {
    txt(4, 18, t, ui.accent);
    if (right) txtR(W - 4, 18, right, ui.dim);
    canvas.drawFastHLine(4, 28, W - 8, ui.panel);
  }

  void drawFooter(const char* l, const char* r) {
    if (l) txt(4, 149, l, ui.dim);
    if (r) txtR(W - 4, 149, r, ui.dim);
  }

  void drawMenuIcon(int i, int x, int y, uint16_t c, uint16_t bgc) {
    switch (i) {
      case 0:
        canvas.fillRoundRect(x + 3, y + 1, 8, 8, 4, c);
        canvas.fillRect(x + 3, y + 5, 8, 5, c);
        canvas.fillRect(x + 1, y + 9, 12, 2, c);
        canvas.fillCircle(x + 7, y + 12, 2, c);
        break;
      case 1:
        canvas.fillRect(x + 2, y, 10, 2, c);
        canvas.fillRect(x + 2, y + 12, 10, 2, c);
        canvas.fillTriangle(x + 3, y + 2, x + 11, y + 2, x + 7, y + 7, c);
        canvas.fillTriangle(x + 7, y + 7, x + 3, y + 12, x + 11, y + 12, c);
        break;
      case 2:
        canvas.drawRoundRect(x + 1, y + 2, 12, 11, 2, c);
        canvas.fillRect(x + 1, y + 2, 12, 3, c);
        canvas.fillRect(x + 4, y, 2, 3, c); canvas.fillRect(x + 9, y, 2, 3, c);
        canvas.fillRect(x + 3, y + 7, 2, 2, c); canvas.fillRect(x + 6, y + 7, 2, 2, c);
        canvas.fillRect(x + 9, y + 7, 2, 2, c); canvas.fillRect(x + 3, y + 10, 2, 2, c);
        canvas.fillRect(x + 6, y + 10, 2, 2, c);
        break;
      case 3:
        canvas.drawLine(x + 1, y + 5, x + 7, y + 1, c);
        canvas.drawLine(x + 7, y + 1, x + 13, y + 5, c);
        canvas.drawLine(x + 4, y + 8, x + 7, y + 5, c);
        canvas.drawLine(x + 7, y + 5, x + 10, y + 8, c);
        canvas.fillCircle(x + 7, y + 12, 2, c);
        break;
      case 4:
        canvas.drawCircle(x + 7, y + 7, 6, c);
        canvas.fillRect(x + 6, y + 6, 2, 5, c);
        canvas.fillRect(x + 6, y + 3, 2, 2, c);
        break;
      default:
        canvas.fillTriangle(x + 7, y + 1, x, y + 7, x + 14, y + 7, c);
        canvas.fillRect(x + 2, y + 7, 10, 6, c);
        canvas.fillRect(x + 6, y + 9, 3, 4, bgc);
        break;
    }
  }

  void appStyle(const char* app, uint16_t& c, char& g) {
    if      (hasCI(app, "whats"))  { c = C565(37, 211, 102);  g = 'W'; }
    else if (hasCI(app, "tele"))   { c = C565(42, 171, 238);  g = 'T'; }
    else if (hasCI(app, "gmail"))  { c = C565(219, 68, 55);   g = 'G'; }
    else if (hasCI(app, "mail"))   { c = C565(219, 68, 55);   g = 'M'; }
    else if (hasCI(app, "messag") || hasCI(app, "sms")) { c = C565(0, 150, 136); g = 'S'; }
    else if (hasCI(app, "phone") || hasCI(app, "call")) { c = C565(60, 180, 80); g = 'P'; }
    else if (hasCI(app, "insta"))  { c = C565(200, 50, 140);  g = 'I'; }
    else if (hasCI(app, "slack"))  { c = C565(110, 60, 160);  g = 'S'; }
    else if (hasCI(app, "calend")) { c = C565(66, 133, 244);  g = 'C'; }
    else { c = C565(0, 130, 180); g = app[0] ? (char)toupper((unsigned char)app[0]) : '?'; }
  }

  void drawBadge(int x, int y, int sz, const char* app) {
    uint16_t c; char g; appStyle(app, c, g);
    canvas.fillRoundRect(x, y, sz, sz, 4, c);
    char s[2] = {g, 0};
    if (sz >= 18) txtS(x + (sz - 12) / 2, y + (sz - 16) / 2, s, WHITE, 2);
    else          txtS(x + (sz - 6) / 2,  y + (sz - 8) / 2,  s, WHITE, 1);
  }

  void drawSkyObjects() {
    int m = themeMix;
    if (m > 90) {
      int vis = ((m - 90) * 255) / 165;
      for (int i = 0; i < NUM_STARS; i++) {
        float b = 0.5f + 0.5f * sinf(animT * (2.0f + (starPh[i] & 7) * 0.45f) + starPh[i]);
        int a = (int)(b * vis);
        int x = starX[i], y = starY[i];
        canvas.drawPixel(x, y, blend565(skyRow[y], STAR_C, a));
        if ((i & 3) == 0) {
          uint16_t c2 = blend565(skyRow[y], STAR_C, a / 2);
          canvas.drawPixel(x - 1, y, c2); canvas.drawPixel(x + 1, y, c2);
          canvas.drawPixel(x, y - 1, c2); canvas.drawPixel(x, y + 1, c2);
        }
      }
    }
    if (m < 235) {
      int sy = BASE_CELESTIAL_Y + (m * 40) / 255;
      int dayAmt = 255 - m;
      uint16_t sky = skyRow[sy];
      int gr = 14 + (int)(1.6f * sinf(animT * 1.5f));
      canvas.fillCircle(SUN_X, sy, gr + 3, blend565(sky, pal.sunGlow, (dayAmt * 60) / 255));
      canvas.fillCircle(SUN_X, sy, gr,     blend565(sky, pal.sunGlow, (dayAmt * 120) / 255));
      if (m < 160) {
        uint16_t rc = blend565(pal.sunCore, sky, (m * 255) / 160);
        for (int i = 0; i < 8; i++) {
          float a = rayRot + i * (PI / 4.0f);
          float ca = cosf(a), sa = sinf(a);
          int r1 = 11, r2 = 15 + (i & 1) * 3;
          canvas.drawLine(SUN_X + (int)(ca * r1), sy + (int)(sa * r1),
                          SUN_X + (int)(ca * r2), sy + (int)(sa * r2), rc);
        }
      }
      canvas.fillCircle(SUN_X, sy, 9, pal.sunCore);
    }
    if (m > 60) {
      int my = BASE_CELESTIAL_Y + ((255 - m) * 40) / 255;
      int vis = ((m - 60) * 255) / 195;
      uint16_t sky = skyRow[my];
      int h = 40 + (int)(10.0f * sinf(animT * 0.9f));
      canvas.fillCircle(MOON_X, my, 17, blend565(sky, HALO_C, (h * vis) / 510));
      canvas.fillCircle(MOON_X, my, 13, blend565(sky, HALO_C, (h * vis) / 255));
      drawCrescent(MOON_X, my, 10, 5, -3, 9, blend565(sky, MOON_C, vis));
    }
    for (int i = 0; i < 3; i++) drawCloud((int)cloudX[i], cloudY[i], cloudR[i], pal.cloud);
  }

  void drawHillLayer(int layer) {
    const uint8_t* top; uint16_t col, tcol, thi;
    if (layer == 0)      { top = topFar;  col = pal.farHill;  tcol = pal.farTree; thi = pal.farTreeHi; }
    else if (layer == 1) { top = topMid;  col = pal.midHill;  tcol = pal.midTree; thi = pal.midTreeHi; }
    else                 { top = topNear; col = pal.nearHill; tcol = pal.tree;    thi = pal.treeHi;    }
    uint16_t lower = blend565(col, BLACK, 50);
    uint16_t crest = blend565(col, pal.rim, 90);
    for (int x = 0; x < W; x++) {
      int t = top[x];
      int upper = imin(12, H - t);
      canvas.drawFastVLine(x, t, upper, col);
      if (H - t > upper) canvas.drawFastVLine(x, t + upper, H - t - upper, lower);
      canvas.drawPixel(x, t, crest);
    }
    if (layer == 2) for (int i = 0; i < NUM_GRASS; i++) canvas.drawFastVLine(grassX[i], grassY[i], 2, pal.grass);
    for (int i = 0; i < NUM_TREES; i++) {
      if (trees[i].layer != layer) continue;
      int x = trees[i].x;
      int base = top[x] + 2;
      if (trees[i].kind == 1) drawPine(x, base, trees[i].size, tcol, thi);
      else                    drawRoundTree(x, base, trees[i].size, tcol, thi);
    }
  }

  void drawClock(const struct tm &t) {
    int h12 = t.tm_hour % 12; if (h12 == 0) h12 = 12;
    char hb[3], mb[3], sb[3], db[24];
    snprintf(hb, sizeof(hb), "%02d", h12);
    snprintf(mb, sizeof(mb), "%02d", t.tm_min);
    snprintf(sb, sizeof(sb), "%02d", t.tm_sec);
    snprintf(db, sizeof(db), "%s %02d %s %d", DAYS[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon], t.tm_year + 1900);
    bool colonOn = ((millis() / 500) % 2) == 0;
    drawShadowText(4,  16, hb, 3, pal.txtMain, pal.txtShadow);
    if (colonOn) drawShadowText(40, 16, ":", 3, pal.txtMain, pal.txtShadow);
    drawShadowText(58, 16, mb, 3, pal.txtMain, pal.txtShadow);
    drawShadowText(98, 16, sb, 2, pal.txtAccent, pal.txtShadow);
    drawShadowText(104, 35, (t.tm_hour < 12) ? "AM" : "PM", 1, pal.txtDate, pal.txtShadow);
    drawShadowText(4, 42, db, 1, pal.txtDate, pal.txtShadow);
  }

  void renderScene() {
    for (int y = 0; y < SKY_H; y++) canvas.drawFastHLine(0, y, W, skyRow[y]);
    drawSkyObjects();
    drawHillLayer(0); drawHillLayer(1); drawHillLayer(2);
  }

  void sortEvents() {
    for (int i = 1; i < evCount; i++) {
      Event k = events[i]; long kk = evKey(k); int j = i - 1;
      while (j >= 0 && evKey(events[j]) > kk) { events[j + 1] = events[j]; j--; }
      events[j + 1] = k;
    }
  }
  int findEvent(const char* id) {
    for (int i = 0; i < evCount; i++) if (strcmp(events[i].id, id) == 0) return i;
    return -1;
  }
  void clampNav();
  void removeEventAt(int i) {
    if (i < 0 || i >= evCount) return;
    memmove(&events[i], &events[i + 1], sizeof(Event) * (evCount - i - 1));
    evCount--;
  }
  void saveEvents() {
    prefs.begin("ares", false);
    prefs.putUChar("evn", evCount);
    prefs.putUChar("evs", (uint8_t)sizeof(Event));
    if (evCount) prefs.putBytes("ev", events, sizeof(Event) * evCount); else prefs.remove("ev");
    prefs.end();
  }
  void loadEvents() {
    prefs.begin("ares", true);
    uint8_t n = prefs.getUChar("evn", 0), s = prefs.getUChar("evs", 0);
    if (n > 0 && n <= EVENTS_MAX && s == sizeof(Event) && prefs.getBytesLength("ev") == sizeof(Event) * n) {
      prefs.getBytes("ev", events, sizeof(Event) * n);
      evCount = n;
    }
    prefs.end();
    sortEvents();
  }
  bool parseEvent(JsonObjectConst o, Event& e) {
    const char* id = o["id"]; const char* title = o["title"];
    const char* ds = o["date"]; const char* ts = o["time"];
    if (!id || !title || !ds) return false;
    size_t il = strlen(id);
    if (il == 0 || il >= sizeof(e.id)) return false;
    int y, m, d, h = 0, mi = 0;
    if (sscanf(ds, "%d-%d-%d", &y, &m, &d) != 3) return false;
    if (ts && sscanf(ts, "%d:%d", &h, &mi) != 2) return false;
    if (y < 2000 || y > 2099 || m < 1 || m > 12 || d < 1 || d > dim(y, m)) return false;
    if (h < 0 || h > 23 || mi < 0 || mi > 59) return false;
    memset(&e, 0, sizeof(e));
    strlcpy(e.id, id, sizeof(e.id));
    copyClean(e.title, sizeof(e.title), title);
    if (!e.title[0]) return false;
    copyClean(e.cat,  sizeof(e.cat),  o["cat"]  | "");
    copyClean(e.desc, sizeof(e.desc), o["desc"] | "");
    e.year = y; e.mon = m; e.day = d; e.hour = h; e.min = mi;
    e.icon = o["icon"] | 0;
    return true;
  }
  bool upsertEvent(const Event& e) {
    int i = findEvent(e.id);
    if (i >= 0) { events[i] = e; return true; }
    if (evCount >= EVENTS_MAX) return false;
    events[evCount++] = e;
    return true;
  }
  int nextEventIdx() {
    if (!nowOk) return -1;
    long nk = nowKey();
    for (int i = 0; i < evCount; i++) if (evKey(events[i]) >= nk) return i;
    return -1;
  }
  void fmtCountdown(const Event& e, char* o, size_t n, bool full) {
    if (!nowOk) { snprintf(o, n, "--"); return; }
    long dd = daysFromCivil(e.year, e.mon, e.day) -
    daysFromCivil(nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday);
    if (dd < 0)       { snprintf(o, n, "PASSED"); return; }
    if (dd >= 2)      { if (full) snprintf(o, n, "%ld DAYS LEFT", dd); else snprintf(o, n, "%ld DAYS", dd); return; }
    if (dd == 1)      { snprintf(o, n, "TOMORROW"); return; }
    int mins = (e.hour * 60 + e.min) - (nowTm.tm_hour * 60 + nowTm.tm_min);
    if (mins < 0)         snprintf(o, n, "PASSED");
    else if (mins == 0)   snprintf(o, n, "NOW");
    else if (mins < 60)   snprintf(o, n, "IN %d MIN", mins);
    else                  snprintf(o, n, "IN %dH %02dM", mins / 60, mins % 60);
  }
  bool hasEventOn(int y, int m, int d) {
    for (int i = 0; i < evCount; i++) if (events[i].year == y && events[i].mon == m && events[i].day == d) return true;
    return false;
  }

  int unreadCount() { int c = 0; for (int i = 0; i < nCount; i++) if (!notifs[i].read) c++; return c; }

  void shiftNotifSel() {
    for (int i = 0; i < sp; i++) {
      if (navStack[i].id == SCREEN_NOTIF_DETAIL || (navStack[i].id == SCREEN_NOTIFICATIONS && navStack[i].a > 0)) navStack[i].a++;
    }
    if (cur.id == SCREEN_NOTIF_DETAIL || (cur.id == SCREEN_NOTIFICATIONS && cur.a > 0)) cur.a++;
  }
  int addNotif(const Notif& n) {
    for (int i = 0; i < nCount; i++) {
      if (strcmp(notifs[i].id, n.id) == 0) {
        if (strcmp(notifs[i].text, n.text) == 0) return 2;
        notifs[i] = n; notifs[i].read = false; needRedraw = true; return 1;
      }
    }
    for (int i = 0; i < nCount; i++) {
      if (!strcmp(notifs[i].app, n.app) && !strcmp(notifs[i].sender, n.sender) && !strcmp(notifs[i].text, n.text)) return 2;
    }
    if (nCount == NOTIF_MAX) nCount--;
    memmove(&notifs[1], &notifs[0], sizeof(Notif) * nCount);
    notifs[0] = n; nCount++;
    shiftNotifSel(); clampNav();
    needRedraw = true;
    return 0;
  }
  void removeNotifAt(int i) {
    if (i < 0 || i >= nCount) return;
    memmove(&notifs[i], &notifs[i + 1], sizeof(Notif) * (nCount - i - 1));
    nCount--;
  }
  int findNotif(const char* id) {
    for (int i = 0; i < nCount; i++) if (strcmp(notifs[i].id, id) == 0) return i;
    return -1;
  }

  void buzzerWrite(bool on) {
    buzzerOutputOn = on;
    digitalWrite(BUZZER_PIN, (on && buzzerEnabled) ? HIGH : LOW);
  }

  void stopBuzzer() {
    buzzerMode = BUZZER_IDLE;
    patternBeepIndex = 0;
    patternBeepCount = 0;
    buzzerNextChange = 0;
    buzzerWrite(false);
  }

  void triggerBeepPattern(uint8_t count, unsigned long onMs,
                          unsigned long gapMs, unsigned long now) {
    if (!buzzerEnabled || callAlertActive || count == 0) return;
    buzzerMode = BUZZER_PATTERN;
    patternBeepIndex = 0;
    patternBeepCount = count;
    patternOnMs = onMs;
    patternGapMs = gapMs;
    buzzerWrite(true);
    buzzerNextChange = now + patternOnMs;
  }

  void triggerNotificationBuzzer(unsigned long now) {
    triggerBeepPattern(2, NOTIF_BEEP_ON_MS, NOTIF_BEEP_GAP_MS, now);
  }

  void startCallBuzzer(unsigned long now) {
    if (!buzzerEnabled) { stopBuzzer(); return; }
    buzzerMode = BUZZER_CALL;
    patternBeepIndex = 0;
    buzzerWrite(true);
    buzzerNextChange = now + CALL_BEEP_ON_MS;
  }

  void buzzerUpdate(unsigned long now) {
    if (buzzerMode == BUZZER_IDLE || (long)(now - buzzerNextChange) < 0) return;

    if (buzzerMode == BUZZER_PATTERN) {
      if (buzzerOutputOn) {
        buzzerWrite(false);
        patternBeepIndex++;
        if (patternBeepIndex >= patternBeepCount) stopBuzzer();
        else buzzerNextChange = now + patternGapMs;
      } else {
        buzzerWrite(true);
        buzzerNextChange = now + patternOnMs;
      }
      return;
    }

    if (buzzerMode == BUZZER_CALL) {
      if (buzzerOutputOn) {
        buzzerWrite(false);
        buzzerNextChange = now + CALL_BEEP_OFF_MS;
      } else {
        buzzerWrite(true);
        buzzerNextChange = now + CALL_BEEP_ON_MS;
      }
    }
  }

  void loadSettings() {
    prefs.begin("ares", true);
    String t = prefs.getString("tok", "");
    buzzerEnabled = prefs.getBool("snd", true);
    uint32_t lt  = prefs.getULong("lt", 0);
    prefs.end();
    if (t.length() == 32) { strcpy(authToken, t.c_str()); paired = true; }
    if (lt > (uint32_t)time(nullptr) && lt < 4100000000UL) {
      struct timeval tv = { (time_t)lt, 0 }; settimeofday(&tv, NULL);
    }
  }
  void saveBuzzerSettings() {
    prefs.begin("ares", false);
    prefs.putBool("snd", buzzerEnabled);
    prefs.end();
  }
  bool pairingActive() { return pairUntil != 0 && (long)(pairUntil - millis()) > 0; }
  void startPairing() {
    snprintf(pairPin, sizeof(pairPin), "%06u", (unsigned)(esp_random() % 1000000UL));
    pairUntil = millis() + 120000UL; pairFails = 0; needRedraw = true;
  }
  bool constEq(const char* a, const char* b, size_t n) {
    uint8_t d = 0; for (size_t i = 0; i < n; i++) d |= (uint8_t)(a[i] ^ b[i]); return d == 0;
  }

  void sendJson(int code, const JsonDocument& doc) {
    String o; serializeJson(doc, o); server.send(code, "application/json", o);
  }
  void sendErr(int code, const char* err, const char* msg) {
    JsonDocument d; d["ok"] = false; d["error"] = err; d["message"] = msg; sendJson(code, d);
  }
  bool checkAuth() {
    if (!paired) { sendErr(401, "not_paired", "Pair the app first"); return false; }
    String t = server.header("X-ARES-Token");
    if (t.length() != 32 || !constEq(t.c_str(), authToken, 32)) { sendErr(401, "bad_token", "Invalid token"); return false; }
    lastAppSeen = millis(); appSeenOnce = true;
    return true;
  }
  bool parseBody(JsonDocument& doc) {
    String b = server.arg("plain");
    if (b.length() == 0)        { sendErr(400, "empty_body", "JSON body required"); return false; }
    if (b.length() > MAX_BODY)  { sendErr(413, "too_large", "Body too large"); return false; }
    DeserializationError e = deserializeJson(doc, b, DeserializationOption::NestingLimit(6));
    if (e) { sendErr(400, "bad_json", e.c_str()); return false; }
    return true;
  }
  void evToJson(JsonObject o, const Event& e) {
    char b[12];
    o["id"] = e.id; o["title"] = e.title;
    snprintf(b, sizeof(b), "%04u-%02u-%02u", e.year, e.mon, e.day); o["date"] = b;
    snprintf(b, sizeof(b), "%02u:%02u", e.hour, e.min);             o["time"] = b;
    o["cat"] = e.cat; o["icon"] = e.icon; o["desc"] = e.desc;
  }

  void hHello() {
    JsonDocument d; d["ok"] = true; d["device"] = "ARES"; d["fw"] = FW_VERSION; d["api"] = 1;
    d["paired"] = paired; d["pairing"] = pairingActive();
    sendJson(200, d);
  }
  void hPair() {
    if (!pairingActive()) { sendErr(403, "pairing_closed", "Start pairing on the device"); return; }
    JsonDocument doc; if (!parseBody(doc)) return;
    const char* pin = doc["pin"] | "";
    if (strlen(pin) != 6 || !constEq(pin, pairPin, 6)) {
      triggerBeepPattern(1, 450, 0, millis());
      if (++pairFails >= 3) { pairUntil = 0; needRedraw = true; sendErr(429, "too_many_attempts", "Pairing closed"); return; }
      sendErr(401, "bad_pin", "Wrong PIN"); return;
    }
    for (int i = 0; i < 16; i++) { uint8_t r = esp_random() & 0xFF; sprintf(&authToken[i * 2], "%02x", r); }
    authToken[32] = 0; paired = true; pairUntil = 0;
    prefs.begin("ares", false); prefs.putString("tok", authToken); prefs.end();
    lastAppSeen = millis(); appSeenOnce = true;
    triggerBeepPattern(2, 100, 120, millis());
    needRedraw = true;
    JsonDocument d; d["ok"] = true; d["token"] = authToken; d["device"] = "ARES"; sendJson(200, d);
  }
  void hUnpair() {
    if (!checkAuth()) return;
    authToken[0] = 0; paired = false; appSeenOnce = false;
    prefs.begin("ares", false); prefs.remove("tok"); prefs.end();
    needRedraw = true;
    JsonDocument d; d["ok"] = true; sendJson(200, d);
  }
  void hPing() {
    if (!checkAuth()) return;
    JsonDocument d; d["ok"] = true; d["t"] = (uint32_t)time(nullptr); sendJson(200, d);
  }
  void hStatus() {
    if (!checkAuth()) return;
    JsonDocument d; d["ok"] = true; d["device"] = "ARES"; d["fw"] = FW_VERSION;
    d["uptime"] = (uint32_t)(millis() / 1000); d["rssi"] = WiFi.RSSI(); d["heap"] = ESP.getFreeHeap();
    d["epoch"] = (uint32_t)time(nullptr); d["ntp"] = timeSynced;
    d["events"] = evCount; d["notifs"] = nCount; d["unread"] = unreadCount();
    d["sound"] = buzzerEnabled; d["volume"] = 0;
    sendJson(200, d);
  }

void hCallIncoming() {
  if (!checkAuth()) return;

  JsonDocument d;
  if (!parseBody(d)) return;

  String name = d["name"] | "Unknown caller";
  String number = d["number"] | "";

  name.trim();
  number.trim();

  if (name.length() > 60) name = name.substring(0, 60);
  if (number.length() > 32) number = number.substring(0, 32);

  callCallerName = name.length() ? name : "Unknown caller";
  callCallerNumber = number;
  callAlertActive = true;
  callAlertSince = millis();
  startCallBuzzer(callAlertSince);
  needRedraw = true;

  JsonDocument out;
  out["ok"] = true;
  sendJson(200, out);
}

void hCallAction() {
  if (!checkAuth()) return;
  JsonDocument out;
  out["ok"] = true;
  out["action"] = "none";
  sendJson(200, out);
}

void hCallDismiss() {
  if (!checkAuth()) return;

  callAlertActive = false;
  stopBuzzer();
  callCallerName = "";
  callCallerNumber = "";
  needRedraw = true;

  JsonDocument out;
  out["ok"] = true;
  sendJson(200, out);
}
  void hTime() {
    if (!checkAuth()) return;
    JsonDocument doc; if (!parseBody(doc)) return;
    uint32_t ep = doc["epoch"].as<uint32_t>();
    if (ep < 1700000000UL || ep > 4100000000UL) { sendErr(400, "bad_epoch", "epoch out of range"); return; }
    bool apply = !timeSynced;
    if (apply) { struct timeval tv = { (time_t)ep, 0 }; settimeofday(&tv, NULL); timeTrusted = true; needRedraw = true; }
    JsonDocument d; d["ok"] = true; d["applied"] = apply; sendJson(200, d);
  }
  void hConfigGet() {
    if (!checkAuth()) return;
    JsonDocument d; d["ok"] = true; d["sound"] = buzzerEnabled; d["volume"] = 0; sendJson(200, d);
  }
  void hConfigPost() {
    if (!checkAuth()) return;
    JsonDocument doc; if (!parseBody(doc)) return;
    if (doc["sound"].is<bool>()) {
      buzzerEnabled = doc["sound"].as<bool>();
      if (!buzzerEnabled) stopBuzzer();
    }

    saveBuzzerSettings();
    JsonDocument d; d["ok"] = true; d["sound"] = buzzerEnabled; d["volume"] = 0; sendJson(200, d);
  }
  void hEventsGet() {
    if (!checkAuth()) return;
    JsonDocument d; d["ok"] = true; d["count"] = evCount;
    JsonArray a = d["events"].to<JsonArray>();
    for (int i = 0; i < evCount; i++) evToJson(a.add<JsonObject>(), events[i]);
    sendJson(200, d);
  }
  void hEventsSync() {
    if (!checkAuth()) return;
    JsonDocument doc; if (!parseBody(doc)) return;
    JsonArrayConst arr = doc["events"];
    if (arr.isNull()) { sendErr(400, "missing_events", "events array required"); return; }
    bool replace = strcmp(doc["mode"] | "merge", "replace") == 0;
    Event tmp; int bad = 0;
    for (JsonVariantConst v : arr) {
      JsonObjectConst o = v.as<JsonObjectConst>();
      if (o["del"] | false) continue;
      if (!parseEvent(o, tmp)) bad++;
    }
    if (replace && bad) { sendErr(422, "invalid_event", "replace aborted: invalid event(s)"); return; }
    if (replace) evCount = 0;
    int acc = 0, rej = bad;
    for (JsonVariantConst v : arr) {
      JsonObjectConst o = v.as<JsonObjectConst>();
      if (o["del"] | false) {
        const char* id = o["id"];
        if (id) { int i = findEvent(id); if (i >= 0) removeEventAt(i); acc++; }
        continue;
      }
      if (!parseEvent(o, tmp)) continue;
      if (upsertEvent(tmp)) acc++; else rej++;
    }
    sortEvents(); saveEvents(); clampNav(); needRedraw = true;
    JsonDocument d; d["ok"] = true; d["count"] = evCount; d["accepted"] = acc; d["rejected"] = rej;
    sendJson(200, d);
  }
  void hEventDelete() {
    if (!checkAuth()) return;
    String id = server.arg("id");
    int i = findEvent(id.c_str());
    if (i < 0) { sendErr(404, "not_found", "No such event"); return; }
    removeEventAt(i); saveEvents(); clampNav(); needRedraw = true;
    JsonDocument d; d["ok"] = true; d["count"] = evCount; sendJson(200, d);
  }
  void hNotifGet() {
    if (!checkAuth()) return;
    JsonDocument d; d["ok"] = true; d["count"] = nCount; d["unread"] = unreadCount();
    JsonArray a = d["notifications"].to<JsonArray>();
    for (int i = 0; i < nCount; i++) {
      JsonObject o = a.add<JsonObject>();
      o["id"] = notifs[i].id; o["app"] = notifs[i].app; o["sender"] = notifs[i].sender;
      o["text"] = notifs[i].text; o["ts"] = notifs[i].ts; o["read"] = notifs[i].read;
    }
    sendJson(200, d);
  }
  void hNotifPost() {
    if (!checkAuth()) return;
    JsonDocument doc; if (!parseBody(doc)) return;
    const char* app = doc["app"] | ""; const char* text = doc["text"] | "";
    if (!app[0] || !text[0]) { sendErr(400, "missing_fields", "app and text required"); return; }
    Notif n; memset(&n, 0, sizeof(n));
    copyClean(n.app, sizeof(n.app), app);
    copyClean(n.sender, sizeof(n.sender), doc["sender"] | "");
    copyClean(n.text, sizeof(n.text), text);
    const char* id = doc["id"] | "";
    if (id[0]) copyClean(n.id, sizeof(n.id), id);
    else {
      uint32_t h = 2166136261UL;
      const char* parts[3] = {n.app, n.sender, n.text};
      for (int p = 0; p < 3; p++) for (const char* c = parts[p]; *c; c++) { h ^= (uint8_t)*c; h *= 16777619UL; }
      snprintf(n.id, sizeof(n.id), "h%08lx", (unsigned long)h);
    }
    uint32_t ts = doc["ts"].as<uint32_t>();
    if (ts < 1700000000UL || ts > 4100000000UL) ts = (uint32_t)time(nullptr);
    n.ts = ts; n.read = false;
    int r = addNotif(n);
    if (r == 0 && !callAlertActive) triggerNotificationBuzzer(millis());
    JsonDocument d; d["ok"] = true; d["result"] = (r == 0) ? "new" : (r == 1 ? "updated" : "duplicate");
    d["count"] = nCount; sendJson(200, d);
  }
  void hNotifRead() {
    if (!checkAuth()) return;
    JsonDocument doc; if (!parseBody(doc)) return;
    int i = findNotif(doc["id"] | "");
    if (i < 0) { sendErr(404, "not_found", "No such notification"); return; }
    notifs[i].read = true; needRedraw = true;
    JsonDocument d; d["ok"] = true; sendJson(200, d);
  }
  void hNotifDelete() {
    if (!checkAuth()) return;
    if (server.hasArg("id")) {
      String id = server.arg("id"); int i = findNotif(id.c_str());
      if (i < 0) { sendErr(404, "not_found", "No such notification"); return; }
      removeNotifAt(i);
    } else nCount = 0;
    clampNav(); needRedraw = true;
    JsonDocument d; d["ok"] = true; d["count"] = nCount; sendJson(200, d);
  }
  void hNotFound() { sendErr(404, "not_found", "Unknown endpoint"); }

  void setupServer() {
    static const char* hk[] = {"X-ARES-Token"};
    server.collectHeaders(hk, 1);
    server.on("/api/hello",  HTTP_GET,  hHello);
    server.on("/api/pair",   HTTP_POST, hPair);
    server.on("/api/unpair", HTTP_POST, hUnpair);
    server.on("/api/ping",   HTTP_GET,  hPing);
    server.on("/api/status", HTTP_GET,  hStatus);
    server.on("/api/time",   HTTP_POST, hTime);
    server.on("/api/config", HTTP_GET,  hConfigGet);
    server.on("/api/config", HTTP_POST, hConfigPost);
    server.on("/api/events",      HTTP_GET,    hEventsGet);
    server.on("/api/events",      HTTP_DELETE, hEventDelete);
    server.on("/api/events/sync", HTTP_POST,   hEventsSync);
    server.on("/api/notifications",      HTTP_GET,    hNotifGet);
    server.on("/api/notifications",      HTTP_POST,   hNotifPost);
    server.on("/api/notifications",      HTTP_DELETE, hNotifDelete);
    server.on("/api/notifications/read", HTTP_POST,   hNotifRead);
    server.on("/api/call/incoming", HTTP_POST, hCallIncoming);
    server.on("/api/call/action",   HTTP_GET,  hCallAction);
    server.on("/api/call/dismiss",  HTTP_POST, hCallDismiss);
    server.onNotFound(hNotFound);
  }

  void startMdns() {
    MDNS.end();
    if (MDNS.begin(DEVICE_HOST)) { MDNS.addService("http", "tcp", 80); MDNS.addService("ares", "tcp", 80); }
  }
  void updateNetwork(unsigned long now) {
    bool up = (WiFi.status() == WL_CONNECTED);
    if (up != wasUp) {
      if (up) triggerBeepPattern(2, 100, 120, now);
      else    triggerBeepPattern(3, 100, 120, now);
    }
    if (up && !ntpStarted) { configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
    if (up && !netStarted) { startMdns(); setupServer(); server.begin(); netStarted = true; }
    else if (up && !wasUp && netStarted) startMdns();
    wasUp = up;
    if (!up && now - lastWifiTry >= WIFI_RETRY_MS) { lastWifiTry = now; WiFi.begin(WIFI_SSID, WIFI_PASS); }
    bool l = linkOk();
    if (l != lastLink) { lastLink = l; needRedraw = true; }
  }

  void qPush(uint8_t b) { uint8_t n = (qHead + 1) & 7; if (n != qTail) { btnQ[qHead] = b; qHead = n; } }
  bool qPop(uint8_t& b) { if (qHead == qTail) return false; b = btnQ[qTail]; qTail = (qTail + 1) & 7; return true; }
  void pollButtons(unsigned long now) {
    for (int i = 0; i < B_COUNT; i++) {
      Btn& b = btns[i];
      bool r = (digitalRead(b.pin) == LOW);
      if (r != b.raw) { b.raw = r; b.tChange = now; }
      else if (b.raw != b.stable && now - b.tChange >= DEBOUNCE_MS) {
        b.stable = b.raw;
        if (b.stable) { qPush(i); b.tNextRep = now + REPEAT_DELAY_MS; }
      } else if (b.stable && b.repeatable && REPEAT_ENABLED && (long)(now - b.tNextRep) >= 0) {
        qPush(i); b.tNextRep = now + REPEAT_RATE_MS;
      }
    }
  }

  void navGo(Screen s, int a, int b) {
    if (sp < NAV_DEPTH) navStack[sp++] = cur;
    else { memmove(navStack, navStack + 1, sizeof(NavState) * (NAV_DEPTH - 1)); navStack[NAV_DEPTH - 1] = cur; }
    cur.id = s; cur.a = a; cur.b = b; needRedraw = true;
  }
  void navBack() {
    if (sp > 0) { cur = navStack[--sp]; needRedraw = true; }
    else if (cur.id != SCREEN_HOME) { cur.id = SCREEN_HOME; cur.a = 0; cur.b = 0; needRedraw = true; }
  }
  void navHome() { sp = 0; cur.id = SCREEN_HOME; cur.a = 0; cur.b = 0; needRedraw = true; }

  void fixTop(int sel, int16_t& top, int rows, int n) {
    if (sel < top) top = sel;
    if (sel >= top + rows) top = sel - rows + 1;
    if (top > n - rows) top = n - rows;
    if (top < 0) top = 0;
  }
  void clampOne(NavState& s) {
    if (s.id == SCREEN_NOTIFICATIONS || s.id == SCREEN_NOTIF_DETAIL) {
      if (s.a >= nCount) s.a = nCount - 1; if (s.a < 0) s.a = 0;
      if (s.id == SCREEN_NOTIFICATIONS) fixTop(s.a, s.b, 3, nCount);
    } else if (s.id == SCREEN_EVENTS || s.id == SCREEN_EVENT_DETAIL) {
      if (s.a >= evCount) s.a = evCount - 1; if (s.a < 0) s.a = 0;
      if (s.id == SCREEN_EVENTS) fixTop(s.a, s.b, 3, evCount);
    }
  }
  void clampNav() {
    for (int i = 0; i < sp; i++) clampOne(navStack[i]);
    clampOne(cur);
    if (cur.id == SCREEN_NOTIF_DETAIL && nCount == 0) navBack();
    if (cur.id == SCREEN_EVENT_DETAIL && evCount == 0) navBack();
  }

  const Page PG_DEVICE[] = {
    {"ABOUT DEVICE", false, {"ARES is a desk", "companion built on", "an ESP32. It shows", "a live nature clock,",
      "phone notifications,", "event countdowns", "and a calendar.", "", "Works fully offline", "for time & calendar."}},
      {"HARDWARE", false, {"^MCU", "ESP32 WROOM", "^DISPLAY", "ST7735 1.8in 128x160", "^INPUT / AUDIO",
        "6 buttons, active buzzer", "^LINK", "Wi-Fi + local HTTP", "^FIRMWARE", "v" FW_VERSION}}
  };
  const Page PG_CONNECT[] = {
    {"WI-FI", false, {"ARES joins Wi-Fi in", "station mode. Set", "WIFI_SSID/WIFI_PASS", "in the firmware, or",
      "use your phone's", "hotspot (2.4 GHz).", "ARES reconnects on", "its own if the link", "drops."}},
      {"PAIR THE APP", false, {"1 Use the same Wi-Fi", "  as your phone", "2 Open the ARES app", "3 Go to the Pair page",
        "  (next page), press", "  OK on ARES", "4 Enter the 6-digit", "  PIN in the app", "PIN valid for 2 min."}},
        {"STATUS", false, {"!CONNECTED", "  Wi-Fi up and the", "  app is reachable.", "!DISCONNECTED",
          "  Wi-Fi down or app", "  not seen for 45s.", "Fix: check hotspot,", "same network, app", "open, then re-pair."}},
          {"PAIR PHONE", true, {}}
  };
  const Page PG_USE[] = {
    {"BUTTONS", false, {"UP/DN  move/scroll", "L/R    page/month", "OK     open/select", "BACK   go back",
      "Hold UP/DN/L/R to", "repeat movement.", "OK on HOME opens", "the main menu."}},
      {"SCREENS", false, {"HOME: clock, date,", "status, next event.", "NOTIFS: OK = detail", "EVENTS: OK = detail",
        "CALENDAR: L/R month", " UP/DN day, OK info", "ABOUT: UP/DN pick,", " OK open, BACK exit"}},
        {"OFFLINE", false, {"Home, calendar and", "About work offline.", "Saved events stay", "after reboot.",
          "Notifications stay", "until reboot or the", "app clears them.", "New data needs the", "phone app online."}}
  };
  const Page PG_DEV[] = {
    {"DEVELOPER", false, {"!Abishek A.", "^ROLE", "Embedded systems & IoT",
      "^INTERESTS", "Firmware development,", "connected devices,", "hardware integration", "and product design."}},
    {"ABOUT ABISHEK", false, {"Building practical", "electronics projects", "with embedded tech,", "IoT and software.",
      "ARES is a personal", "desk companion made", "to explore useful", "connected experiences."}},
    {"TECH & CREDITS", false, {"^CREATED BY", "Abishek A.", "^STUDIO", "TechDudes Studio",
      "^FIRMWARE", "ESP32 + Arduino C++", "^LIBRARIES", "Adafruit, ArduinoJson", "QRCode contributors."}}
  };
  const Page PG_STUDIO[] = {
    {"TECHDUDES", false, {"!TechDudes", "Independent tech", "studio developing", "electronics, embedded", "and IoT solutions.",
      "", "Turning concepts", "into working builds", "through design,", "prototyping and code."}}
  };
  const Page PG_CONTACT[] = {
    {"EMAIL", false, {"^EMAIL", "YOUR_EMAIL", "example.com", "", "^WEBSITE",
      "YOUR_WEBSITE", "ADD_YOUR_URL"}},
    {"SOCIAL LINKS", false, {"^GITHUB", "YOUR_GITHUB", "USERNAME", "", "^LINKEDIN",
      "YOUR_LINKEDIN", "PROFILE_URL"}}
  };
  #define NP(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))
  const Section SECTIONS[] = {
    {"About Device",    K_TEXT,   PG_DEVICE,  NP(PG_DEVICE)},
    {"How to Connect",  K_TEXT,   PG_CONNECT, NP(PG_CONNECT)},
    {"How to Use",      K_TEXT,   PG_USE,     NP(PG_USE)},
    {"Developer",       K_TEXT,   PG_DEV,     NP(PG_DEV)},
    {"Studio: TechDudes", K_TEXT, PG_STUDIO,  NP(PG_STUDIO)},
    {"Companion App",   K_QR_APP, nullptr,    0},
    {"Contact",         K_TEXT,   PG_CONTACT, NP(PG_CONTACT)}
  };
  #define NUM_SECTIONS NP(SECTIONS)

  bool onDynPage() {
    return cur.id == SCREEN_ABOUT_PAGE && SECTIONS[cur.a].kind == K_TEXT &&
    SECTIONS[cur.a].pages[cur.b].dyn;
  }

  void shuffleDailyQuotes() {
    for (uint16_t i = 0; i < DAILY_QUOTE_COUNT; i++) dailyQuoteOrder[i] = i;
    for (int i = DAILY_QUOTE_COUNT - 1; i > 0; i--) {
      int j = esp_random() % (i + 1);
      uint16_t t = dailyQuoteOrder[i]; dailyQuoteOrder[i] = dailyQuoteOrder[j]; dailyQuoteOrder[j] = t;
    }
  }

  bool validDailyQuoteOrder() {
    bool seen[366] = {};
    for (uint16_t i = 0; i < DAILY_QUOTE_COUNT; i++) {
      if (dailyQuoteOrder[i] >= DAILY_QUOTE_COUNT || seen[dailyQuoteOrder[i]]) return false;
      seen[dailyQuoteOrder[i]] = true;
    }
    return true;
  }

  void saveDailyQuoteState() {
    prefs.begin("ares", false);
    prefs.putBytes("qord", dailyQuoteOrder, sizeof(dailyQuoteOrder));
    prefs.putUShort("qpos2", dailyQuotePos);
    prefs.putLong("qday", dailyQuoteDay);
    prefs.end();
  }

  void updateDailyQuote() {
    if (!nowOk) return;
    long today = daysFromCivil(nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday);
    if (!dailyQuoteReady) {
      prefs.begin("ares", true);
      size_t got = prefs.getBytes("qord", dailyQuoteOrder, sizeof(dailyQuoteOrder));
      dailyQuotePos = prefs.getUShort("qpos2", 0);
      dailyQuoteDay = prefs.getLong("qday", -1);
      prefs.end();
      if (got != sizeof(dailyQuoteOrder) || !validDailyQuoteOrder() || dailyQuotePos >= DAILY_QUOTE_COUNT) {
        shuffleDailyQuotes();
        dailyQuotePos = esp_random() % DAILY_QUOTE_COUNT;
        dailyQuoteDay = today;
        dailyQuoteReady = true;
        saveDailyQuoteState();
        return;
      }
      dailyQuoteReady = true;
    }
    if (dailyQuoteDay != today) {
      dailyQuotePos++;
      if (dailyQuotePos >= DAILY_QUOTE_COUNT) {
        uint16_t previous = dailyQuoteOrder[DAILY_QUOTE_COUNT - 1];
        shuffleDailyQuotes();
        if (dailyQuoteOrder[0] == previous) {
          uint16_t t = dailyQuoteOrder[0]; dailyQuoteOrder[0] = dailyQuoteOrder[1]; dailyQuoteOrder[1] = t;
        }
        dailyQuotePos = 0;
      }
      dailyQuoteDay = today;
      saveDailyQuoteState();
    }
  }

  void drawDailyQuote() {
    if (!dailyQuoteReady) return;
    const char* q = DAILY_QUOTES[dailyQuoteOrder[dailyQuotePos]];

    drawShadowText(25, 92, "DAILY THOUGHT", 1, pal.txtAccent, pal.txtShadow);
    char line[20]; int x = 8, y = 102, n = 0, lines = 0;
    while (*q && lines < 3) {
      while (*q == ' ') q++;
      const char* word = q; int wl = 0;
      while (q[wl] && q[wl] != ' ') wl++;
      if (wl == 0) break;
      if (n && n + 1 + wl > 18) { line[n] = 0; drawShadowText(x, y, line, 1, pal.txtMain, pal.txtShadow); y += 8; lines++; n = 0; }
      if (wl > 18) wl = 18;
      if (n) line[n++] = ' ';
      memcpy(line + n, word, wl); n += wl; q += wl;
    }
    if (n && lines < 3) { line[n] = 0; drawShadowText(x, y, line, 1, pal.txtMain, pal.txtShadow); }
  }

  void drawHomeOverlay() {
    drawHeader(true);
    updateDailyQuote();
    drawDailyQuote();

    int u = unreadCount();
    uint16_t ec = u ? pal.txtAccent : pal.txtDate;
    canvas.drawRect(99, 43, 12, 8, pal.txtShadow);
    canvas.drawRect(98, 42, 12, 8, ec);
    canvas.drawLine(98, 42, 104, 47, ec); canvas.drawLine(109, 42, 104, 47, ec);
    if (u) {
      canvas.fillCircle(110, 43, 3, ui.bad);
      char b[3]; if (u > 9) strcpy(b, "9+"); else { b[0] = '0' + u; b[1] = 0; }
      drawShadowText(115, 43, b, 1, pal.txtMain, pal.txtShadow);
    }

    canvas.fillRoundRect(3, 138, 122, 21, 4, ui.hdr);
    canvas.drawRoundRect(3, 138, 122, 21, 4, ui.line);
    int ni = nextEventIdx();
    if (ni < 0) {
      txtC(145, "No upcoming events", ui.dim);
    } else {
      const Event& e = events[ni];
      char cd[20], l2[24];
      fmtCountdown(e, cd, sizeof(cd), false);
      snprintf(l2, sizeof(l2), "%02u %s %s", e.day, MONTHS[e.mon - 1], cd);
      txtFit(8, 141, 18, e.title, WHITE);
      txtFit(8, 150, 18, l2, ui.accent);
    }
  }

  void drawMenu() {
    canvas.fillScreen(ui.bg); drawHeader(false); drawTitle("MAIN MENU", nullptr);
    static const char* L[6] = {"Notifications", "Event Countdown", "Calendar", "Connect", "About ARES", "Home"};
    int u = unreadCount();
    for (int i = 0; i < 6; i++) {
      int y = 31 + i * 19; bool s = (i == cur.a);
      canvas.fillRoundRect(3, y, 122, 17, 4, s ? ui.sel : ui.panel);
      if (s) canvas.drawRoundRect(3, y, 122, 17, 4, ui.accent);
      drawMenuIcon(i, 10, y + 1, s ? WHITE : ui.accent, s ? ui.sel : ui.panel);
      txt(30, y + 5, L[i], s ? WHITE : ui.dim);
      if (i == 0 && u > 0) {
        canvas.fillCircle(112, y + 10, 6, ui.bad);
        char b[3]; if (u > 9) strcpy(b, "9+"); else { b[0] = '0' + u; b[1] = 0; }
        txt(112 - textW(b, 1) / 2, y + 5, b, WHITE);
      }
    }
  }

  void drawScrollbar(int n, int top, int rows) {
    if (n <= rows) return;
    int trackH = 108, h = imax(8, trackH * rows / n);
    int y = 31 + (trackH - h) * top / (n - rows);
    canvas.fillRect(125, 31, 2, trackH, ui.panel);
    canvas.fillRect(125, y, 2, h, ui.accent);
  }

  void fmtTs(uint32_t ts, char* o, size_t n) {
    if (ts < 1700000000UL) { snprintf(o, n, "--:--"); return; }
    time_t tt = ts; struct tm lt; localtime_r(&tt, &lt);
    char b[12]; fmt12(lt.tm_hour, lt.tm_min, b, sizeof(b));
    snprintf(o, n, "%s %02d %s", b, lt.tm_mday, MONTHS[lt.tm_mon]);
  }

  void drawNotifList() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    char r[12]; snprintf(r, sizeof(r), "%d/%d", nCount ? cur.a + 1 : 0, nCount);
    drawTitle("NOTIFICATIONS", r);
    if (nCount == 0) {
      txtC(66, "No notifications", WHITE);
      txtC(82, "Approved apps appear", ui.dim);
      txtC(92, "here while the phone", ui.dim);
      txtC(102, "app is connected.", ui.dim);
      drawFooter(nullptr, "BACK");
      return;
    }
    for (int k = 0; k < 3; k++) {
      int idx = cur.b + k; if (idx >= nCount) break;
      const Notif& n = notifs[idx];
      int y = 31 + k * 36; bool s = (idx == cur.a);
      canvas.fillRoundRect(3, y, 120, 34, 4, s ? ui.sel : ui.panel);
      if (s) canvas.drawRoundRect(3, y, 120, 34, 4, ui.accent);
      drawBadge(7, y + 8, 18, n.app);
      txtFit(29, y + 4, 13, n.app, ui.accent);
      if (!n.read) canvas.fillCircle(114, y + 8, 3, ui.warn);
      if (n.sender[0]) { txtFit(29, y + 14, 15, n.sender, WHITE); txtFit(29, y + 24, 15, n.text, ui.dim); }
      else             { txtFit(29, y + 14, 15, n.text, WHITE); }
    }
    drawScrollbar(nCount, cur.b, 3);
    char f[16]; snprintf(f, sizeof(f), "%d UNREAD", unreadCount());
    drawFooter(f, "OK:VIEW");
  }

  void drawNotifDetail() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    if (cur.a >= nCount) return;
    const Notif& n = notifs[cur.a];
    char r[12]; snprintf(r, sizeof(r), "%d/%d", cur.a + 1, nCount);
    char t[16]; fitText(t, sizeof(t), n.app, 13);
    drawTitle(t, r);
    drawBadge(4, 32, 18, n.app);
    txtFit(28, 33, 16, n.sender[0] ? n.sender : n.app, WHITE);
    char tb[24]; fmtTs(n.ts, tb, sizeof(tb)); txt(28, 43, tb, ui.dim);
    canvas.drawFastHLine(4, 54, W - 8, ui.panel);
    char L[17][24];
    int total = wrapText(n.text, 20, L, 17);
    int vis = 9, maxTop = total > vis ? total - vis : 0;
    if (cur.b > maxTop) cur.b = maxTop;
    if (cur.b < 0) cur.b = 0;
    for (int i = 0; i < vis && cur.b + i < total; i++) txt(4, 58 + i * 10, L[cur.b + i], WHITE);
    if (cur.b > 0)      canvas.fillTriangle(121, 62, 125, 62, 123, 58, ui.accent);
    if (cur.b < maxTop) canvas.fillTriangle(121, 140, 125, 140, 123, 144, ui.accent);
    drawFooter("OK:DELETE", "BACK:KEEP");
  }

  void drawEventList() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    char r[8]; snprintf(r, sizeof(r), "%d", evCount);
    drawTitle("EVENT COUNTDOWN", r);
    if (evCount == 0) {
      txtC(66, "No events", WHITE);
      txtC(82, "Create events in", ui.dim);
      txtC(92, "the ARES phone app.", ui.dim);
      drawFooter(nullptr, "BACK");
      return;
    }
    long nk = nowOk ? nowKey() : 0;
    for (int k = 0; k < 3; k++) {
      int idx = cur.b + k; if (idx >= evCount) break;
      const Event& e = events[idx];
      int y = 31 + k * 36; bool s = (idx == cur.a);
      bool past = nowOk && evKey(e) < nk;
      canvas.fillRoundRect(3, y, 120, 34, 4, s ? ui.sel : ui.panel);
      if (s) canvas.drawRoundRect(3, y, 120, 34, 4, ui.accent);
      txtFit(8, y + 4, 18, e.title, past ? ui.dim : WHITE);
      char d[28]; snprintf(d, sizeof(d), "%02u %s %u  %02u:%02u", (unsigned)e.day, MONTHS[e.mon - 1],
                           (unsigned)e.year, (unsigned)e.hour, (unsigned)e.min);
      txt(8, y + 14, d, ui.dim);
      char cd[20]; fmtCountdown(e, cd, sizeof(cd), true);
      txt(8, y + 24, cd, past ? ui.dim : ui.accent);
    }
    drawScrollbar(evCount, cur.b, 3);
    drawFooter(nullptr, "OK:DETAIL");
  }

  void drawEventDetail() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    if (cur.a >= evCount) return;
    const Event& e = events[cur.a];
    char r[12]; snprintf(r, sizeof(r), "%d/%d", cur.a + 1, evCount);
    drawTitle("EVENT", r);
    char L[3][24]; int nl = wrapText(e.title, 20, L, 2);
    for (int i = 0; i < nl; i++) txt(4, 32 + i * 10, L[i], WHITE);
    canvas.drawFastHLine(4, 54, W - 8, ui.panel);
    char b[32];
    snprintf(b, sizeof(b), "%s %02u %s %u", DAYS[dowOf(e.year, e.mon, e.day)], (unsigned)e.day, MONTHS[e.mon - 1], (unsigned)e.year);
    txt(4, 58, b, ui.accent);
    fmt12(e.hour, e.min, b, sizeof(b)); txt(4, 69, b, WHITE);
    bool past = nowOk && evKey(e) < nowKey();
    char cd[20]; fmtCountdown(e, cd, sizeof(cd), false);
    txtCS(84, cd, past ? ui.dim : ui.accent, 2);
    if (e.cat[0]) { snprintf(b, sizeof(b), "CAT: %s", e.cat); txtFit(4, 106, 20, b, ui.dim); }
    int dl = wrapText(e.desc, 20, L, 3);
    for (int i = 0; i < dl; i++) txt(4, 118 + i * 10, L[i], WHITE);
    drawFooter("<>:EVENT", nullptr);
  }

  void drawCalendar() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    char mb[24]; snprintf(mb, sizeof(mb), "%s %d", MONTHS_FULL[calM - 1], calY);
    txtC(18, mb, WHITE); txt(5, 18, "<", ui.accent); txtR(W - 5, 18, ">", ui.accent);
    static const char* WD[7] = {"SU","MO","TU","WE","TH","FR","SA"};
    for (int c = 0; c < 7; c++) txt(1 + c * 18 + 3, 31, WD[c], c == 0 ? ui.bad : ui.accent);
    canvas.drawFastHLine(2, 40, W - 4, ui.panel);
    int first = dowOf(calY, calM, 1), nd = dim(calY, calM);
    int ty = nowOk ? nowTm.tm_year + 1900 : -1, tmo = nowOk ? nowTm.tm_mon + 1 : -1, td = nowOk ? nowTm.tm_mday : -1;
    for (int d = 1; d <= nd; d++) {
      int idx = first + d - 1, row = idx / 7, col = idx % 7;
      int cx = 1 + col * 18, cy = 42 + row * 16;
      bool isToday = (calY == ty && calM == tmo && d == td);
      if (isToday) canvas.fillRoundRect(cx + 1, cy, 16, 15, 3, ui.accent);
      if (d == calD) canvas.drawRoundRect(cx, cy - 1, 18, 17, 3, WHITE);
      char b[4]; snprintf(b, sizeof(b), "%d", d);
      uint16_t c = isToday ? ui.hdr : (col == 0 ? ui.bad : WHITE);
      txt(cx + (18 - textW(b, 1)) / 2, cy + 4, b, c);
      if (hasEventOn(calY, calM, d)) canvas.fillRect(cx + 8, cy + 12, 2, 2, isToday ? ui.hdr : ui.warn);
    }
    char f[24]; snprintf(f, sizeof(f), "%s %02d %s", DAYS[dowOf(calY, calM, calD)], calD, MONTHS[calM - 1]);
    drawFooter(f, "OK:INFO");
    if (!nowOk) { canvas.fillRect(0, 148, 80, 10, ui.bg); txt(4, 149, "TIME NOT SET", ui.warn); }
  }

  void drawCalDay() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    char b[32]; snprintf(b, sizeof(b), "%s %02d %s %d", DAYS[dowOf(calY, calM, calD)], calD, MONTHS[calM - 1], calY);
    drawTitle(b, nullptr);
    int shown = 0, total = 0;
    for (int i = 0; i < evCount; i++) {
      const Event& e = events[i];
      if (e.year != calY || e.mon != calM || e.day != calD) continue;
      total++;
      if (shown < 4) {
        int y = 33 + shown * 24;
        char tb[16]; fmt12(e.hour, e.min, tb, sizeof(tb));
        txt(4, y, tb, ui.accent);
        if (e.cat[0]) { char cb[12]; fitText(cb, sizeof(cb), e.cat, 9); txtR(W - 4, y, cb, ui.dim); }
        txtFit(4, y + 10, 20, e.title, WHITE);
        shown++;
      }
    }
    if (total == 0) {
      txtC(70, "No events", ui.dim);
      if (nowOk && calY == nowTm.tm_year + 1900 && calM == nowTm.tm_mon + 1 && calD == nowTm.tm_mday) txtC(84, "TODAY", ui.accent);
    }
    if (total > 4) { snprintf(b, sizeof(b), "+%d more", total - 4); txt(4, 132, b, ui.dim); }
    drawFooter("<>:DAY", "BACK");
  }

  void drawConnectScreen() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    drawTitle("CONNECT ARES", nullptr);

    if (WiFi.status() != WL_CONNECTED) {
      txtC(52, "Wi-Fi unavailable", ui.bad);
      txtC(68, "Reconnect ARES", ui.dim);
      drawFooter("OK:RETRY", "BACK");
      return;
    }

    IPAddress ip = WiFi.localIP();
    char ipText[20], payload[96], timerText[24];
    snprintf(ipText, sizeof(ipText), "%u.%u.%u.%u",
             ip[0], ip[1], ip[2], ip[3]);
    snprintf(payload, sizeof(payload),
             "{\"type\":\"ARES_PAIR\",\"ip\":\"%s\",\"pin\":\"%s\",\"api\":1}",
             ipText, pairPin);

    QRCode qr; static uint8_t connectQrBuf[1200];
    qrcode_initText(&qr, connectQrBuf, 4, ECC_LOW, payload);
    const int scale = 2;
    const int quiet = 4;
    const int qrPx = (qr.size + quiet * 2) * scale;
    const int x0 = (W - qrPx) / 2;
    const int y0 = 30;
    canvas.fillRect(x0, y0, qrPx, qrPx, WHITE);
    for (int yy = 0; yy < qr.size; yy++) {
      for (int xx = 0; xx < qr.size; xx++) {
        if (qrcode_getModule(&qr, xx, yy))
          canvas.fillRect(x0 + (xx + quiet) * scale,
                          y0 + (yy + quiet) * scale,
                          scale, scale, BLACK);
      }
    }

    txtC(115, "PAIRING PIN", ui.dim);
    txtCS(126, pairPin, ui.accent, 2);
    if (pairingActive()) {
      unsigned long rem = (pairUntil - millis()) / 1000UL;
      snprintf(timerText, sizeof(timerText), "Expires in %02lu:%02lu",
               rem / 60UL, rem % 60UL);
      txtC(140, timerText, ui.dim);
    } else {
      txtC(140, "PIN EXPIRED", ui.warn);
    }
    drawFooter("OK:NEW QR/PIN", "BACK");
  }

  void drawAboutMenu() {
    canvas.fillScreen(ui.bg); drawHeader(false); drawTitle("ABOUT ARES", nullptr);
    for (int i = 0; i < (int)NUM_SECTIONS; i++) {
      int y = 31 + i * 16; bool s = (i == cur.a);
      canvas.fillRoundRect(3, y, 122, 14, 3, s ? ui.sel : ui.panel);
      if (s) canvas.drawRoundRect(3, y, 122, 14, 3, ui.accent);
      txt(10, y + 3, SECTIONS[i].name, s ? WHITE : ui.dim);
      if (s) txtR(W - 8, y + 3, ">", ui.accent);
    }
    drawFooter(nullptr, "OK:OPEN");
  }

  void drawPairBody() {
    char b[32];
    bool up = (WiFi.status() == WL_CONNECTED);
    if (up) { IPAddress ip = WiFi.localIP(); snprintf(b, sizeof(b), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]); }
    else strcpy(b, "not connected");
    txt(4, 33, "IP", ui.dim);   txt(22, 33, b, WHITE);
    txt(4, 44, "HOST", ui.dim); snprintf(b, sizeof(b), "%s.local", DEVICE_HOST); txtFit(34, 44, 15, b, WHITE);
    canvas.drawFastHLine(4, 56, W - 8, ui.panel);
    if (pairingActive()) {
      txtC(62, "PAIRING PIN", ui.dim);
      txtCS(76, pairPin, ui.accent, 3);
      long rem = (long)(pairUntil - millis()) / 1000; if (rem < 0) rem = 0;
      snprintf(b, sizeof(b), "expires in %lds", rem); txtC(106, b, ui.dim);
      txtC(120, "Enter PIN in the app", WHITE);
    } else if (paired) {
      txtC(70, "PAIRED", ui.ok); txtC(86, "Press OK for a new", ui.dim); txtC(96, "PIN (re-pair).", ui.dim);
    } else {
      txtC(70, "NOT PAIRED", ui.warn); txtC(86, "Press OK to show", ui.dim); txtC(96, "a pairing PIN.", ui.dim);
    }
    if (!up) txtC(132, "Connect Wi-Fi first", ui.bad);
  }

  void drawAboutPage() {
    canvas.fillScreen(ui.bg); drawHeader(false);
    const Section& s = SECTIONS[cur.a];
    const Page& p = s.pages[cur.b];
    char r[8]; snprintf(r, sizeof(r), "%d/%d", cur.b + 1, s.n);
    drawTitle(p.title, r);
    if (p.dyn) drawPairBody();
    else {
      for (int i = 0; i < 10 && p.l[i]; i++) {
        const char* L = p.l[i]; uint16_t c = WHITE;
        if (L[0] == '^') { L++; c = ui.dim; } else if (L[0] == '!') { L++; c = ui.accent; }
        txtFit(4, 33 + i * 11, 20, L, c);
      }
    }
    drawFooter(s.n > 1 ? "<> PAGE" : nullptr, p.dyn ? (paired ? "OK:NEW PIN" : "OK:PAIR") : "BACK");
  }

  void drawQRPage() {
    const Section& s = SECTIONS[cur.a];
    const char* url = (s.kind == K_QR_APP) ? APP_DOWNLOAD_URL : GITHUB_URL;
    canvas.fillScreen(ui.bg); drawHeader(false);
    size_t len = strlen(url);
    uint8_t ver = len <= 53 ? 3 : (len <= 78 ? 4 : (len <= 106 ? 5 : 0));
    if (!ver) { txtC(60, "URL too long", ui.bad); txtC(72, "max 106 chars", ui.dim); return; }
    QRCode qr; static uint8_t qrBuf[256];
    qrcode_initText(&qr, qrBuf, ver, ECC_LOW, url);
    int n = qr.size, sc = W / (n + 8); if (sc < 1) sc = 1;
    int px = sc * (n + 8), x0 = (W - px) / 2, y0 = HDR_H;
    canvas.fillRect(x0, y0, px, px, WHITE);
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++)
        if (qrcode_getModule(&qr, x, y)) canvas.fillRect(x0 + (x + 4) * sc, y0 + (y + 4) * sc, sc, sc, BLACK);
        int ty = y0 + px + 3;
    char b[24]; fitText(b, sizeof(b), url, 20);
    if (len > 20) {
      char l1[24]; memcpy(l1, url, 20); l1[20] = 0;
      txt(4, ty, l1, WHITE);
      bool ph = strstr(url, "example.com") || strstr(url, "YOUR-");
      if (ph) txt(4, ty + 9, "SET URL IN FIRMWARE", ui.warn);
      else { char l2[24]; fitText(l2, sizeof(l2), url + 20, 20); txt(4, ty + 9, l2, ui.dim); }
    } else txt(4, ty, b, WHITE);
  }
  void drawCallAlert() {
  if (!callAlertActive) return;

  canvas.fillScreen(ui.bg);
  drawHeader(false);

  canvas.drawRoundRect(5, 27, 118, 86, 8, ui.accent);
  canvas.fillRoundRect(6, 28, 116, 84, 7, ui.panel);

  txtC(38, "INCOMING CALL", ui.warn);

  canvas.drawCircle(64, 59, 13, ui.accent);
  canvas.drawCircle(64, 59, 9, ui.accent);
  canvas.fillCircle(64, 59, 4, ui.ok);

  char name[24];
  fitText(name, sizeof(name),
          callCallerName.length() ? callCallerName.c_str() : "Unknown caller",
          16);

  txtC(78, name, WHITE);

  if (callCallerNumber.length()) {
    char number[24];
    fitText(number, sizeof(number), callCallerNumber.c_str(), 18);
    txtC(91, number, ui.dim);
  }

  txtC(130, "CALL ALERT", ui.accent);
  txtC(145, "OK / BACK: DISMISS", ui.dim);
}

  void renderScreen() {
  switch (cur.id) {
    case SCREEN_MENU:          drawMenu(); break;
    case SCREEN_CONNECT:       drawConnectScreen(); break;
    case SCREEN_NOTIFICATIONS: drawNotifList(); break;
    case SCREEN_NOTIF_DETAIL:  drawNotifDetail(); break;
    case SCREEN_EVENTS:        drawEventList(); break;
    case SCREEN_EVENT_DETAIL:  drawEventDetail(); break;
    case SCREEN_CALENDAR:      drawCalendar(); break;
    case SCREEN_CAL_DAY:       drawCalDay(); break;
    case SCREEN_ABOUT:         drawAboutMenu(); break;
    case SCREEN_ABOUT_PAGE:    drawAboutPage(); break;
    case SCREEN_ABOUT_QR:      drawQRPage(); break;
    default: break;
  }

  if (callAlertActive) {
    drawCallAlert();
  }

  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), W, H);
}

  void calToday() {
    if (nowOk) { calY = nowTm.tm_year + 1900; calM = nowTm.tm_mon + 1; calD = nowTm.tm_mday; }
    else { calY = compileYear; calM = 1; calD = 1; }
  }
  void calMonth(int dir) {
    calM += dir;
    if (calM < 1)  { calM = 12; calY--; }
    if (calM > 12) { calM = 1;  calY++; }
    if (calY < 2000) { calY = 2000; calM = 1; }
    if (calY > 2099) { calY = 2099; calM = 12; }
    int n = dim(calY, calM); if (calD > n) calD = n;
  }
  void calStep(long dd) {
    int y, m, d; civilFromDays(daysFromCivil(calY, calM, calD) + dd, y, m, d);
    if (y < 2000 || y > 2099) return;
    calY = y; calM = m; calD = d;
  }
  void moveSel(int16_t& a, int dir, int n) {
    int v = a + dir; if (v < 0) v = 0; if (v > n - 1) v = n - 1;
    if (v != a) { a = v; needRedraw = true; }
  }
  void stepListDetail(int dir, int n, Screen listId) {
    int v = cur.a + dir; if (v < 0 || v >= n) return;
    cur.a = v; cur.b = 0; needRedraw = true;
    if (sp > 0 && navStack[sp - 1].id == listId) {
      navStack[sp - 1].a = v;
      fixTop(v, navStack[sp - 1].b, 3, n);
    }
  }

  void onButton(uint8_t b) {
    if (!callAlertActive) {
      triggerBeepPattern(1, (b == B_OK) ? 150 : 65, 0, millis());
    }

  if (callAlertActive) {
    if (b == B_OK || b == B_BACK) {
      callAlertActive = false;
      stopBuzzer();
      callCallerName = "";
      callCallerNumber = "";
      needRedraw = true;
    }
    return;
  }
    bool up = (b == B_UP), dn = (b == B_DOWN), lf = (b == B_LEFT), rt = (b == B_RIGHT);
    switch (cur.id) {
      case SCREEN_HOME:
        if (b == B_OK) navGo(SCREEN_MENU, 0, 0);
        break;

      case SCREEN_MENU:
        if (up || lf) moveSel(cur.a, -1, 6);
        else if (dn || rt) moveSel(cur.a, 1, 6);
        else if (b == B_BACK) navBack();
        else if (b == B_OK) {
          switch (cur.a) {
            case 0: navGo(SCREEN_NOTIFICATIONS, 0, 0); break;
            case 1: navGo(SCREEN_EVENTS, 0, 0); break;
            case 2: calToday(); navGo(SCREEN_CALENDAR, 0, 0); break;
            case 3: startPairing(); navGo(SCREEN_CONNECT, 0, 0); break;
            case 4: navGo(SCREEN_ABOUT, 0, 0); break;
            default: navHome(); break;
          }
        }
        break;

            case SCREEN_NOTIFICATIONS:
              if (up) { moveSel(cur.a, -1, nCount); fixTop(cur.a, cur.b, 3, nCount); }
              else if (dn) { moveSel(cur.a, 1, nCount); fixTop(cur.a, cur.b, 3, nCount); }
              else if (b == B_OK && nCount > 0) { notifs[cur.a].read = true; navGo(SCREEN_NOTIF_DETAIL, cur.a, 0); }
              else if (b == B_OK) triggerBeepPattern(1, 450, 0, millis());
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_NOTIF_DETAIL:
              if (up) { if (cur.b > 0) { cur.b--; needRedraw = true; } }
              else if (dn) { cur.b++; needRedraw = true; }
              else if (lf) { stepListDetail(-1, nCount, SCREEN_NOTIFICATIONS); notifs[cur.a].read = true; }
              else if (rt) { stepListDetail(1, nCount, SCREEN_NOTIFICATIONS); notifs[cur.a].read = true; }
              else if (b == B_OK && cur.a >= 0 && cur.a < nCount) {
                int deletedIndex = cur.a;
                removeNotifAt(deletedIndex);
                if (nCount == 0) cur.a = 0;
                else if (cur.a >= nCount) cur.a = nCount - 1;
                if (sp > 0 && navStack[sp - 1].id == SCREEN_NOTIFICATIONS) {
                  navStack[sp - 1].a = cur.a;
                  fixTop(cur.a, navStack[sp - 1].b, 3, nCount);
                }
                navBack();
                clampNav();
                needRedraw = true;
              }
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_EVENTS:
              if (up) { moveSel(cur.a, -1, evCount); fixTop(cur.a, cur.b, 3, evCount); }
              else if (dn) { moveSel(cur.a, 1, evCount); fixTop(cur.a, cur.b, 3, evCount); }
              else if (b == B_OK && evCount > 0) navGo(SCREEN_EVENT_DETAIL, cur.a, 0);
              else if (b == B_OK) triggerBeepPattern(1, 450, 0, millis());
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_EVENT_DETAIL:
              if (lf || up) stepListDetail(-1, evCount, SCREEN_EVENTS);
              else if (rt || dn) stepListDetail(1, evCount, SCREEN_EVENTS);
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_CALENDAR:
              if (lf) { calMonth(-1); needRedraw = true; }
              else if (rt) { calMonth(1); needRedraw = true; }
              else if (up) { calStep(-CAL_VERTICAL_STEP); needRedraw = true; }
              else if (dn) { calStep(CAL_VERTICAL_STEP); needRedraw = true; }
              else if (b == B_OK) navGo(SCREEN_CAL_DAY, 0, 0);
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_CAL_DAY:
              if (lf || up) { calStep(-1); needRedraw = true; }
              else if (rt || dn) { calStep(1); needRedraw = true; }
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_CONNECT:
              if (b == B_OK) startPairing();
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_ABOUT:
              if (up) moveSel(cur.a, -1, NUM_SECTIONS);
              else if (dn) moveSel(cur.a, 1, NUM_SECTIONS);
              else if (b == B_OK) {
                if (SECTIONS[cur.a].kind == K_TEXT) navGo(SCREEN_ABOUT_PAGE, cur.a, 0);
                else navGo(SCREEN_ABOUT_QR, cur.a, 0);
              }
              else if (b == B_BACK) navBack();
              break;

            case SCREEN_ABOUT_PAGE: {
              int n = SECTIONS[cur.a].n;
              if (lf || up) moveSel(cur.b, -1, n);
              else if (rt || dn) moveSel(cur.b, 1, n);
              else if (b == B_OK && onDynPage()) startPairing();
              else if (b == B_BACK) navBack();
              break;
            }

            case SCREEN_ABOUT_QR:
              if (b == B_BACK) navBack();
              break;
    }
  }

  void pushRows(int y0, int y1) {
    tft.drawRGBBitmap(0, y0, canvas.getBuffer() + (y0 * W), W, y1 - y0);
  }

  void drawFrame() {
    animT += FRAME_MS / 1000.0f;
    rayRot += 0.04f;
    for (int i = 0; i < 3; i++) { cloudX[i] += cloudV[i]; if (cloudX[i] > W + 30) cloudX[i] = -30; }

    refreshTime(); updateThemeTarget();
    bool transitioning = false;
    if (themeMix != themeTarget) {
      if (themeMix < themeTarget) themeMix = imin(themeMix + THEME_STEP, themeTarget);
      else                        themeMix = imax(themeMix - THEME_STEP, themeTarget);
      buildPalette(); transitioning = true;
    }
    renderScene();
    if (nowOk) drawClock(nowTm);
    drawHomeOverlay();
    if (firstFrame || transitioning || needRedraw) { pushRows(0, H); firstFrame = false; needRedraw = false; }
    else pushRows(0, SKY_H);
  }

  void minuteTick() {
    long nk = nowKey(); bool ch = false;
    if (timeTrusted) {
      for (int i = evCount - 1; i >= 0; i--) if (evKey(events[i]) < nk - PAST_KEEP_MIN) { removeEventAt(i); ch = true; }
      if (ch) { saveEvents(); clampNav(); }
    }
    static long lastRem = -1;
    for (int i = 0; i < evCount; i++) {
      if (evKey(events[i]) == nk && lastRem != nk) {
        lastRem = nk;
        triggerBeepPattern(3, 110, 130, millis());
        break;
      }
    }
    if (timeTrusted && nowTm.tm_min % 30 == 0) {
      prefs.begin("ares", false); prefs.putULong("lt", (uint32_t)time(nullptr)); prefs.end();
    }
    needRedraw = true;
  }

  void tick250(unsigned long now) {
    static unsigned long lastSec = 0;
    refreshTime(); updateThemeTarget();
    if (cur.id != SCREEN_HOME && themeMix != themeTarget) { themeMix = themeTarget; buildPalette(); needRedraw = true; }
    if (nowOk && nowTm.tm_min != lastMin) { lastMin = nowTm.tm_min; minuteTick(); }
    if ((onDynPage() || cur.id == SCREEN_CONNECT) && now / 1000 != lastSec) { lastSec = now / 1000; needRedraw = true; }
  }

  void setup() {
    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(0);
    tft.fillScreen(BLACK);
    canvas.setTextWrap(false);

    for (int i = 0; i < B_COUNT; i++) pinMode(btns[i].pin, INPUT_PULLUP);

    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    prefs.begin("ares", false); prefs.end();
    setTimeFromCompile();
    loadSettings();
    loadEvents();

    WiFi.mode(WIFI_STA);
    WiFi.setHostname(DEVICE_HOST);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    lastWifiTry = millis();
    sntp_set_time_sync_notification_cb(onTimeSync);

    buildLandscape();
    buildStars();
    refreshTime();
    if (nowOk) { themeTarget = isNightHour(nowTm.tm_hour) ? 255 : 0; themeMix = themeTarget; }
    buildPalette();
    calToday();
cur.id = SCREEN_HOME;
firstFrame = true;
    triggerBeepPattern(2, 100, 120, millis());
  }

  void loop() {
    unsigned long now = millis();
    if (callAlertActive &&
        (unsigned long)(now - callAlertSince) >= CALL_ALERT_TIMEOUT_MS) {
      callAlertActive = false;
      stopBuzzer();
      callCallerName = "";
      callCallerNumber = "";
      needRedraw = true;
    }
    updateNetwork(now);
    if (netStarted) server.handleClient();
    buzzerUpdate(now);
    pollButtons(now);
    uint8_t b;
    while (qPop(b)) onButton(b);

    if (now - lastTick >= 250) { lastTick = now; tick250(now); }

    if (cur.id != lastScreen) {
      if (cur.id == SCREEN_HOME) firstFrame = true;
      lastScreen = cur.id;
    }

    if (callAlertActive) {
  if (needRedraw || now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    needRedraw = false;
    renderScreen();
  }
} else if (cur.id == SCREEN_HOME) {
  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    drawFrame();
  }
} else if (needRedraw) {
  needRedraw = false;
  renderScreen();
}
    delay(2);
  }
