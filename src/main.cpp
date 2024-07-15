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

char font_bitmap_0[4800];
char font_bitmap_1[4800];

void LoadFonts()
{
    String filePath = "/fonts.bin";

    File file = SPIFFS.open(filePath, FILE_READ);
    if (!file)
    {
        Serial.println("Failed to open file for reading");
        return;
    }

    file.readBytes(bitmap, 48000);
    for (int i = 0; i < 4800; i++)
    {
        font_bitmap_0[4800 - 1 - i] = bitmap[48000 - 1 - i];
    }
    file.readBytes(bitmap, 48000);
    for (int i = 0; i < 4800; i++)
    {
        font_bitmap_1[4800 - 1 - i] = bitmap[48000 - 1 - i];
    }
    file.close();
}

int cursor_x = 1;
int cursor_y = 1;

void SetCursor(int x, int y)
{
    cursor_x = x;
    cursor_y = y;
}

// void WriteCharacterToBitmap(int bitmap_index, char character, int pos_x, int pos_y)
// {
//     WriteCharacterToBitmap(bitmap_index, int(character), pos_x, pos_y);
// }

void WriteCharacterToBitmap(int bitmap_index, int ascii)
{
    int pos_x, pos_y;
    pos_x = 50 - cursor_x;
    pos_y = 20 - cursor_y;

    ascii = abs(ascii - 32 - 95);
    int font_index_x, font_index_y;
    font_index_x = ascii % 48 + 2;
    font_index_y = int(ascii / 48);

    for (int i = 0; i < 24; i++)
    {
        for (int j = 0; j < 2; j++)
        {
            if (bitmap_index == 0)
                bitmap[24 * 100 * pos_y + i * 100 + 2 * pos_x + j] = font_bitmap_0[24 * 100 * font_index_y + i * 100 + 2 * font_index_x + j];
            else if (bitmap_index == 1)
                bitmap[24 * 100 * pos_y + i * 100 + 2 * pos_x + j] = font_bitmap_1[24 * 100 * font_index_y + i * 100 + 2 * font_index_x + j];
        }
    }
}

void WriteCharactersToBitmap(int bitmap_index, char characters[], int number_of_characters)
{
    for (int i = 0; i < number_of_characters; i++)
    {
        if (characters[i] == 10)
            SetCursor(1, cursor_y + 1);
        else
        {
            WriteCharacterToBitmap(bitmap_index, characters[i]);
            if ((cursor_x == 50))
                SetCursor(1, cursor_y + 1);
            else
                SetCursor(cursor_x + 1, cursor_y);
        }
    }
}

void PrintText(char text[], int pos_x, int pos_y)
{

    EPD_Init_4G();

    for (int i = 0; i < sizeof(bitmap); i++)
    {
        bitmap[i] = 0xFF;
    }

    SetCursor(pos_x, pos_y);
    WriteCharactersToBitmap(0, text, strlen(text));

    EPD_W21_WriteCMD(0x10);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    for (int i = 0; i < sizeof(bitmap); i++)
    {
        bitmap[i] = 0xFF;
    }

    SetCursor(pos_x, pos_y);
    WriteCharactersToBitmap(1, text, strlen(text));

    EPD_W21_WriteCMD(0x13);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    EPD_Update();

    EPD_DeepSleep(); // Enter the sleep mode and please do not delete it, otherwise it will reduce the lifespan of the screen.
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

    // Initialize SPIFFS
    if (!SPIFFS.begin(true))
    {
        Serial.println("An Error has occurred while mounting SPIFFS");
        return;
    }

    if (digitalRead(BUTTON_2) == 0)
    {

        Serial.print("OTA Mode");

        LoadFonts();
        PrintText("OTA Mode", 1, 1);

        SetupOTA();

        String str = "OTA Mode\n" + wifiManager.getWiFiSSID() + "\n" + WiFi.localIP().toString();
        int strLength = str.length();
        char charArray[strLength + 1]; // +1 for the null terminator

        str.toCharArray(charArray, strLength + 1);

        PrintText(charArray, 1, 1);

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

    LoadFonts();
    String test = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.\n1234567890\n1234567890";
    char test_c[test.length() + 1]; // +1 for the null terminator
    test.toCharArray(test_c, test.length() + 1);
    PrintText(test_c, 1, 1);

    DeepSleep();
}

void loop()
{
    // not used
}
