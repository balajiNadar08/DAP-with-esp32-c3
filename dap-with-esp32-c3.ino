
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DFRobotDFPlayerMini.h>

// ---------------- TFT PINS ----------------

#define TFT_SCK  4
#define TFT_MOSI 6
#define TFT_CS   7
#define TFT_DC   3
#define TFT_RST  10

// ---------------- DFPLAYER PINS ----------------

#define DF_RX 1
#define DF_TX 0

// ---------------- BUTTON PINS ----------------

#define BTN_PREV 5
#define BTN_PLAY 20
#define BTN_NEXT 21

// ---------------- TRACK SETTINGS ----------------

#define TOTAL_TRACKS 3

int currentTrack = 1;
bool isPlaying = true;
bool dfConnected = false;

// ---------------- OBJECTS ----------------

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

HardwareSerial dfSerial(1);
DFRobotDFPlayerMini player;

// ---------------- BUTTON STRUCT ----------------

struct Button {
  int pin;
  bool lastReading;
  bool stableState;
  unsigned long lastDebounceTime;
};

Button prevButton = {BTN_PREV, HIGH, HIGH, 0};
Button playButton = {BTN_PLAY, HIGH, HIGH, 0};
Button nextButton = {BTN_NEXT, HIGH, HIGH, 0};

// ---------------- BUTTON DEBOUNCING ----------------

bool buttonPressed(Button &button) {

  bool reading = digitalRead(button.pin);

  if (reading != button.lastReading) {
    button.lastDebounceTime = millis();
  }

  if (millis() - button.lastDebounceTime > 40) {

    if (reading != button.stableState) {

      button.stableState = reading;

      if (button.stableState == LOW) {
        button.lastReading = reading;
        return true;
      }
    }
  }

  button.lastReading = reading;

  return false;
}

// ---------------- DISPLAY UI ----------------

void drawPlayerUI() {

  tft.fillScreen(ST77XX_BLACK);

  // Header
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 10);
  tft.println("MP3 PLAYER");

  // Connection status
  tft.setCursor(105, 10);

  if (dfConnected) {
    tft.setTextColor(ST77XX_GREEN);
    tft.print("CONNECTED");
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.print("FAILED");
  }

  tft.drawFastHLine(5, 25, 150, ST77XX_WHITE);

  // Track information
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 42);

  tft.print("Track ");
  if (currentTrack < 10) {
    tft.print("0");
  }
  tft.print(currentTrack);

  // Playback status
  tft.setTextSize(1);
  tft.setCursor(8, 70);

  if (isPlaying) {
    tft.setTextColor(ST77XX_GREEN);
    tft.print("Playing");
  } else {
    tft.setTextColor(ST77XX_YELLOW);
    tft.print("Paused");
  }

  // Controls
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 100);
  tft.print("|<");

  tft.setCursor(70, 100);

  if (isPlaying) {
    tft.print("||");
  } else {
    tft.print(">");
  }

  tft.setCursor(130, 100);
  tft.print(">|");

  // Volume
  tft.setCursor(8, 120);
  tft.print("Volume: 15");
}

// ---------------- PLAY TRACK ----------------

void playTrack() {

  player.play(currentTrack);

  isPlaying = true;

  Serial.print("Playing track: ");
  Serial.println(currentTrack);

  drawPlayerUI();
}

// ---------------- NEXT TRACK ----------------

void nextTrack() {

  currentTrack++;

  if (currentTrack > TOTAL_TRACKS) {
    currentTrack = 1;
  }

  playTrack();
}

// ---------------- PREVIOUS TRACK ----------------

void previousTrack() {

  currentTrack--;

  if (currentTrack < 1) {
    currentTrack = TOTAL_TRACKS;
  }

  playTrack();
}

// ---------------- PLAY / PAUSE ----------------

void togglePlayPause() {

  if (isPlaying) {

    player.pause();
    isPlaying = false;

    Serial.println("Paused");

  } else {

    player.start();
    isPlaying = true;

    Serial.println("Resumed");
  }

  drawPlayerUI();
}

// ---------------- SETUP ----------------

void setup() {

  Serial.begin(115200);
  delay(1000);

  // Configure buttons
  pinMode(BTN_PREV, INPUT_PULLUP);
  pinMode(BTN_PLAY, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);

  // Initialize TFT
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.setTextWrap(false);

  tft.fillScreen(ST77XX_BLACK);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 45);
  tft.println("MP3 PLAYER");

  tft.setTextSize(1);
  tft.setCursor(10, 70);
  tft.println("Starting up...");

  // Initialize DFPlayer
  delay(2000);

  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);

  for (int i = 0; i < 5; i++) {

    Serial.println("Trying to connect to DFPlayer...");

    if (player.begin(dfSerial)) {
      dfConnected = true;
      break;
    }

    delay(1000);
  }

  if (dfConnected) {

    player.volume(15);
    delay(500);

    playTrack();

    Serial.println("DFPlayer connected!");

  } else {

    Serial.println("DFPlayer initialization failed!");

    drawPlayerUI();
  }
}

// ---------------- LOOP ----------------

void loop() {

  if (!dfConnected) {
    return;
  }

  if (buttonPressed(prevButton)) {
    previousTrack();
  }

  if (buttonPressed(playButton)) {
    togglePlayPause();
  }

  if (buttonPressed(nextButton)) {
    nextTrack();
  }
}
