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

#define BTN_PREV      5
#define BTN_PLAY      20
#define BTN_NEXT      21
#define BTN_VOL_DOWN  2
#define BTN_VOL_UP    8

#define SCREEN_W 128
#define SCREEN_H 160

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
HardwareSerial dfSerial(1);
DFRobotDFPlayerMini player;

uint16_t gradientLine[SCREEN_W];

enum Screen {
  MAIN_MENU,
  MUSIC_LIST,
  NOW_PLAYING,
  VOLUME_SCREEN
};

Screen currentScreen = MAIN_MENU;

bool dfConnected = false;
bool isPlaying = false;
bool loopOne = false;

int totalTracks = 0;
int currentTrack = 1;
int selectedTrack = 1;
int menuSelection = 0;

int currentVolume = 10;
const int MIN_VOLUME = 0;
const int MAX_VOLUME = 30;

int listOffset = 0;

unsigned long playbackStartedAt = 0;
unsigned long accumulatedPlaybackMs = 0;
unsigned long lastTimeUpdate = 0;

struct Button {
  uint8_t pin;
  bool lastReading;
  bool stableState;
  unsigned long lastChange;
  bool pressed;
};

Button prevButton     = {BTN_PREV, HIGH, HIGH, 0, false};
Button playButton     = {BTN_PLAY, HIGH, HIGH, 0, false};
Button nextButton     = {BTN_NEXT, HIGH, HIGH, 0, false};
Button volDownButton  = {BTN_VOL_DOWN, HIGH, HIGH, 0, false};
Button volUpButton    = {BTN_VOL_UP, HIGH, HIGH, 0, false};

void updateButton(Button &b) {
  bool reading = digitalRead(b.pin);
  b.pressed = false;

  if (reading != b.lastReading) {
    b.lastChange = millis();
  }

  if (millis() - b.lastChange >= 40) {
    if (reading != b.stableState) {
      b.stableState = reading;

      if (b.stableState == LOW) {
        b.pressed = true;
      }
    }
  }

  b.lastReading = reading;
}

void updateButtons() {
  updateButton(prevButton);
  updateButton(playButton);
  updateButton(nextButton);
  updateButton(volDownButton);
  updateButton(volUpButton);
}

uint16_t makeColor(uint8_t r, uint8_t g, uint8_t b) {
  return tft.color565(r, g, b);
}

uint8_t interpolate(uint8_t a, uint8_t b, float p) {
  p = constrain(p, 0.0f, 1.0f);
  return (uint8_t)(a + (b - a) * p);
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
  float glow = max(0.0f, 1.0f - distance);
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

    tft.drawRGBBitmap(0, y, gradientLine, SCREEN_W, 1);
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

void drawHeader(const char *heading) {
  tft.setTextSize(1);
  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(7, 8);
  tft.print(heading);

  tft.drawFastHLine(7, 21, 114, makeColor(180, 100, 100));
}

void drawBackHint() {
  tft.setTextSize(1);
  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(7, 148);
  tft.print("VOL-  BACK");
}

unsigned long getElapsedMs() {
  if (isPlaying) {
    return accumulatedPlaybackMs + millis() - playbackStartedAt;
  }

  return accumulatedPlaybackMs;
}

void formatTime(unsigned long milliseconds, char *output) {
  unsigned long seconds = milliseconds / 1000;
  unsigned long minutes = seconds / 60;
  seconds %= 60;

  sprintf(output, "%02lu:%02lu", minutes, seconds);
}

void drawWaveform() {
  const int bars = 29;

  restoreRegion(3, 25, 122, 25);

  for (int i = 0; i < bars; i++) {
    int value = (i * 17 + currentTrack * 23 +
                 i * currentTrack * 7) % 17;

    int height = 4 + value;
    int x = 5 + i * 4;

    tft.fillRect(x, 47 - height, 3, height, ST77XX_WHITE);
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
      int mirrored = min(col, grid - 1 - col);
      int value = (row * 13 + mirrored * 19 +
                   currentTrack * 11) % 6;

      if ((row + mirrored + currentTrack) % 5 == 0) {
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

  char label[20];
  sprintf(label, "TRACK %03d", currentTrack);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 94);
  tft.print(label);

  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(4, 108);
  tft.print("NO TAG DATA");

  tft.setCursor(4, 120);
  tft.print("MP3");
}

void drawPreviousIcon() {
  tft.fillTriangle(25, 140, 35, 132, 35, 148, ST77XX_WHITE);
  tft.drawFastVLine(21, 132, 16, ST77XX_WHITE);
}

void drawNextIcon() {
  tft.fillTriangle(103, 132, 103, 148, 113, 140, ST77XX_WHITE);
  tft.drawFastVLine(117, 132, 16, ST77XX_WHITE);
}

void drawPlayPauseIcon() {
  restoreRegion(45, 124, 38, 33);

  tft.drawCircle(64, 140, 15, ST77XX_WHITE);

  if (isPlaying) {
    tft.fillRoundRect(57, 133, 4, 14, 1, ST77XX_WHITE);
    tft.fillRoundRect(67, 133, 4, 14, 1, ST77XX_WHITE);
  } else {
    tft.fillTriangle(60, 132, 60, 148, 72, 140, ST77XX_WHITE);
  }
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

void drawLoopIndicator() {
  restoreRegion(100, 7, 23, 13);

  tft.setTextSize(1);
  tft.setCursor(101, 8);

  if (loopOne) {
    tft.setTextColor(makeColor(255, 190, 70));
    tft.print("LOOP");
  } else {
    tft.setTextColor(makeColor(160, 130, 130));
    tft.print("----");
  }
}

void drawNowPlaying() {
  drawBackground();

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(7, 8);
  tft.print("#");

  if (currentTrack < 10) tft.print("0");
  if (currentTrack < 100) tft.print("0");
  tft.print(currentTrack);

  drawLoopIndicator();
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

  tft.drawFastHLine(6, 155, 116, makeColor(220, 175, 165));
  tft.fillCircle(6, 155, 3, ST77XX_WHITE);
}

void drawMainMenu() {
  drawBackground();
  drawHeader("MAIN MENU");

  const char *items[] = {"MUSIC", "VOLUME"};

  for (int i = 0; i < 2; i++) {
    int y = 48 + i * 38;

    uint16_t color = (i == menuSelection)
      ? makeColor(255, 190, 90)
      : ST77XX_WHITE;

    if (i == menuSelection) {
      tft.fillRoundRect(7, y - 7, 114, 29, 3,
                        makeColor(100, 35, 45));
      tft.drawRoundRect(7, y - 7, 114, 29, 3,
                        makeColor(255, 170, 90));
    }

    tft.setTextSize(2);
    tft.setTextColor(color);
    tft.setCursor(18, y);
    tft.print(items[i]);
  }

  tft.setTextSize(1);
  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(7, 132);
  tft.print("SELECT  TO OPEN");
}

void drawMusicList() {
  drawBackground();
  drawHeader("MUSIC LIBRARY");
  drawLoopIndicator();

  if (totalTracks <= 0) {
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(12, 65);
    tft.print("NO TRACKS FOUND");

    tft.setTextColor(makeColor(235, 185, 170));
    tft.setCursor(12, 82);
    tft.print("Check SD card");

    drawBackHint();
    return;
  }

  const int visibleRows = 5;

  if (selectedTrack < listOffset + 1) {
    listOffset = selectedTrack - 1;
  }

  if (selectedTrack > listOffset + visibleRows) {
    listOffset = selectedTrack - visibleRows;
  }

  for (int i = 0; i < visibleRows; i++) {
    int track = listOffset + i + 1;
    if (track > totalTracks) break;

    int y = 37 + i * 21;

    bool selected = (track == selectedTrack);
    bool currentlyPlaying = (track == currentTrack && isPlaying);

    if (selected) {
      tft.fillRoundRect(6, y - 4, 116, 19, 2,
                        makeColor(100, 35, 45));
      tft.drawRoundRect(6, y - 4, 116, 19, 2,
                        makeColor(255, 170, 90));
    }

    tft.setTextSize(1);
    tft.setTextColor(selected ? makeColor(255, 210, 120)
                              : ST77XX_WHITE);

    tft.setCursor(12, y);
    tft.print("TRACK ");

    if (track < 10) tft.print("00");
    else if (track < 100) tft.print("0");

    tft.print(track);

    if (currentlyPlaying) {
      tft.setTextColor(makeColor(255, 190, 70));
      tft.setCursor(91, y);
      tft.print("PLAY");
    }
  }

  tft.setTextSize(1);
  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(7, 132);
  tft.print(selectedTrack);
  tft.print("/");
  tft.print(totalTracks);

  drawBackHint();
}

void drawVolumeScreen() {
  drawBackground();
  drawHeader("VOLUME");

  tft.setTextSize(1);
  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(39, 40);
  tft.print("CURRENT LEVEL");

  char volumeText[4];
  sprintf(volumeText, "%02d", currentVolume);

  tft.setTextSize(4);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(42, 65);
  tft.print(volumeText);

  tft.setTextSize(2);
  tft.setTextColor(makeColor(255, 190, 90));
  tft.setCursor(13, 111);
  tft.print("-");

  tft.setTextColor(makeColor(235, 185, 170));
  tft.setCursor(37, 115);
  tft.print("VOL");

  tft.setTextColor(makeColor(255, 190, 90));
  tft.setCursor(103, 111);
  tft.print("+");

  drawBackHint();
}

void showMainMenu() {
  currentScreen = MAIN_MENU;
  drawMainMenu();
}

void showMusicList() {
  currentScreen = MUSIC_LIST;
  selectedTrack = currentTrack;
  listOffset = max(0, selectedTrack - 1);
  drawMusicList();
}

void showVolumeScreen() {
  currentScreen = VOLUME_SCREEN;
  drawVolumeScreen();
}

void showNowPlaying() {
  currentScreen = NOW_PLAYING;
  drawNowPlaying();
  lastTimeUpdate = millis();
}

void goBack() {
  if (currentScreen == MUSIC_LIST) {
    showMainMenu();
  }
  else if (currentScreen == NOW_PLAYING) {
    showMusicList();
  }
  else if (currentScreen == VOLUME_SCREEN) {
    showMainMenu();
  }
}

void playTrack(int track) {
  if (!dfConnected || totalTracks <= 0) return;

  track = constrain(track, 1, totalTracks);

  currentTrack = track;
  selectedTrack = track;

  player.play(currentTrack);

  isPlaying = true;
  accumulatedPlaybackMs = 0;
  playbackStartedAt = millis();

  Serial.print("Playing track: ");
  Serial.println(currentTrack);

  showNowPlaying();
}

void nextTrack() {
  if (totalTracks <= 0) return;

  int next = currentTrack + 1;
  if (next > totalTracks) next = 1;

  playTrack(next);
}

void previousTrack() {
  if (totalTracks <= 0) return;

  int previous = currentTrack - 1;
  if (previous < 1) previous = totalTracks;

  playTrack(previous);
}

void togglePlayPause() {
  if (!dfConnected || totalTracks <= 0) return;

  if (isPlaying) {
    accumulatedPlaybackMs = getElapsedMs();
    player.pause();
    isPlaying = false;
  } else {
    player.start();
    isPlaying = true;
    playbackStartedAt = millis();
  }

  drawPlayPauseIcon();
  drawElapsedTime();
  lastTimeUpdate = millis();
}

void toggleLoopOne() {
  loopOne = !loopOne;

  Serial.print("Loop one: ");
  Serial.println(loopOne ? "ON" : "OFF");

  if (currentScreen == MUSIC_LIST) {
    drawMusicList();
  } else if (currentScreen == NOW_PLAYING) {
    drawLoopIndicator();
  }
}

void changeVolume(int amount) {
  int newVolume = constrain(
    currentVolume + amount,
    MIN_VOLUME,
    MAX_VOLUME
  );

  if (newVolume == currentVolume) return;

  currentVolume = newVolume;
  player.volume(currentVolume);

  Serial.print("Volume: ");
  Serial.println(currentVolume);

  drawVolumeScreen();
}

void handleButtons() {

  if (currentScreen == MAIN_MENU) {
    if (prevButton.pressed) {
      menuSelection = (menuSelection + 1) % 2;
      drawMainMenu();
    }

    if (nextButton.pressed) {
      menuSelection = (menuSelection + 1) % 2;
      drawMainMenu();
    }

    if (playButton.pressed) {
      if (menuSelection == 0) {
        showMusicList();
      } else {
        showVolumeScreen();
      }
    }

    return;
  }

  if (currentScreen == MUSIC_LIST) {

    if (prevButton.pressed && totalTracks > 0) {
      selectedTrack--;
      if (selectedTrack < 1) selectedTrack = totalTracks;
      drawMusicList();
    }

    if (nextButton.pressed && totalTracks > 0) {
      selectedTrack++;
      if (selectedTrack > totalTracks) selectedTrack = 1;
      drawMusicList();
    }

    if (playButton.pressed && totalTracks > 0) {
      if (selectedTrack != currentTrack || !isPlaying) {
        playTrack(selectedTrack);
      } else {
        showNowPlaying();
      }
    }

    if (volDownButton.pressed) {
      showMainMenu();
    }

    if (volUpButton.pressed) {
      toggleLoopOne();
    }

    return;
  }

  if (currentScreen == NOW_PLAYING) {

    if (prevButton.pressed) {
      previousTrack();
    }

    if (nextButton.pressed) {
      nextTrack();
    }

    if (playButton.pressed) {
      togglePlayPause();
    }

    if (volDownButton.pressed) {
      showMusicList();
    }

    if (volUpButton.pressed) {
      toggleLoopOne();
    }

    return;
  }

  if (currentScreen == VOLUME_SCREEN) {

    if (volDownButton.pressed) {
      changeVolume(-1);
    }

    if (volUpButton.pressed) {
      changeVolume(1);
    }

    if (prevButton.pressed || playButton.pressed) {
      showMainMenu();
    }

    return;
  }
}

void handlePlayerEvents() {
  if (!dfConnected || !player.available()) return;

  uint8_t type = player.readType();
  int value = player.read();

  if (type == DFPlayerPlayFinished) {
    Serial.print("Track finished: ");
    Serial.println(value);

    if (loopOne) {
      playTrack(currentTrack);
    } else {
      nextTrack();
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(BTN_PREV, INPUT_PULLUP);
  pinMode(BTN_PLAY, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);
  pinMode(BTN_VOL_DOWN, INPUT_PULLUP);
  pinMode(BTN_VOL_UP, INPUT_PULLUP);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
  tft.setTextWrap(false);

  drawBackground();

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(10, 45);
  tft.print("MP3 PLAYER");

  tft.setTextSize(1);
  tft.setCursor(10, 72);
  tft.print("Initializing...");

  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);

  for (int i = 0; i < 5; i++) {
    Serial.println("Connecting to DFPlayer...");

    if (player.begin(dfSerial, false, true)) {
      dfConnected = true;
      break;
    }
  }

  if (dfConnected) {
    player.setTimeOut(1500);
    player.volume(currentVolume);

    int detectedTracks = -1;

    Serial.println("Waiting for DFPlayer SD card...");

    delay(2000);

    for (int attempt = 1; attempt <= 8; attempt++) {

      Serial.print("Checking SD card - Attempt ");
      Serial.println(attempt);

      detectedTracks = player.readFileCounts();

      Serial.print("Raw file count: ");
      Serial.println(detectedTracks);

      if (detectedTracks > 0 && detectedTracks < 1000) {
        Serial.println("Tracks detected successfully!");
        break;
      }

      delay(1000);
    }

    if (detectedTracks > 0 && detectedTracks < 1000) {
      totalTracks = detectedTracks;
    } else {
      totalTracks = 0;
      Serial.println("ERROR: Could not detect tracks.");
    }

    Serial.print("Final track count: ");
    Serial.println(totalTracks);

    currentTrack = 1;
    selectedTrack = 1;
  } else {
    Serial.println("DFPlayer initialization failed!");
  }

  showMainMenu();
}

void loop() {
  updateButtons();

  if (dfConnected) {
    handlePlayerEvents();
  }

  handleButtons();

  if (currentScreen == NOW_PLAYING &&
      millis() - lastTimeUpdate >= 1000) {

    lastTimeUpdate = millis();
    drawElapsedTime();
  }
}