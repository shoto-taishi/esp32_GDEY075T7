#include <SPI.h>
#include "Display_EPD_W21_spi.h"
#include "Display_EPD_W21.h"
#include <FS.h>
#include <SPIFFS.h>
#include <WiFiManager.h>

#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#define BUTTON_1 34
#define BUTTON_2 35
#define BUTTON_3 32

const int kMaxNumberOfImages = 100;

String image_file_names[kMaxNumberOfImages];
int image_count = 0;

RTC_DATA_ATTR unsigned int current_image_number;

WiFiManager wifiManager;

// buffer for image bitmap
char bitmap[48000];

void GetFileNames()
{
    File root = SPIFFS.open("/images");
    File file = root.openNextFile();

    while (file && image_count < kMaxNumberOfImages)
    {
        if (!file.isDirectory())
        {
            image_file_names[image_count] = String(file.name());
            image_count++;
        }

        Serial.println(String(file.name()));
        file = root.openNextFile();
    }
}

void LoadImageBitmapBuffer(const String &filename, int bitmap_number)
{
    String filePath = "/images/" + filename;

    File file = SPIFFS.open(filePath, FILE_READ);
    if (!file)
    {
        Serial.println("Failed to open file for reading");
        return;
    }

    if (bitmap_number == 0)
    {
        file.readBytes(bitmap, 48000);
    }
    else if (bitmap_number == 1)
    {
        file.readBytes(bitmap, 48000);
        file.readBytes(bitmap, 48000);
    }

    file.close();
}

void DisplayImage()
{
    EPD_Init_4G();

    LoadImageBitmapBuffer(image_file_names[current_image_number], 0);
    EPD_W21_WriteCMD(0x10);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    LoadImageBitmapBuffer(image_file_names[current_image_number], 1);
    EPD_W21_WriteCMD(0x13);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    EPD_Update();

    EPD_DeepSleep(); // Enter the sleep mode and please do not delete it, otherwise it will reduce the lifespan of the screen.
}

void SetupSPI()
{
    pinMode(A14, INPUT);  // BUSY
    pinMode(A15, OUTPUT); // RES
    pinMode(A16, OUTPUT); // DC
    pinMode(A17, OUTPUT); // CS

    // SPI
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    SPI.begin();
}

void SetupButtons()
{
    pinMode(BUTTON_1, INPUT);
    pinMode(BUTTON_2, INPUT);
    pinMode(BUTTON_3, INPUT);
}

void DeepSleep()
{
    Serial.println("Entering Deep Sleep");
    // deep sleep
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_32, LOW);
    esp_sleep_enable_ext1_wakeup(0x400000000, ESP_EXT1_WAKEUP_ALL_LOW);
    esp_deep_sleep_start();
}

void SetupOTA()
{
    wifiManager.setConfigPortalTimeout(30);
    wifiManager.setConfigPortalTimeoutCallback(DeepSleep);
    wifiManager.autoConnect("ESP32_EPAPER", "password");

    wifiManager.setConnectTimeout(30);

    ArduinoOTA
        .onStart([]()
                 {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH)
        type = "sketch";
      else // U_SPIFFS
        type = "filesystem";

      // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
      Serial.println("Start updating " + type); })
        .onEnd([]()
               { Serial.println("\nEnd"); })
        .onProgress([](unsigned int progress, unsigned int total)
                    { Serial.printf("Progress: %u%%\r", (progress / (total / 100))); })
        .onError([](ota_error_t error)
                 {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
      else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
      else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
      else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
      else if (error == OTA_END_ERROR) Serial.println("End Failed"); });

    ArduinoOTA.begin();
}

void setup()
{
    Serial.begin(115200);
    SetupButtons();
    SetupSPI();

    if (digitalRead(BUTTON_2) == 0)
    {

        Serial.print("OTA Mode");

        SetupOTA();

        unsigned long ota_start_time = millis();
        unsigned long last_print_time = 0;
        while (millis() - ota_start_time < 30000)
        {
            ArduinoOTA.handle();
            if (millis() - last_print_time > 1000)
            {
                Serial.println((millis() - ota_start_time) / 1000);
                last_print_time = millis();
            }
        }

        DeepSleep();
    }

    // Initialize SPIFFS
    if (!SPIFFS.begin(true))
    {
        Serial.println("An Error has occurred while mounting SPIFFS");
        return;
    }
    GetFileNames();

    switch (esp_sleep_get_wakeup_cause())
    {
    case ESP_SLEEP_WAKEUP_EXT0:
        current_image_number++;
        break;
    case ESP_SLEEP_WAKEUP_EXT1:
        current_image_number--;
        break;
    case ESP_SLEEP_WAKEUP_TIMER:
        current_image_number++;
        break;
    default:
        break;
    }
    current_image_number = current_image_number % image_count;

    DisplayImage();

    DeepSleep();
}

void loop()
{
    // not used
}
