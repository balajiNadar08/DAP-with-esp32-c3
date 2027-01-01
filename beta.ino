#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DFRobotDFPlayerMini.h>
#include <math.h>

#define TFT_SCK  4
#define TFT_MOSI 6
#define TFT_CS   7
#define TFT_DC   3
#define TFT_RST  10

#define DF_RX 1
#define DF_TX 0

#define BTN_PREV 5
#define BTN_PLAY 20
#define BTN_NEXT 21

#define TOTAL_TRACKS 5

#define SCREEN_W 128
#define SCREEN_H 160

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

HardwareSerial dfSerial(1);
DFRobotDFPlayerMini player;

uint16_t gradientLine[SCREEN_W];

int currentTrack = 1;

bool isPlaying = true;
bool dfConnected = false;

unsigned long playbackStartedAt = 0;
unsigned long accumulatedPlaybackMs = 0;

unsigned long lastTimeUpdate = 0;

struct Button {
  int pin;
  bool lastReading;
  bool stableState;
  unsigned long lastDebounceTime;
};

Button prevButton = {BTN_PREV, HIGH, HIGH, 0};
Button playButton = {BTN_PLAY, HIGH, HIGH, 0};
Button nextButton = {BTN_NEXT, HIGH, HIGH, 0};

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

uint16_t makeColor(uint8_t r, uint8_t g, uint8_t b) {
  return tft.color565(r, g, b);
}

uint8_t interpolate(uint8_t a, uint8_t b, float amount) {

  if (amount < 0) amount = 0;
  if (amount > 1) amount = 1;

  return (uint8_t)(a + (b - a) * amount);
}

uint16_t gradientColor(int x, int y) {

  float vertical = (float)y / (SCREEN_H - 1);

  uint8_t r, g, b;

  if (vertical < 0.55f) {

    float p = vertical / 0.55f;

    r = interpolate(13, 75, p);
    g = interpolate(7, 12, p);
    b = interpolate(29, 35, p);

  } else {

    float p = (vertical - 0.55f) / 0.45f;

    r = interpolate(75, 115, p);
    g = interpolate(12, 36, p);
    b = interpolate(35, 10, p);
  }

  float dx = (x - 91.0f) / 90.0f;
  float dy = (y - 155.0f) / 65.0f;

  float distance = sqrtf(dx * dx + dy * dy);

  float glow = 1.0f - distance;

  if (glow < 0) glow = 0;

  glow = glow * glow * 0.55f;

  r = min(255, (int)(r + 125 * glow));
  g = min(255, (int)(g + 65 * glow));
  b = min(255, (int)(b + 5 * glow));

  return makeColor(r, g, b);
}

void drawBackground() {

  for (int y = 0; y < SCREEN_H; y++) {

    for (int x = 0; x < SCREEN_W; x++) {
      gradientLine[x] = gradientColor(x, y);
    }

    tft.drawRGBBitmap(
      0,
      y,
      gradientLine,
      SCREEN_W,
      1
    );
  }
}

void restoreRegion(int x, int y, int w, int h) {

  for (int row = y; row < y + h; row++) {

    for (int col = x; col < x + w; col++) {

      if (col >= 0 && col < SCREEN_W &&
          row >= 0 && row < SCREEN_H) {

        tft.drawPixel(col, row, gradientColor(col, row));
      }
    }
  }
}

unsigned long getElapsedMs() {

  if (isPlaying) {
    return accumulatedPlaybackMs +
           (millis() - playbackStartedAt);
  }

  return accumulatedPlaybackMs;
}

void formatTime(unsigned long milliseconds, char *output) {

  unsigned long seconds = milliseconds / 1000;

  unsigned long minutes = seconds / 60;
  seconds %= 60;

  sprintf(
    output,
    "%02lu:%02lu",
    minutes,
    seconds
  );
}

void drawElapsedTime() {

  char elapsed[8];

  formatTime(getElapsedMs(), elapsed);

  restoreRegion(4, 52, 43, 12);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(5, 54);
  tft.print(elapsed);
}

void drawWaveform() {

  const int bars = 29;
  const int barWidth = 3;
  const int gap = 1;

  const int startX = 5;
  const int baseY = 47;

  restoreRegion(3, 25, 122, 25);

  for (int i = 0; i < bars; i++) {

    int value =
      (i * 17 + currentTrack * 23 +
       (i * currentTrack * 7)) % 17;

    int height = 4 + value;

    int x = startX + i * (barWidth + gap);

    tft.fillRect(
      x,
      baseY - height,
      barWidth,
      height,
      ST77XX_WHITE
    );
  }
}

void drawPixelArtwork() {

  const int artX = 87;
  const int artY = 92;
  const int pixel = 4;
  const int grid = 9;

  const uint16_t colors[] = {
    makeColor(255, 90, 65),
    makeColor(255, 180, 45),
    makeColor(185, 75, 190),
    makeColor(80, 150, 230),
    makeColor(255, 220, 115),
    makeColor(120, 45, 100)
  };

  restoreRegion(artX, artY, 38, 38);

  for (int row = 0; row < grid; row++) {

    for (int col = 0; col < grid; col++) {

      int mirroredCol = min(col, grid - 1 - col);

      int value =
        (row * 13 +
         mirroredCol * 19 +
         currentTrack * 11) % 6;

      if ((row + mirroredCol + currentTrack) % 5 == 0) {
        continue;
      }

      tft.fillRect(
        artX + col * pixel,
        artY + row * pixel,
        pixel - 1,
        pixel - 1,
        colors[value]
      );
    }
  }
}

void drawTrackInformation() {

  restoreRegion(4, 90, 79, 42);

  char trackLabel[16];

  sprintf(trackLabel, "TRACK %02d", currentTrack);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);

  int width = strlen(trackLabel) * 6;

  tft.setCursor(82 - width, 94);
  tft.print(trackLabel);

  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(82 - 11 * 6, 108);
  tft.print("NO TAG DATA");

  tft.setCursor(82 - 3 * 6, 120);
  tft.print("MP3");
}

void drawPreviousIcon() {

  tft.fillTriangle(
    25, 140,
    35, 132,
    35, 148,
    ST77XX_WHITE
  );

  tft.drawFastVLine(21, 132, 16, ST77XX_WHITE);
}

void drawNextIcon() {

  tft.fillTriangle(
    103, 132,
    103, 148,
    113, 140,
    ST77XX_WHITE
  );

  tft.drawFastVLine(117, 132, 16, ST77XX_WHITE);
}

void drawPlayPauseIcon() {

  restoreRegion(45, 124, 38, 33);

  uint16_t circleColor = ST77XX_WHITE;

  tft.drawCircle(
    64,
    140,
    15,
    circleColor
  );

  if (isPlaying) {

    tft.fillRoundRect(
      57, 133,
      4, 14,
      1,
      ST77XX_WHITE
    );

    tft.fillRoundRect(
      67, 133,
      4, 14,
      1,
      ST77XX_WHITE
    );

  } else {

    tft.fillTriangle(
      60, 132,
      60, 148,
      72, 140,
      ST77XX_WHITE
    );
  }
}

void drawProgressLine() {

  tft.drawFastHLine(
    6, 155,
    116,
    makeColor(220, 175, 165)
  );

  tft.fillCircle(
    6,
    155,
    3,
    ST77XX_WHITE
  );
}

void drawStaticUI() {

  drawBackground();

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);

  tft.setCursor(91, 8);
  tft.print("#");
  if (currentTrack < 10) {
    tft.print("0");
  }
  tft.print(currentTrack);

  drawWaveform();

  drawElapsedTime();

  tft.setTextColor(makeColor(230, 190, 175));
  tft.setCursor(98, 54);
  tft.print("--:--");

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(4, 68);
  tft.print("now playing");

  drawTrackInformation();
  drawPixelArtwork();

  drawPreviousIcon();
  drawNextIcon();
  drawPlayPauseIcon();

  drawProgressLine();
}

void updatePlaybackUI() {

  if (millis() - lastTimeUpdate >= 1000) {

    lastTimeUpdate = millis();

    drawElapsedTime();
  }
}

void playTrack() {

  player.play(currentTrack);

  isPlaying = true;

  accumulatedPlaybackMs = 0;
  playbackStartedAt = millis();

  Serial.print("Playing track: ");
  Serial.println(currentTrack);

  drawStaticUI();

  lastTimeUpdate = millis();
}

void nextTrack() {

  currentTrack++;

  if (currentTrack > TOTAL_TRACKS) {
    currentTrack = 1;
  }

  playTrack();
}

void previousTrack() {

  currentTrack--;

  if (currentTrack < 1) {
    currentTrack = TOTAL_TRACKS;
  }

  playTrack();
}

void togglePlayPause() {

  if (isPlaying) {

    player.pause();

    accumulatedPlaybackMs = getElapsedMs();
    isPlaying = false;

    Serial.println("Paused");

  } else {

    player.start();

    isPlaying = true;
    playbackStartedAt = millis();

    Serial.println("Resumed");
  }

  drawPlayPauseIcon();
  drawElapsedTime();

  lastTimeUpdate = millis();
}

void setup() {

  Serial.begin(115200);
  delay(1000);

  pinMode(BTN_PREV, INPUT_PULLUP);
  pinMode(BTN_PLAY, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);

  tft.initR(INITR_BLACKTAB);

  tft.setRotation(0);

  tft.setTextWrap(false);

  tft.fillScreen(ST77XX_BLACK);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 45);
  tft.println("MP3 PLAYER");

  tft.setTextSize(1);
  tft.setCursor(10, 70);
  tft.println("Starting up...");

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

    player.volume(25);
    delay(500);

    playTrack();

    Serial.println("DFPlayer connected!");

  } else {

    Serial.println("DFPlayer initialization failed!");

    drawBackground();

    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(1);
    tft.setCursor(8, 70);
    tft.print("DFPlayer failed");
  }
}

void loop() {

  if (!dfConnected) {
    return;
  }

  if (player.available()) {

    if (player.readType() == DFPlayerPlayFinished) {

      int finishedTrack = player.read();

      Serial.print("Track finished: ");
      Serial.println(finishedTrack);

      nextTrack();
    }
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

  updatePlaybackUI();
}