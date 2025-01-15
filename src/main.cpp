#include <SPI.h>
#include "Display_EPD_W21_spi.h"
#include "Display_EPD_W21.h"
#include <FS.h>
#include <SD.h>
#include <SPIFFS.h>
#include <WiFiManager.h>

#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

#define BUTTON_1 34
#define BUTTON_2 33
#define BUTTON_3 32

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);
const int kMaxNumberOfImages = 200;

String image_file_names[kMaxNumberOfImages];
int image_count = 0;

RTC_DATA_ATTR unsigned int current_image_number;

WiFiManager wifiManager;

static bool stay_awake;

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

void SortFileNames(String* file_names, int count) {
    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            if (file_names[i] > file_names[j]) {
                String temp = file_names[i];
                file_names[i] = file_names[j];
                file_names[j] = temp;
            }
        }
    }
}

void GetFileNamesSD() {
    File root = SD.open("/");
    File file = root.openNextFile();

    while (file && image_count < kMaxNumberOfImages) {
        if (!file.isDirectory()) {
            image_file_names[image_count] = String(file.name());
            image_count++;
        }

        file = root.openNextFile();
    }

    // Sort the filenames alphabetically
    SortFileNames(image_file_names, image_count);

    // Print the sorted filenames
    for (int i = 0; i < image_count; i++) {
        Serial.println(image_file_names[i]);
    }
}

void SetupSDCard()
{
    if (!SD.begin())
    {
        Serial.println("Card Mount Failed");
        return;
    }
    uint8_t cardType = SD.cardType();

    if (cardType == CARD_NONE)
    {
        Serial.println("No SD card attached");
        return;
    }

    Serial.print("SD Card Type: ");
    if (cardType == CARD_MMC)
    {
        Serial.println("MMC");
    }
    else if (cardType == CARD_SD)
    {
        Serial.println("SDSC");
    }
    else if (cardType == CARD_SDHC)
    {
        Serial.println("SDHC");
    }
    else
    {
        Serial.println("UNKNOWN");
    }
    uint64_t cardSize = SD.cardSize() / (1024 * 1024);
    Serial.printf("SD Card Size: %lluMB\n", cardSize);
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

void LoadImageBitmapBufferSD(const String &filename, int bitmap_number)
{
    String filePath = "/" + filename;

    File file = SD.open(filePath, FILE_READ);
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

void PrintText(String text, int pos_x, int pos_y)
{
    int string_legnth = text.length();
    char charArray[string_legnth + 1]; // +1 for the null terminator
    text.toCharArray(charArray, string_legnth + 1);
    PrintText(charArray, 1, 1);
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

    LoadImageBitmapBufferSD(image_file_names[current_image_number], 0);
    EPD_W21_WriteCMD(0x10);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    LoadImageBitmapBufferSD(image_file_names[current_image_number], 1);
    EPD_W21_WriteCMD(0x13);
    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    EPD_Update();

    EPD_DeepSleep();
}

void DisplayImageWithText(char text[], int pos_x, int pos_y)
{
    EPD_Init_4G();

    LoadImageBitmapBufferSD(image_file_names[current_image_number], 0);
    SetCursor(pos_x, pos_y);
    WriteCharactersToBitmap(0, text, strlen(text));

    EPD_W21_WriteCMD(0x10);

    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    LoadImageBitmapBufferSD(image_file_names[current_image_number], 1);
    SetCursor(pos_x, pos_y);
    WriteCharactersToBitmap(0, text, strlen(text));

    EPD_W21_WriteCMD(0x13);

    for (int i = 0; i < EPD_ARRAY; i++)
    {
        EPD_W21_WriteDATA(bitmap[i]);
    }

    EPD_Update();

    EPD_DeepSleep();
}

void SetupSPI()
{
    pinMode(A14, INPUT);  // BUSY
    pinMode(A15, OUTPUT); // RES
    pinMode(A16, OUTPUT); // DC
    pinMode(A17, OUTPUT); // CS

    // SPI
    // SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    // SPI.begin();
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
    esp_sleep_enable_timer_wakeup(3600ull * 1000 * 1000);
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

typedef struct
{
    String filename;
    String ftype;
    String fsize;
} fileinfo;

String ConvBinUnits(int bytes, int resolution);
String EncryptionType(wifi_auth_mode_t encryptionType);
String HTML_Header();
String HTML_Footer();
void Directory();
String ConvBinUnits(int bytes, int resolution);
String EncryptionType(wifi_auth_mode_t encryptionType);
String HTML_Header();
String HTML_Footer();
void SelectInput(String Heading, String Command, String Arg_name);
String getContentType(String filenametype);
int GetFileSize(String filename);
void Page_Not_Found();

String webpage, MessageLine;
fileinfo Filenames[200]; // Enough for most purposes!
bool StartupErrors = false;
int start, downloadtime = 1, uploadtime = 1, downloadsize, uploadsize, downloadrate, uploadrate, numfiles;

// #############################################################################################
void Dir(AsyncWebServerRequest *request)
{
    String Fname1, Fname2;
    int index = 0;
    Directory(); // Get a list of the current files on the FS
    webpage = HTML_Header();
    webpage += "<h3>Filing System Content</h3><br>";
    if (numfiles > 0)
    {
        webpage += "<table class='center'>";
        webpage += "<tr><th>Type</th><th>File Name</th><th>File Size</th><th class='sp'></th><th>Type</th><th>File Name</th><th>File Size</th></tr>";
        while (index < numfiles)
        {
            Fname1 = Filenames[index].filename;
            Fname2 = Filenames[index + 1].filename;
            webpage += "<tr>";
            webpage += "<td style = 'width:5%'>" + Filenames[index].ftype + "</td><td style = 'width:25%'>" + Fname1 + "</td><td style = 'width:10%'>" + Filenames[index].fsize + "</td>";
            webpage += "<td class='sp'></td>";
            if (index < numfiles - 1)
            {
                webpage += "<td style = 'width:5%'>" + Filenames[index + 1].ftype + "</td><td style = 'width:25%'>" + Fname2 + "</td><td style = 'width:10%'>" + Filenames[index + 1].fsize + "</td>";
            }
            webpage += "</tr>";
            index = index + 2;
        }
        webpage += "</table>";
        webpage += "<p style='background-color:yellow;'><b>" + MessageLine + "</b></p>";
        MessageLine = "";
    }
    else
    {
        webpage += "<h2>No Files Found</h2>";
    }
    webpage += HTML_Footer();
    request->send(200, "text/html", webpage);
}
// #############################################################################################
void Directory()
{
    numfiles = 0; // Reset number of FS files counter
    File root = SD.open("/");
    if (root)
    {
        root.rewindDirectory();
        File file = root.openNextFile();
        while (file)
        { // Now get all the filenames, file types and sizes
            Filenames[numfiles].filename = (String(file.name()).startsWith("/") ? String(file.name()).substring(1) : file.name());
            Filenames[numfiles].ftype = (file.isDirectory() ? "Dir" : "File");
            Filenames[numfiles].fsize = ConvBinUnits(file.size(), 1);
            file = root.openNextFile();
            numfiles++;
        }
        root.close();
    }
}
// #############################################################################################
void UploadFileSelect()
{
    webpage = HTML_Header();
    webpage += "<h3>Select a File to [UPLOAD] to this device</h3>";
    webpage += "<form method = 'POST' action = '/handleupload' enctype='multipart/form-data'>";
    webpage += "<input type='file' name='filename'><br><br>";
    webpage += "<input type='submit' value='Upload'>";
    webpage += "</form>";
    webpage += HTML_Footer();
}
// #############################################################################################
void handleFileUpload(AsyncWebServerRequest *request, const String &filename, size_t index, uint8_t *data, size_t len, bool final)
{
    if (!index)
    {
        String file = filename;
        if (!filename.startsWith("/"))
            file = "/" + filename;
        request->_tempFile = SD.open(file, "w");
        if (!request->_tempFile)
            Serial.println("Error creating file for upload...");
        start = millis();
    }
    if (request->_tempFile)
    {
        if (len)
        {
            request->_tempFile.write(data, len); // Chunked data
            Serial.println("Transferred : " + String(len) + " Bytes");
        }
        if (final)
        {
            uploadsize = request->_tempFile.size();
            request->_tempFile.close();
            uploadtime = millis() - start;
            request->redirect("/dir");
        }
    }
}
// #############################################################################################
void File_Stream()
{
    SelectInput("Select a File to Stream", "handlestream", "filename");
}
// #############################################################################################
void File_Delete()
{
    SelectInput("Select a File to Delete", "handledelete", "filename");
}
// #############################################################################################
void Handle_File_Delete(String filename)
{ // Delete the file
    webpage = HTML_Header();
    if (!filename.startsWith("/"))
        filename = "/" + filename;
    File dataFile = SD.open(filename, "r"); // Now read FS to see if file exists
    if (dataFile)
    { // It does so delete it
        SD.remove(filename);
        webpage += "<h3>File '" + filename.substring(1) + "' has been deleted</h3>";
        webpage += "<a href='/dir'>[Enter]</a><br><br>";
    }
    else
    {
        webpage += "<h3>File [ " + filename + " ] does not exist</h3>";
        webpage += "<a href='/dir'>[Enter]</a><br><br>";
    }
    webpage += HTML_Footer();
}
// #############################################################################################
void File_Rename()
{ // Rename the file
    Directory();
    webpage = HTML_Header();
    webpage += "<h3>Select a File to [RENAME] on this device</h3>";
    webpage += "<FORM action='/renamehandler'>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>File name</th><th>New Filename</th><th>Select</th></tr>";
    int index = 0;
    while (index < numfiles)
    {
        webpage += "<tr><td><input type='text' name='oldfile' style='color:blue;' value = '" + Filenames[index].filename + "' readonly></td>";
        webpage += "<td><input type='text' name='newfile'></td><td><input type='radio' name='choice'></tr>";
        index++;
    }
    webpage += "</table><br>";
    webpage += "<input type='submit' value='Enter'>";
    webpage += "</form>";
    webpage += HTML_Footer();
}
// #############################################################################################
void Handle_File_Rename(AsyncWebServerRequest *request, String filename, int Args)
{ // Rename the file
    String newfilename;
    // int Args = request->args();
    webpage = HTML_Header();
    for (int i = 0; i < Args; i++)
    {
        if (request->arg(i) != "" && request->arg(i + 1) == "on")
        {
            filename = request->arg(i - 1);
            newfilename = request->arg(i);
        }
    }
    if (!filename.startsWith("/"))
        filename = "/" + filename;
    if (!newfilename.startsWith("/"))
        newfilename = "/" + newfilename;
    File CurrentFile = SD.open(filename, "r"); // Now read FS to see if file exists
    if (CurrentFile && filename != "/" && newfilename != "/" && (filename != newfilename))
    { // It does so rename it, ignore if no entry made, or Newfile name exists already
        if (SD.rename(filename, newfilename))
        {
            filename = filename.substring(1);
            newfilename = newfilename.substring(1);
            webpage += "<h3>File '" + filename + "' has been renamed to '" + newfilename + "'</h3>";
            webpage += "<a href='/dir'>[Enter]</a><br><br>";
        }
    }
    else
    {
        if (filename == "/" && newfilename == "/")
            webpage += "<h3>File was not renamed</h3>";
        else
            webpage += "<h3>New filename exists, cannot rename</h3>";
        webpage += "<a href='/rename'>[Enter]</a><br><br>";
    }
    CurrentFile.close();
    webpage += HTML_Footer();
}
String processor(const String &var)
{
    if (var == "HELLO_FROM_TEMPLATE")
        return F("Hello world!");
    return String();
}
// #############################################################################################
//  Not found handler is also the handler for 'delete', 'download' and 'stream' functions
void notFound(AsyncWebServerRequest *request)
{ // Process selected file types
    String filename;
    if (request->url().startsWith("/downloadhandler") ||
        request->url().startsWith("/streamhandler") ||
        request->url().startsWith("/deletehandler") ||
        request->url().startsWith("/renamehandler"))
    {
        // Now get the filename and handle the request for 'delete' or 'download' or 'stream' functions
        if (!request->url().startsWith("/renamehandler"))
            filename = request->url().substring(request->url().indexOf("~/") + 1);
        start = millis();
        if (request->url().startsWith("/downloadhandler"))
        {
            Serial.println("Download handler started...");
            MessageLine = "";
            File file = SD.open(filename, "r");
            String contentType = getContentType("download");
            AsyncWebServerResponse *response = request->beginResponse(contentType, file.size(), [file](uint8_t *buffer, size_t maxLen, size_t total) mutable -> size_t
                                                                      { return file.read(buffer, maxLen); });
            response->addHeader("Server", "ESP Async Web Server");
            request->send(response);
            downloadtime = millis() - start;
            downloadsize = GetFileSize(filename);
            // request->redirect("/dir");
        }
        if (request->url().startsWith("/streamhandler"))
        {
            Serial.println("Stream handler started...");
            String ContentType = getContentType(filename);
            AsyncWebServerResponse *response = request->beginResponse(SD, filename, ContentType);
            request->send(response);
            downloadsize = GetFileSize(filename);
            downloadtime = millis() - start;
            // request->redirect("/dir");
        }
        if (request->url().startsWith("/deletehandler"))
        {
            Serial.println("Delete handler started...");
            Handle_File_Delete(filename); // Build webpage ready for display
            request->send(200, "text/html", webpage);
        }
        if (request->url().startsWith("/renamehandler"))
        {
            Handle_File_Rename(request, filename, request->args()); // Build webpage ready for display
            request->send(200, "text/html", webpage);
        }
    }
    else
    {
        Page_Not_Found();
        request->send(200, "text/html", webpage);
    }
}
// #############################################################################################
void Handle_File_Download()
{
    String filename = "";
    int index = 0;
    Directory(); // Get a list of files on the FS
    webpage = HTML_Header();
    webpage += "<h3>Select a File to Download</h3>";
    webpage += "<table>";
    webpage += "<tr><th>File Name</th><th>File Size</th></tr>";
    while (index < numfiles)
    {
        webpage += "<tr><td><a href='" + Filenames[index].filename + "'></a><td>" + Filenames[index].fsize + "</td></tr>";
        index++;
    }
    webpage += "</table>";
    webpage += "<p>" + MessageLine + "</p>";
    webpage += HTML_Footer();
}
// #############################################################################################
String getContentType(String filenametype)
{ // Tell the browser what file type is being sent
    if (filenametype == "download")
    {
        return "application/octet-stream";
    }
    else if (filenametype.endsWith(".txt"))
    {
        return "text/plainn";
    }
    else if (filenametype.endsWith(".htm"))
    {
        return "text/html";
    }
    else if (filenametype.endsWith(".html"))
    {
        return "text/html";
    }
    else if (filenametype.endsWith(".css"))
    {
        return "text/css";
    }
    else if (filenametype.endsWith(".js"))
    {
        return "application/javascript";
    }
    else if (filenametype.endsWith(".png"))
    {
        return "image/png";
    }
    else if (filenametype.endsWith(".gif"))
    {
        return "image/gif";
    }
    else if (filenametype.endsWith(".jpg"))
    {
        return "image/jpeg";
    }
    else if (filenametype.endsWith(".ico"))
    {
        return "image/x-icon";
    }
    else if (filenametype.endsWith(".xml"))
    {
        return "text/xml";
    }
    else if (filenametype.endsWith(".pdf"))
    {
        return "application/x-pdf";
    }
    else if (filenametype.endsWith(".zip"))
    {
        return "application/x-zip";
    }
    else if (filenametype.endsWith(".gz"))
    {
        return "application/x-gzip";
    }
    return "text/plain";
}
// #############################################################################################
void Select_File_For_Function(String title, String function)
{
    String Fname1, Fname2;
    int index = 0;
    Directory(); // Get a list of files on the FS
    webpage = HTML_Header();
    webpage += "<h3>Select a File to " + title + " from this device</h3>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>File Name</th><th>File Size</th><th class='sp'></th><th>File Name</th><th>File Size</th></tr>";
    while (index < numfiles)
    {
        Fname1 = Filenames[index].filename;
        Fname2 = Filenames[index + 1].filename;
        if (Fname1.startsWith("/"))
            Fname1 = Fname1.substring(1);
        if (Fname2.startsWith("/"))
            Fname2 = Fname2.substring(1);
        webpage += "<tr>";
        webpage += "<td style='width:25%'><button><a href='" + function + "~/" + Fname1 + "'>" + Fname1 + "</a></button></td><td style = 'width:10%'>" + Filenames[index].fsize + "</td>";
        webpage += "<td class='sp'></td>";
        if (index < numfiles - 1)
        {
            webpage += "<td style='width:25%'><button><a href='" + function + "~/" + Fname2 + "'>" + Fname2 + "</a></button></td><td style = 'width:10%'>" + Filenames[index + 1].fsize + "</td>";
        }
        webpage += "</tr>";
        index = index + 2;
    }
    webpage += "</table>";
    webpage += HTML_Footer();
}
// #############################################################################################
void SelectInput(String Heading, String Command, String Arg_name)
{
    webpage = HTML_Header();
    webpage += "<h3>" + Heading + "</h3>";
    webpage += "<form  action='/" + Command + "'>";
    webpage += "Filename: <input type='text' name='" + Arg_name + "'><br><br>";
    webpage += "<input type='submit' value='Enter'>";
    webpage += "</form>";
    webpage += HTML_Footer();
}
// #############################################################################################
int GetFileSize(String filename)
{
    int filesize;
    File CheckFile = SD.open(filename, "r");
    filesize = CheckFile.size();
    CheckFile.close();
    return filesize;
}
// #############################################################################################
void Home()
{
    stay_awake = true;
    webpage = HTML_Header();
    webpage += "<h1>Home Page</h1>";
    webpage += "<h2>ESP Asychronous WebServer Example</h2>";
    webpage += "<img src = 'icon' alt='icon'>";
    webpage += "<h3>File Management - Directory, Upload, Download, Stream and Delete File Examples</h3>";
    webpage += HTML_Footer();
}
// #############################################################################################
void LogOut()
{
    stay_awake = false;
    webpage = HTML_Header();
    webpage += "<h1>Log Out</h1>";
    webpage += "<h4>You have now been logged out...</h4>";
    webpage += "<h4>NOTE: On most browsers you must close all windows for this to take effect...</h4>";
    webpage += HTML_Footer();
}
// #############################################################################################
void Page_Not_Found()
{
    webpage = HTML_Header();
    webpage += "<div class='notfound'>";
    webpage += "<h1>Sorry</h1>";
    webpage += "<p>Error 404 - Page Not Found</p>";
    webpage += "</div><div class='left'>";
    webpage += "<p>The page you were looking for was not found, it may have been moved or is currently unavailable.</p>";
    webpage += "<p>Please check the address is spelt correctly and try again.</p>";
    webpage += "<p>Or click <b><a href='/'>[Here]</a></b> for the home page.</p></div>";
    webpage += HTML_Footer();
}
// #############################################################################################
void Display_System_Info()
{
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    if (WiFi.scanComplete() == -2)
        WiFi.scanNetworks(true, false); // Scan parameters are (async, show_hidden) if async = true, don't wait for the result
    webpage = HTML_Header();
    webpage += "<h3>System Information</h3>";
    webpage += "<h4>Transfer Statistics</h4>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>Last Upload</th><th>Last Download/Stream</th><th>Units</th></tr>";
    webpage += "<tr><td>" + ConvBinUnits(uploadsize, 1) + "</td><td>" + ConvBinUnits(downloadsize, 1) + "</td><td>File Size</td></tr> ";
    webpage += "<tr><td>" + ConvBinUnits((float)uploadsize / uploadtime * 1024.0, 1) + "/Sec</td>";
    webpage += "<td>" + ConvBinUnits((float)downloadsize / downloadtime * 1024.0, 1) + "/Sec</td><td>Transfer Rate</td></tr>";
    webpage += "</table>";
    webpage += "<h4>Filing System</h4>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>Total Space</th><th>Used Space</th><th>Free Space</th><th>Number of Files</th></tr>";
    webpage += "<tr><td>" + ConvBinUnits(SD.totalBytes(), 1) + "</td>";
    webpage += "<td>" + ConvBinUnits(SD.usedBytes(), 1) + "</td>";
    webpage += "<td>" + ConvBinUnits(SD.totalBytes() - SD.usedBytes(), 1) + "</td>";
    webpage += "<td>" + (numfiles == 0 ? "Pending Dir or Empty" : String(numfiles)) + "</td></tr>";
    webpage += "</table>";
    webpage += "<h4>CPU Information</h4>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>Parameter</th><th>Value</th></tr>";
    webpage += "<tr><td>Number of Cores</td><td>" + String(chip_info.cores) + "</td></tr>";
    webpage += "<tr><td>Chip revision</td><td>" + String(chip_info.revision) + "</td></tr>";
    webpage += "<tr><td>Internal or External Flash Memory</td><td>" + String(((chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "Embedded" : "External")) + "</td></tr>";
    webpage += "<tr><td>Flash Memory Size</td><td>" + String((spi_flash_get_chip_size() / (1024 * 1024))) + " MB</td></tr>";
    webpage += "<tr><td>Current Free RAM</td><td>" + ConvBinUnits(ESP.getFreeHeap(), 1) + "</td></tr>";
    webpage += "</table>";
    webpage += "<h4>Network Information</h4>";
    webpage += "<table class='center'>";
    webpage += "<tr><th>Parameter</th><th>Value</th></tr>";
    webpage += "<tr><td>LAN IP Address</td><td>" + String(WiFi.localIP().toString()) + "</td></tr>";
    webpage += "<tr><td>Network Adapter MAC Address</td><td>" + String(WiFi.BSSIDstr()) + "</td></tr>";
    webpage += "<tr><td>WiFi SSID</td><td>" + String(WiFi.SSID()) + "</td></tr>";
    webpage += "<tr><td>WiFi RSSI</td><td>" + String(WiFi.RSSI()) + " dB</td></tr>";
    webpage += "<tr><td>WiFi Channel</td><td>" + String(WiFi.channel()) + "</td></tr>";
    webpage += "<tr><td>WiFi Encryption Type</td><td>" + String(EncryptionType(WiFi.encryptionType(0))) + "</td></tr>";
    webpage += "</table> ";
    webpage += HTML_Footer();
}
// #############################################################################################
String ConvBinUnits(int bytes, int resolution)
{
    if (bytes < 1024)
    {
        return String(bytes) + " B";
    }
    else if (bytes < 1024 * 1024)
    {
        return String((bytes / 1024.0), resolution) + " KB";
    }
    else if (bytes < (1024 * 1024 * 1024))
    {
        return String((bytes / 1024.0 / 1024.0), resolution) + " MB";
    }
    else
        return "";
}
// #############################################################################################
String EncryptionType(wifi_auth_mode_t encryptionType)
{
    switch (encryptionType)
    {
    case (WIFI_AUTH_OPEN):
        return "OPEN";
    case (WIFI_AUTH_WEP):
        return "WEP";
    case (WIFI_AUTH_WPA_PSK):
        return "WPA PSK";
    case (WIFI_AUTH_WPA2_PSK):
        return "WPA2 PSK";
    case (WIFI_AUTH_WPA_WPA2_PSK):
        return "WPA WPA2 PSK";
    case (WIFI_AUTH_WPA2_ENTERPRISE):
        return "WPA2 ENTERPRISE";
    case (WIFI_AUTH_MAX):
        return "WPA2 MAX";
    default:
        return "";
    }
}
// #############################################################################################
String HTML_Header()
{
    String page;
    page = "<!DOCTYPE html>";
    page += "<html lang = 'en'>";
    page += "<head>";
    page += "<title>Web Server</title>";
    page += "<meta charset='UTF-8'>"; // Needed if you want to display special characters like the ° symbol
    page += "<style>";
    page += "body {width:75em;margin-left:auto;margin-right:auto;font-family:Arial,Helvetica,sans-serif;font-size:16px;color:blue;background-color:#e1e1ff;text-align:center;}";
    page += "footer {padding:0.08em;background-color:cyan;font-size:1.1em;}";
    page += "table {font-family:arial,sans-serif;border-collapse:collapse;width:70%;}"; // 70% of 75em!
    page += "table.center {margin-left:auto;margin-right:auto;}";
    page += "td, th {border:1px solid #dddddd;text-align:left;padding:8px;}";
    page += "tr:nth-child(even) {background-color:#dddddd;}";
    page += "h4 {color:slateblue;font:0.8em;text-align:left;font-style:oblique;text-align:center;}";
    page += ".center {margin-left:auto;margin-right:auto;}";
    page += ".topnav {overflow: hidden;background-color:lightcyan;}";
    page += ".topnav a {float:left;color:blue;text-align:center;padding:0.6em 0.6em;text-decoration:none;font-size:1.3em;}";
    page += ".topnav a:hover {background-color:deepskyblue;color:white;}";
    page += ".topnav a.active {background-color:lightblue;color:blue;}";
    page += ".notfound {padding:0.8em;text-align:center;font-size:1.5em;}";
    page += ".left {text-align:left;}";
    page += ".medium {font-size:1.4em;padding:0;margin:0}";
    page += ".ps {font-size:0.7em;padding:0;margin:0}";
    page += ".sp {background-color:silver;white-space:nowrap;width:2%;}";
    page += "</style>";
    page += "</head>";
    page += "<body>";
    page += "<div class = 'topnav'>";
    page += "<a href='/'>Home</a>";
    page += "<a href='/dir'>Directory</a>";
    page += "<a href='/upload'>Upload</a> ";
    page += "<a href='/download'>Download</a>";
    page += "<a href='/stream'>Stream</a>";
    page += "<a href='/delete'>Delete</a>";
    page += "<a href='/rename'>Rename</a>";
    page += "<a href='/system'>Status</a>";
    page += "<a href='/newpage'>New Page</a>";
    page += "<a href='/logout'>[Log-out]</a>";
    page += "</div>";
    return page;
}
// #############################################################################################
String HTML_Footer()
{
    String page;
    page += "<br><br><footer>";
    page += "<p class='medium'>ESP Asynchronous WebServer</p>";
    page += "</footer>";
    page += "</body>";
    page += "</html>";
    return page;
}

void SetupFileServer()
{

    // ##################### HOMEPAGE HANDLER ###########################
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Home Page...");
    Home(); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### LOGOUT HANDLER ############################
    server.on("/logout", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    LogOut();
    request->send(200, "text/html", webpage); });

    // ##################### DOWNLOAD HANDLER ##########################
    server.on("/download", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Downloading file...");
    Select_File_For_Function("[DOWNLOAD]", "downloadhandler"); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### UPLOAD HANDLERS ###########################
    server.on("/upload", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Uploading file...");
    UploadFileSelect(); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // Set handler for '/handleupload'
    server.on("/handleupload", HTTP_POST, [](AsyncWebServerRequest *request) {}, [](AsyncWebServerRequest *request, const String &filename, size_t index, uint8_t *data, size_t len, bool final)
              { handleFileUpload(request, filename, index, data, len, final); });

    // ##################### STREAM HANDLER ############################
    server.on("/stream", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Streaming file...");
    Select_File_For_Function("[STREAM]", "streamhandler"); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### RENAME HANDLER ############################
    server.on("/rename", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Renaming file...");
    File_Rename(); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### DIR HANDLER ###############################
    server.on("/dir", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("File Directory...");
    Dir(request); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### DELETE HANDLER ############################
    server.on("/delete", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Serial.println("Deleting file...");
    Select_File_For_Function("[DELETE]", "deletehandler"); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### SYSTEM HANDLER ############################
    server.on("/system", HTTP_GET, [](AsyncWebServerRequest *request)
              {
    Display_System_Info(); // Build webpage ready for display
    request->send(200, "text/html", webpage); });

    // ##################### IMAGE HANDLER ############################
    server.on("/icon", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(SD, "/icon.gif", "image/gif"); });

    // ##################### NOT FOUND HANDLER #########################
    server.onNotFound(notFound);

    server.begin(); // Start the server
    if (!StartupErrors)
        Serial.println("System started successfully...");
    else
        Serial.println("There were problems starting all services...");
    Directory(); // Update the file list
}

float GetVoltage()
{
    static int adc;

    for (int i = 0; i < 1000; i++)
    {
        adc = adc * 0.99 + analogRead(35) * 0.01;
    }
    float voltage = map(adc, 2142, 2325, 3800, 4200) / 1000.0;
    // Serial.printf("Voltage = %.2f", voltage);

    return voltage;
}

void WaitForWifiButton()
{
    if (digitalRead(BUTTON_2) == 0)
    {
        float voltage = GetVoltage();
        String display_string;
        int display_string_length;

        String voltage_string = "Voltage:     " + String(voltage, 2) + "V\n";
        String wifi_string = "Wifi Status: Connecting\n";

        display_string = voltage_string + wifi_string;
        display_string_length = display_string.length();
        Serial.print(display_string);
        char charArray1[display_string_length + 1]; // +1 for the null terminator

        display_string.toCharArray(charArray1, display_string_length + 1);

        PrintText(charArray1, 1, 1);

        SetupOTA();

        SetupFileServer();
        wifi_string =           "Wifi Status: Connected\n";
        String ssid_string =    "SSID:        " + wifiManager.getWiFiSSID() + "\n";
        String ip_string   =    "IP  :        " + WiFi.localIP().toString() + "\n";

        display_string = voltage_string + wifi_string + ssid_string + ip_string;
        display_string_length = display_string.length();
        char charArray2[display_string_length + 1]; // +1 for the null terminator

        display_string.toCharArray(charArray2, display_string_length + 1);

        PrintText(charArray2, 1, 1);

        unsigned long ota_start_time = millis();
        unsigned long last_print_time = 0;
        while ((millis() - ota_start_time < 30000) || (stay_awake))
        {
            ArduinoOTA.handle();
        }
        ESP.restart();
    }
}

void setup()
{
    pinMode(35, INPUT);
    // pinMode(22, OUTPUT);

    Serial.begin(115200);

    SetupButtons();
    SetupSPI();
    SetupSDCard();

    // Initialize SPIFFS
    if (!SPIFFS.begin(true))
    {
        Serial.println("An Error has occurred while mounting SPIFFS");
        return;
    }

    LoadFonts();

    WaitForWifiButton();

    GetFileNamesSD();

    switch (esp_sleep_get_wakeup_cause())
    {
    case ESP_SLEEP_WAKEUP_EXT0:
        current_image_number++;
        break;
    case ESP_SLEEP_WAKEUP_EXT1:
        current_image_number = (current_image_number == 0 ? image_count - 1 : current_image_number - 1);
        break;
    case ESP_SLEEP_WAKEUP_TIMER:
        current_image_number++;
        break;
    default:
        break;
    }
    current_image_number = current_image_number % image_count;

    DisplayImage();

    // EPD_Init_Part();
    // static unsigned char d1[4000];
    // // static unsigned char d2[4000];
    // for (int x = 0; x < 800; x += 100)
    // {
    //     for (int y = 0; y < 480; y += 40)
    //     {
    //         for (int i = 0; i < 4000; i++)
    //         {
    //             d1[i] = 0x00;
    //             // d2[i] = 0x00;
    //         }
    //         EPD_Dis_Part(x, y, d1, d1, 8, 8);
    //         EPD_DeepSleep();
    //         Serial.printf("x=%d y=%d\n", x, y);
    //     }
    // }
    // EPD_W21_WriteCMD(0X92);

    // EPD_Init_4G();

    // String test = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.ABCDEFGHIJKLMNOPQRSTUVWXYZ.\n1234567890\n1234567890";
    // char test_c[test.length() + 1]; // +1 for the null terminator
    // test.toCharArray(test_c, test.length() + 1);
    // PrintText(test_c, 1, 1);

    while (GetVoltage() > 4.0)
    {
        static unsigned long previous_millis;
        unsigned long current_millis = millis();
        WaitForWifiButton();
        if (digitalRead(BUTTON_3) == 0)
        {
            current_image_number++;
            current_image_number = current_image_number % image_count;
            DisplayImage();
            previous_millis = current_millis;
        }
        if (digitalRead(BUTTON_1) == 0)
        {
            current_image_number = (current_image_number == 0 ? image_count - 1 : current_image_number - 1);
            current_image_number = current_image_number % image_count;
            DisplayImage();
            previous_millis = current_millis;
        }
        // digitalWrite(22, LOW);
        delay(10);
        Serial.printf("Staying Awake; Current Voltage = %.2f\n", GetVoltage());
        if (current_millis - previous_millis > 3600 * 1000)
        {
            current_image_number++;
            current_image_number = current_image_number % image_count;
            DisplayImage();
            previous_millis = current_millis;
        }
    }

    if (GetVoltage() < 3.3)
    {
        DisplayImageWithText("Low Battery", 1, 1);
    }

    // digitalWrite(22, HIGH);

    DeepSleep();
}

void loop()
{
}
