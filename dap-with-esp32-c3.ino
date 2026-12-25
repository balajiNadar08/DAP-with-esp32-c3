
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DFRobotDFPlayerMini.h>

#define TFT_SCK 4
#define TFT_MOSI 6
#define TFT_CS 7
#define TFT_DC 3
#define TFT_RST 10

#define DF_RX 1
#define DF_TX 0

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

HardwareSerial dfSerial(1);
DFRobotDFPlayerMini player;

void setup()
{
  Serial.begin(115200);
  delay(1000);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 15);
  tft.println("MP3 PLAYER");

  tft.setTextSize(1);
  tft.setCursor(10, 50);
  tft.println("Initializing...");

  delay(2000);

  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);

  bool dfConnected = false;

  for (int i = 0; i < 5; i++)
  {
    Serial.println("Trying to connect to DFPlayer...");

    if (player.begin(dfSerial))
    {
      dfConnected = true;
      break;
    }

    delay(1000);
  }

  if (dfConnected)
  {
    player.volume(15);
    delay(500);
    player.play(1);

    tft.fillScreen(ST77XX_BLACK);
    tft.setCursor(10, 15);
    tft.setTextSize(2);
    tft.println("MP3 PLAYER");

    tft.setTextSize(1);
    tft.setCursor(10, 55);
    tft.println("DFPlayer: CONNECTED");

    tft.setCursor(10, 80);
    tft.println("Playing track 1");

    Serial.println("DFPlayer connected. Playing track 1.");
  }
  else
  {
    tft.setCursor(10, 80);
    tft.println("DFPlayer: FAILED");

    Serial.println("DFPlayer initialization failed.");
  }
}

void loop()
{
}
