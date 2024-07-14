#include <SPI.h>
#include "Display_EPD_W21_spi.h"
#include "Display_EPD_W21.h"
#include <FS.h>
#include <SPIFFS.h>
#include <WiFiManager.h>

#define BUTTON_1 34
#define BUTTON_2 35
#define BUTTON_3 32

const int kMaxNumberOfImages = 100;

String image_file_names[kMaxNumberOfImages];
int image_count = 0;

RTC_DATA_ATTR unsigned int current_image_number;

WiFiManager wifiManager;

// image bitmap
char bitmap1[48000];
char bitmap2[48000];

void GetFileNames()
{
    File root = SPIFFS.open("/");
    File file = root.openNextFile();

    while (file && image_count < kMaxNumberOfImages)
    {
        if (!file.isDirectory())
        {
            image_file_names[image_count] = String(file.name());
            image_count++;
        }
        file = root.openNextFile();
        Serial.println(String(file.name()));
    }
}

void ReadImage(const String &filename)
{
    String filePath = "/images/" + filename;

    File file = SPIFFS.open(filePath, FILE_READ);
    if (!file)
    {
        Serial.println("Failed to open file for reading");
        return;
    }

    int i = 0;
    while (file.available())
    {
        if (i < 48000)
            bitmap1[i] = file.read();
        else if (i - 48000 < 48000)
            bitmap2[i - 48000] = file.read();
        else
            break; // Prevent writing beyond the allocated array sizes
        i++;
    }
    file.close();
}

// void ReadBitmap(const String &filename, int bitmap_number)
// {
//     String filePath = "/images/" + filename;

//     File file = SPIFFS.open(filePath, FILE_READ);
//     if (!file)
//     {
//         Serial.println("Failed to open file for reading");
//         return;
//     }

//     int i = 0;
//     while (file.available())
//     {
//         if (bitmap_number == 0)
//         {
//             if (i < 48000)
//                 bitmap[i] = file.read();
//             else
//                 break;
//         }
//         else if (bitmap_number == 1)
//         {
//             if (i - 48000 < 48000)
//                 bitmap[i - 48000] = file.read();
//             else
//                 break;
//         }
//         i++;
//     }
//     file.close();
// }

void DisplayImage()
{
    EPD_Init_4G();

    EPD_W21_WriteCMD(0x10);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap1[i]);
    }

    EPD_W21_WriteCMD(0x13);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap2[i]);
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
    // first parameter is name of access point, second is the password
    wifiManager.autoConnect("AP-NAME", "AP-PASSWORD");
}

void setup()
{
    Serial.begin(115200);
    SetupButtons();
    SetupSPI();

    if (digitalRead(BUTTON_2) == 0)
    {
        Serial.print("BUTTON2 PRESSED");
        delay(2000);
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

    ReadImage(image_file_names[current_image_number]);
    DisplayImage();

    DeepSleep();
}

void loop()
{
    // not used
}
