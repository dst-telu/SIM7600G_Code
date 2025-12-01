#include "SSD1306.h"

#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX17048/MAX17048.h"

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void oledBegin()
{
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
  {
    Serial.println(F("SSD1306 allocation failed"));
    return;
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1); // 6x8
  display.setCursor(0, 0);

  display.drawBitmap(0, 0, logo_dst, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  
  display.display();
  delay(1000);
  return;
}

void clearScreen()
{
  display.setCursor(0, 0);
  display.clearDisplay();
  display.display();
}

void print(String message)
{
  Serial.print(message);
  if (display.getCursorX() + message.length() > display.width())
  {
    display.println(message);
  }
  else
  {
    display.print(message);
  }
  display.display();
}

void println(String message)
{
  Serial.println(message);

  if (display.getCursorY() == display.height() - 1)
  {
    clearScreen();
    display.println(message);
  }
  else
  {
    display.println(message);
  }

  display.display();
}

void header(String topic, bool gps)
{
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BLACK);
  
  char buf[16];
  float soc = MAXFG::getSOC();                 
  snprintf(buf, sizeof(buf), "DST | %.0f %%", soc);
  String text = String(buf);

  int width = display.width();
  int box_height = 15;
  display.drawRect(0, 0, width, box_height, SSD1306_WHITE);
  display.fillRect(3, 4, 70, 8, BLACK);
  
  if (gps)
  {
    display.fillCircle(display.width() - 14 - (topic.length() * 6), 7, 4, WHITE);
  }
  else
  {
    display.fillCircle(display.width() - 14 - (topic.length() * 6), 7, 4, BLACK);
    display.drawCircle(display.width() - 14 - (topic.length() * 6), 7, 4, INVERSE);
  }
  
  display.setCursor(3, 4);
  display.print(text);
  display.setCursor(display.width() - 3 - (topic.length() * 6), 3);
  display.println(topic);

  display.setCursor(0, box_height + 3);
  display.print("Latitude");
  display.setCursor(SCREEN_WIDTH / 2, box_height + 3);
  display.print("Longitude");

  display.setCursor(1, 49);
  display.println("Temp");
  display.setCursor(1, 57);
  display.println("Humidity");

  display.display();
}

void gpsDisplay(String latitude, String longitude)
{
  int cursorHeight = 26;

  display.fillRect(0, cursorHeight, SCREEN_WIDTH, 7, BLACK);

  display.setCursor(1, cursorHeight);
  display.print(latitude);
  display.setCursor((SCREEN_WIDTH / 2) + 1, cursorHeight);
  display.print(longitude);
  
  display.display();
}

void dhtDisplay(String temperature, String humidity)
{
  int cursorWidth = SCREEN_WIDTH / 2;
  int cursorHeight = 48;

  display.fillRect(cursorWidth, cursorHeight, SCREEN_WIDTH / 2, SCREEN_HEIGHT, BLACK);

  display.setCursor(cursorWidth, cursorHeight);
  display.print(temperature + " C");
  display.setCursor(cursorWidth, cursorHeight + 8);
  display.print(humidity + " %");

  display.display();
}

void mpuDisplay(String x, String y, String z)
{
  display.fillRect(0, 33, SCREEN_WIDTH, 7, BLACK); 

  display.setCursor(1, 33);
  display.print("Acl:");
  display.print(x); display.print(" |");
  display.print(y); display.print(" |");
  display.print(z);

  display.display();
}

void speedDisplay(String speed)
{
  display.fillRect(0, 40, SCREEN_WIDTH, 7, BLACK); 
  display.setCursor(1, 40); 
  display.print("Speed ");
  display.setCursor(64, 40);
  display.print(speed);
  display.setCursor(100, 40);
  display.print("m/s");

  display.display();
}

